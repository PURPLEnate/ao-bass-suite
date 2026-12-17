// Circuit model of the traced bass drive schematic (Aion FX trace of the Alpha Omega, v1.0 3/28/2025).
// Plain C++ with no framework dependency, so it can be tested offline.
//
// Signal flow, following the schematic:
//   IN -> C13/R22 high-pass -> U2A buffer ----------------------------- dry ---------+
//                                 |                                                   |
//                                 +-> U2B (x-10, clips) -> U3A pre-filter (GROWL/BITE, |
//                                     clips) -> U3B drive stage (DRIVE, clips)         |
//                                     -> Omega path (U5, MOD clockwise)                |
//                                     -> Alpha path (U9 + U7, MOD counter-clockwise)   |
//                                     -> MOD / LEVEL / BLEND pot network <-------------+
//                                     -> U8 post filter -> output coupling -> OUT
//
// All linear stages come from a nodal analysis of the traced component values
// (tools/circuit.py), discretised with the bilinear transform at the oversampled rate.
#pragma once

#include "CircuitResponses.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ao
{
constexpr double kPi = 3.14159265358979323846;

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    // Bilinear transform of (B0 s^2 + B1 s + B2) / (A0 s^2 + A1 s + A2).
    void setAnalog (const double* B, const double* A, double fs)
    {
        const double K = 2.0 * fs, K2 = K * K;
        const double n0 = B[0] * K2 + B[1] * K + B[2];
        const double n1 = 2.0 * (B[2] - B[0] * K2);
        const double n2 = B[0] * K2 - B[1] * K + B[2];
        const double d0 = A[0] * K2 + A[1] * K + A[2];
        const double d1 = 2.0 * (A[2] - A[0] * K2);
        const double d2 = A[0] * K2 - A[1] * K + A[2];
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }

    void reset() { z1 = z2 = 0; }

    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

template <size_t N>
struct AnalogCascade
{
    std::array<Biquad, N> s;
    void set (const analog::Sec (&secs)[N], double fs)
    {
        for (size_t i = 0; i < N; ++i)
            s[i].setAnalog (secs[i].b, secs[i].a, fs);
    }
    // Swap coefficients but keep filter state (used for the GROWL/BITE switches).
    void reset() { for (auto& b : s) b.reset(); }
    inline double process (double x) { for (auto& b : s) x = b.process (x); return x; }
};

//==============================================================================
// Op-amp output stage limiting at the rails. A smooth "hard-ish" knee:
// y = x / (1 + |x/L|^n)^(1/n), with separate positive and negative swing.
struct RailClipper
{
    double pos = 4.0, neg = 4.0, knee = 3.0;
    inline double process (double x) const
    {
        const double L = x >= 0 ? pos : neg;
        const double r = std::abs (x) / L;
        return x / std::pow (1.0 + std::pow (r, knee), 1.0 / knee);
    }
};

//==============================================================================
// Pot tapers. Position 0..1 = fully counter-clockwise .. fully clockwise.
// Returns the fraction of the track between pin 1 and the wiper.
inline double taperLinearB (double p) { return p; }
inline double taperAudioA (double p) { return (std::pow (81.0, p) - 1.0) / 80.0; }   // 10% at noon
inline double taperReverseC (double p) { return 1.0 - taperAudioA (1.0 - p); }

//==============================================================================
// Windowed-sinc polyphase oversampler (factor 1, 2 or 4) with integer latency.
class Oversampler
{
public:
    static constexpr int tapsPerPhase = 64;

    void prepare (int factor)
    {
        L = factor;
        if (L == 1) { latencyBase = 0; return; }
        const int N = tapsPerPhase * L + 1;           // odd, symmetric -> delay (N-1)/2 = 32*L os samples
        h.assign ((size_t) N, 0.0);
        const double fc = 0.47 / L;                   // cutoff relative to the oversampled rate
        const double beta = 9.0;
        auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        const double M = N - 1;
        double sum = 0;
        for (int n = 0; n < N; ++n)
        {
            const double m = n - M / 2.0;
            const double sinc = m == 0 ? 2 * fc : std::sin (2 * kPi * fc * m) / (kPi * m);
            const double r = 2.0 * n / M - 1.0;
            const double w = bessel0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / bessel0 (beta);
            h[(size_t) n] = sinc * w;
            sum += h[(size_t) n];
        }
        for (auto& c : h) c /= sum;
        upHist.assign ((size_t) 2 * (size_t) (N / L + 1), 0.0);
        downHist.assign ((size_t) 2 * (size_t) N, 0.0);
        upPos = downPos = 0;
        latencyBase = 2 * (N - 1) / 2 / L;  // up + down, in base-rate samples
    }

    void reset()
    {
        std::fill (upHist.begin(), upHist.end(), 0.0);
        std::fill (downHist.begin(), downHist.end(), 0.0);
    }

    int factor() const { return L; }
    int latency() const { return latencyBase; }

    // One base-rate sample in, L oversampled samples out (polyphase: only every L-th input is non-zero).
    void up (double x, double* out)
    {
        if (L == 1) { out[0] = x; return; }
        const int H = (int) upHist.size() / 2;   // mirrored buffer, no wrap in the inner loop
        upPos = upPos == 0 ? H - 1 : upPos - 1;
        upHist[(size_t) upPos] = upHist[(size_t) (upPos + H)] = x;
        const double* xs = upHist.data() + upPos;    // xs[k] = x[n-k]
        const int N = (int) h.size();
        for (int ph = 0; ph < L; ++ph)
        {
            double acc = 0;
            for (int t = ph, k = 0; t < N; t += L, ++k)
                acc += h[(size_t) t] * xs[k];
            out[ph] = acc * L;
        }
    }

    // L oversampled samples in, one base-rate sample out.
    double down (const double* in)
    {
        if (L == 1) return in[0];
        const int N = (int) h.size();
        for (int ph = 0; ph < L; ++ph)
        {
            downPos = downPos == 0 ? N - 1 : downPos - 1;
            downHist[(size_t) downPos] = downHist[(size_t) (downPos + N)] = in[ph];
        }
        const double* xs = downHist.data() + downPos;  // xs[k] = newest - k
        double acc = 0;
        for (int k = 0; k < N; ++k) acc += h[(size_t) k] * xs[k];
        return acc;
    }

private:
    int L = 1, latencyBase = 0, upPos = 0, downPos = 0;
    std::vector<double> h, upHist, downHist;
};

//==============================================================================
struct Controls
{
    double blend = 0.5, level = 0.5, drive = 0.5, mod = 0.5; // knob positions 0..1
    bool growl = false, bite = false, bypass = false;
    double cleanTone = 1.0;   // treble of the clean (BLEND) signal: 1 = flat, lower = darker
    double inputTrimDb = 0.0, outputTrimDb = 0.0;
};

class Circuit
{
public:
    // Plugin full scale is mapped to this many volts peak at the pedal's input.
    static constexpr double voltsAtFullScale = 2.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int factor = fs <= 50000.0 ? 4 : (fs <= 100000.0 ? 2 : 1);
        os.prepare (factor);
        fsOS = fs * factor;

        // Input coupling: C13 100n into R22 1M (to bias) -> 1.6 Hz high-pass.
        inputHP.setAnalog (hpB (100e-9 * 1e6), hpA (100e-9 * 1e6), fs);
        // Output coupling: C25 1u into R71 100k.
        outputHP.setAnalog (hpB (1e-6 * 1e5), hpA (1e-6 * 1e5), fs);

        omega.set (analog::OmegaPath, fsOS);
        alpha.set (analog::AlphaPath, fsOS);
        post.set (analog::PostFilter, fs);
        pre[0].set (analog::PreGrowlOffBiteOff, fsOS);
        pre[1].set (analog::PreGrowlOffBiteOn, fsOS);
        pre[2].set (analog::PreGrowlOnBiteOff, fsOS);
        pre[3].set (analog::PreGrowlOnBiteOn, fsOS);
        preIndex = preIndexFor (current.growl, current.bite);
        prevPreIndex = preIndex;
        preFade = 0;
        updateDriveFilter (smoothDrive = driveResistance (current.drive));

        // U2B is an MC33178 (near rail-to-rail), U3A/U3B are TL072s on a 9 V supply.
        clipU2B = { 4.0, 4.0, 4.0 };
        clipU3A = { 3.1, 2.9, 2.5 };
        clipU3B = { 3.1, 2.9, 2.5 };

        dryDelay.assign ((size_t) os.latency() + 1, 0.0);
        dryPos = 0;
        smoothCoeffs = potCoefficients (current);
        smoothBypass = current.bypass ? 1.0 : 0.0;
        smoothIn = dbToGain (current.inputTrimDb);
        smoothOut = dbToGain (current.outputTrimDb);
        reset();
    }

    void reset()
    {
        inputHP.reset(); outputHP.reset(); omega.reset(); alpha.reset(); post.reset(); driveStage.reset();
        for (auto& p : pre) p.reset();
        os.reset();
        std::fill (dryDelay.begin(), dryDelay.end(), 0.0);
    }

    int latencySamples() const { return os.latency(); }

    void setControls (const Controls& c)
    {
        // GROWL / BITE: all four switch combinations run all the time (they're cheap), and a switch
        // change crossfades between them, so nothing is ever left in a filter's memory from the old setting.
        const int idx = preIndexFor (c.growl, c.bite);
        if (idx != preIndex)
        {
            prevPreIndex = preIndex;
            preIndex = idx;
            preFade = preFadeLen();
        }
        current = c;
        target = potCoefficients (c);
        // Level matching: with GROWL off the pre-filter removes most of the lows before the clipper,
        // so the distortion is quieter. Make up the difference (measured with K-weighted loudness on
        // bass notes at typical DI levels) so GROWL off sits at about the same volume as GROWL on.
        // BITE measured level-neutral, so it gets no compensation.
        if (! c.growl)
        {
            static constexpr double makeupDb[5] = { 4.5, 3.2, 2.2, 1.6, 1.1 };   // drive at 0, 1/4, 1/2, 3/4, 1
            const double x = std::clamp (c.drive, 0.0, 1.0) * 4.0;
            const int i = std::min (3, (int) x);
            const double db = makeupDb[i] + (makeupDb[i + 1] - makeupDb[i]) * (x - i);
            const double g = std::pow (10.0, db / 20.0);
            target[0] *= g;
            target[1] *= g;
        }
    }

    // Process one block of mono audio in place.
    void process (float* data, int numSamples)
    {
        const double driveTarget = driveResistance (current.drive);
        const double bypassTarget = current.bypass ? 1.0 : 0.0;
        const double inTarget = dbToGain (current.inputTrimDb), outTarget = dbToGain (current.outputTrimDb);
        const double a = std::exp (-1.0 / (0.02 * fs));  // ~20 ms parameter smoothing, like a turned pot
        const int L = os.factor();
        double osBuf[4];
        updateCleanTone (numSamples);

        for (int i = 0; i < numSamples; ++i)
        {
            smoothIn = inTarget + a * (smoothIn - inTarget);
            smoothOut = outTarget + a * (smoothOut - outTarget);
            smoothBypass = bypassTarget + a * (smoothBypass - bypassTarget);
            for (int k = 0; k < 3; ++k) smoothCoeffs[k] = target[k] + a * (smoothCoeffs[k] - target[k]);

            if ((i & 15) == 0)
            {
                const double prev = smoothDrive;
                smoothDrive = driveTarget + std::pow (a, 16.0) * (smoothDrive - driveTarget);
                if (std::abs (smoothDrive - prev) > 1e-3) updateDriveFilter (smoothDrive);
            }

            // Pedal input in volts; U2A is a unity buffer after the input coupling cap.
            const double vin = data[i] * voltsAtFullScale * smoothIn;
            const double dry = inputHP.process (vin);

            // Wet path at the oversampled rate.
            os.up (dry, osBuf);
            for (int k = 0; k < L; ++k)
            {
                double v = clipU2B.process (-10.0 * osBuf[k]);   // U2B: R6/R18 = -10
                double pv = 0;
                for (int f = 0; f < 4; ++f)
                {
                    const double o = pre[f].process (v);
                    if (f == preIndex) pv += o * (1.0 - fadeAmount());
                    if (f == prevPreIndex && preFade > 0) pv += o * fadeAmount();
                }
                if (preFade > 0) --preFade;
                v = clipU3A.process (pv);                         // U3A pre-filter (GROWL / BITE)
                v = clipU3B.process (driveStage.process (v));     // U3B drive gain stage
                const double vo = omega.process (v);
                const double va = alpha.process (v);
                osBuf[k] = smoothCoeffs[0] * vo + smoothCoeffs[1] * va;
            }
            const double wet = os.down (osBuf);

            // Dry is delayed by the oversampler latency so the BLEND sum lines up.
            dryPos = (dryPos + 1) % (int) dryDelay.size();
            dryDelay[(size_t) dryPos] = dry;
            const double dryAligned = dryDelay[(size_t) ((dryPos + 1) % (int) dryDelay.size())];

            // CLEAN TONE: low-pass on the clean signal only (not the bypass path).
            const double cleanLp = cleanFilter.process (dryAligned);
            const double clean = dryAligned + cleanMix * (cleanLp - dryAligned);
            const double mixed = wet + smoothCoeffs[2] * clean;  // BLEND wiper into U8A
            const double effected = outputHP.process (post.process (mixed));
            const double bypassed = dryAligned;  // true bypass level: buffered input
            const double out = effected + smoothBypass * (bypassed - effected);

            data[i] = (float) (out / voltsAtFullScale * smoothOut);
        }
    }

    // Exposed for tests: weights of (Omega path, Alpha path, dry) at the BLEND wiper.
    static std::array<double, 3> potCoefficients (const Controls& c)
    {
        constexpr double Rpot = 100e3, Rw = 50.0; // track and wiper contact resistance
        auto clampFrac = [] (double x) { return std::clamp (x, 1e-4, 1.0 - 1e-4); };
        const double xm = clampFrac (taperLinearB (c.mod));
        const double xl = clampFrac (taperAudioA (c.level));
        const double xb = clampFrac (taperLinearB (c.blend));

        // MOD: pin 1 = Alpha path (via R37 jumper), pin 3 = Omega path.
        const double gm1 = 1.0 / (xm * Rpot + Rw), gm3 = 1.0 / ((1 - xm) * Rpot + Rw);
        // LEVEL: pin 3 = MOD wiper, pin 1 = bias (AC ground).
        const double gl3 = 1.0 / ((1 - xl) * Rpot + Rw), gl1 = 1.0 / (xl * Rpot + Rw);
        // BLEND: pin 3 = LEVEL wiper, pin 1 = dry; wiper drives U8A (high impedance).
        const double gb3 = 1.0 / ((1 - xb) * Rpot + Rw), gb1 = 1.0 / (xb * Rpot + Rw);

        // Nodes: Wm, Wl, Wb.  G * V = I, solved for unit sources one at a time.
        const double G[3][3] = { { gm1 + gm3 + gl3, -gl3, 0 },
                                 { -gl3, gl3 + gl1 + gb3, -gb3 },
                                 { 0, -gb3, gb3 + gb1 } };
        auto solveWb = [&G] (double i0, double i1, double i2)
        {
            double M[3][4] = { { G[0][0], G[0][1], G[0][2], i0 }, { G[1][0], G[1][1], G[1][2], i1 }, { G[2][0], G[2][1], G[2][2], i2 } };
            for (int c = 0; c < 3; ++c)
                for (int r = c + 1; r < 3; ++r)
                {
                    const double f = M[r][c] / M[c][c];
                    for (int k = c; k < 4; ++k) M[r][k] -= f * M[c][k];
                }
            double v[3];
            for (int r = 2; r >= 0; --r)
            {
                double s = M[r][3];
                for (int k = r + 1; k < 3; ++k) s -= M[r][k] * v[k];
                v[r] = s / M[r][r];
            }
            return v[2];
        };
        return { solveWb (gm3, 0, 0),    // Omega (MOD pin 3)
                 solveWb (gm1, 0, 0),    // Alpha (MOD pin 1)
                 solveWb (0, 0, gb1) };  // dry  (BLEND pin 1)
    }

    // DRIVE is a 100k C-taper pot wired as a variable resistor (pin 3 to wiper, wiper tied to pin 1).
    static double driveResistance (double pos) { return 100e3 * (1.0 - taperReverseC (pos)); }

private:
    static std::array<double, 3> hpB (double rc) { return { 0.0, rc, 0.0 }; }
    static std::array<double, 3> hpA (double rc) { return { 0.0, rc, 1.0 }; }
    static double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

    struct SimpleBiquad : Biquad
    {
        void setAnalog (const std::array<double, 3>& B, const std::array<double, 3>& A, double f) { Biquad::setAnalog (B.data(), A.data(), f); }
    };

    // CLEAN TONE knob: 12 dB/oct low-pass swept from 20 kHz (knob up) down to 800 Hz (knob down),
    // faded out over the top 5% of the knob so fully up is exactly flat. Smoothed per block.
    void updateCleanTone (int numSamples)
    {
        const double t = std::clamp (current.cleanTone, 0.0, 1.0);
        const double a = std::exp (-(double) numSamples / (0.03 * fs));
        cleanToneSmooth = t + a * (cleanToneSmooth - t);
        cleanMix = std::clamp ((1.0 - cleanToneSmooth) / 0.05, 0.0, 1.0);
        if (std::abs (cleanToneSmooth - lastCleanTone) < 1e-4) return;
        lastCleanTone = cleanToneSmooth;
        const double fc = std::min (800.0 * std::pow (25.0, cleanToneSmooth), 0.45 * fs);
        const double w = 1.0 / (2.0 * 3.14159265358979323846 * fc);
        const std::array<double, 3> B { 0.0, 0.0, 1.0 }, A { w * w, w / 0.7071, 1.0 };
        cleanFilter.setAnalog (B, A, fs);   // coefficients only; filter memory is kept, so no clicks
    }
    SimpleBiquad cleanFilter;
    double cleanToneSmooth = 1.0, lastCleanTone = -1.0, cleanMix = 0.0;

    static int preIndexFor (bool growl, bool bite) { return (growl ? 2 : 0) + (bite ? 1 : 0); }
    int preFadeLen() const { return (int) (0.015 * fsOS); }
    double fadeAmount() const { return preFade > 0 ? (double) preFade / preFadeLen() : 0.0; }   // weight of the old filter

    // U3B: non-inverting, gain = 1 + (R13 || C7) / (R3 + Rdrive + 1/(s C4)).
    void updateDriveFilter (double rDrive)
    {
        constexpr double R13 = 330e3, C7 = 47e-12, R3 = 3.3e3, C4 = 100e-9;
        const double Rg = R3 + rDrive;
        // (1 + s R13 C7)(1 + s C4 Rg) + s R13 C4  over  (1 + s R13 C7)(1 + s C4 Rg)
        const double A[3] = { R13 * C7 * C4 * Rg, R13 * C7 + C4 * Rg, 1.0 };
        const double B[3] = { A[0], A[1] + R13 * C4, 1.0 };
        driveStage.setAnalog (B, A, fsOS);
    }

    double fs = 48000.0, fsOS = 192000.0;
    Controls current;
    std::array<double, 3> target { 0, 0, 1 }, smoothCoeffs { 0, 0, 1 };
    double smoothDrive = 10e3, smoothBypass = 0, smoothIn = 1, smoothOut = 1;

    Oversampler os;
    SimpleBiquad inputHP, outputHP;
    Biquad driveStage;
    std::array<AnalogCascade<2>, 4> pre;
    int preIndex = 0, prevPreIndex = 0, preFade = 0;
    AnalogCascade<3> omega;
    AnalogCascade<4> alpha;
    AnalogCascade<1> post;
    RailClipper clipU2B, clipU3A, clipU3B;
    std::vector<double> dryDelay;
    int dryPos = 0;
};

} // namespace ao
