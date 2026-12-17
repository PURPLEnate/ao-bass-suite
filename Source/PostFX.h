// Noise gate and post-cab parametric EQ. Plain C++, no framework dependency.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <tuple>

namespace ao
{
//==============================================================================
// Simple, transparent gate: peak detector with hysteresis, hold and smoothed gain.
class NoiseGate
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        env = 0; gain = 1; holdLeft = 0; open = true;
        attackCoef = std::exp (-1.0 / (0.0005 * fs));   // detector attack 0.5 ms
        detReleaseCoef = std::exp (-1.0 / (0.010 * fs)); // detector release 10 ms
        openCoef = std::exp (-1.0 / (0.001 * fs));       // gate opens in ~1 ms
    }

    void setParameters (double thresholdDb, double releaseMs)
    {
        openThresh = std::pow (10.0, thresholdDb / 20.0);
        closeThresh = openThresh * 0.5;   // 6 dB hysteresis so it doesn't chatter
        closeCoef = std::exp (-1.0 / (std::max (1.0, releaseMs) * 0.001 * fs));
    }

    // Returns the gain to apply for this sample, given the detector input level.
    inline double process (double level)
    {
        level = std::abs (level);
        env = level > env ? level + attackCoef * (env - level) : level + detReleaseCoef * (env - level);
        if (env >= openThresh) { open = true; holdLeft = (int) (0.020 * fs); }
        else if (env < closeThresh)
        {
            if (holdLeft > 0) --holdLeft;
            else open = false;
        }
        const double target = open ? 1.0 : 0.0;
        gain = target + (open ? openCoef : closeCoef) * (gain - target);
        return gain;
    }

    bool isOpen() const { return open; }

private:
    double fs = 48000, env = 0, gain = 1;
    double openThresh = 0.001, closeThresh = 0.0005;
    double attackCoef = 0, detReleaseCoef = 0, openCoef = 0, closeCoef = 0;
    int holdLeft = 0;
    bool open = true;
};

//==============================================================================
struct EqSettings
{
    bool hpOn = true;  double hpFreq = 35;
    bool lpOn = true;  double lpFreq = 9000;
    double lsFreq = 100, lsGain = 0;
    double p1Freq = 500, p1Gain = 0, p1Q = 1.0;
    double p2Freq = 2000, p2Gain = 0, p2Q = 1.0;
    double hsFreq = 5000, hsGain = 0;

    auto tie() const { return std::tie (hpOn, hpFreq, lpOn, lpFreq, lsFreq, lsGain, p1Freq, p1Gain, p1Q, p2Freq, p2Gain, p2Q, hsFreq, hsGain); }
    bool operator== (const EqSettings& o) const { return tie() == o.tie(); }
};

struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    // Magnitude response at frequency f for sample rate fs.
    double magnitude (double f, double fs) const
    {
        const std::complex<double> z1 = std::polar (1.0, -2.0 * 3.14159265358979323846 * f / fs), z2 = z1 * z1;
        return std::abs ((b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2));
    }
};

// RBJ "Audio EQ Cookbook" designs.
namespace rbj
{
    inline BiquadCoeffs make (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }
    inline double w0 (double f, double fs) { return 2.0 * 3.14159265358979323846 * std::clamp (f, 10.0, fs * 0.49) / fs; }

    inline BiquadCoeffs highPass (double f, double fs, double q = 0.7071)
    {
        const double w = w0 (f, fs), c = std::cos (w), al = std::sin (w) / (2 * q);
        return make ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    inline BiquadCoeffs lowPass (double f, double fs, double q = 0.7071)
    {
        const double w = w0 (f, fs), c = std::cos (w), al = std::sin (w) / (2 * q);
        return make ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    inline BiquadCoeffs peak (double f, double fs, double gainDb, double q)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = w0 (f, fs), c = std::cos (w), al = std::sin (w) / (2 * q);
        return make (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    inline BiquadCoeffs lowShelf (double f, double fs, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = w0 (f, fs), c = std::cos (w), al = std::sin (w) / 2 * std::sqrt (2.0);
        const double sa = 2 * std::sqrt (A) * al;
        return make (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                     (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    inline BiquadCoeffs highShelf (double f, double fs, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = w0 (f, fs), c = std::cos (w), al = std::sin (w) / 2 * std::sqrt (2.0);
        const double sa = 2 * std::sqrt (A) * al;
        return make (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                     (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
}

// The six EQ stages in signal order. Disabled filters are left out entirely.
inline std::array<BiquadCoeffs, 6> designEq (const EqSettings& s, double fs, std::array<bool, 6>& active)
{
    std::array<BiquadCoeffs, 6> c;
    c[0] = rbj::highPass (s.hpFreq, fs);              active[0] = s.hpOn;
    c[1] = rbj::lowShelf (s.lsFreq, fs, s.lsGain);    active[1] = std::abs (s.lsGain) > 0.01;
    c[2] = rbj::peak (s.p1Freq, fs, s.p1Gain, s.p1Q); active[2] = std::abs (s.p1Gain) > 0.01;
    c[3] = rbj::peak (s.p2Freq, fs, s.p2Gain, s.p2Q); active[3] = std::abs (s.p2Gain) > 0.01;
    c[4] = rbj::highShelf (s.hsFreq, fs, s.hsGain);   active[4] = std::abs (s.hsGain) > 0.01;
    c[5] = rbj::lowPass (s.lpFreq, fs);               active[5] = s.lpOn;
    return c;
}

class ParametricEq
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); dirty = true; }
    void reset() { for (auto& ch : state) for (auto& st : ch) st = {}; }

    void setSettings (const EqSettings& s)
    {
        if (! dirty && s == settings) return;
        settings = s;
        coeffs = designEq (s, fs, active);
        dirty = false;
    }

    void process (float* data, int n, int channel)
    {
        auto& st = state[(size_t) std::min (channel, 1)];
        for (size_t k = 0; k < 6; ++k)
        {
            if (! active[k]) continue;
            const auto& c = coeffs[k];
            double z1 = st[k].z1, z2 = st[k].z2;
            for (int i = 0; i < n; ++i)
            {
                const double x = data[i];
                const double y = c.b0 * x + z1;
                z1 = c.b1 * x - c.a1 * y + z2;
                z2 = c.b2 * x - c.a2 * y;
                data[i] = (float) y;
            }
            st[k].z1 = z1; st[k].z2 = z2;
        }
    }

private:
    struct State { double z1 = 0, z2 = 0; };
    double fs = 48000;
    bool dirty = true;
    EqSettings settings;
    std::array<BiquadCoeffs, 6> coeffs;
    std::array<bool, 6> active {};
    std::array<std::array<State, 6>, 2> state {};
};
} // namespace ao

namespace ao
{
//==============================================================================
// Linkwitz-Riley 4th-order crossover (two cascaded Butterworth sections per side).
class Crossover
{
public:
    void prepare (double sampleRate) { fs = sampleRate; setFrequency (freq, true); reset(); }
    void reset() { for (auto& c : st) for (auto& s : c) s = {}; }
    void setFrequency (double f, bool force = false)
    {
        if (! force && std::abs (f - freq) < 0.01) return;
        freq = f;
        lp = rbj::lowPass (f, fs, 0.7071);
        hp = rbj::highPass (f, fs, 0.7071);
    }
    inline void split (double x, int ch, double& low, double& high)
    {
        auto& s = st[(size_t) std::min (ch, 1)];
        low = run (lp, s[0], run (lp, s[1], x));
        high = run (hp, s[2], run (hp, s[3], x));
    }

private:
    struct S { double z1 = 0, z2 = 0; };
    static inline double run (const BiquadCoeffs& c, S& s, double x)
    {
        const double y = c.b0 * x + s.z1;
        s.z1 = c.b1 * x - c.a1 * y + s.z2;
        s.z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    double fs = 48000, freq = 120;
    BiquadCoeffs lp, hp;
    std::array<std::array<S, 4>, 2> st {};
};

//==============================================================================
// One-knob compressor for the clean low band: more knob = lower threshold and higher ratio.
class LowCompressor
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; env = 0;
        att = std::exp (-1.0 / (0.010 * fs));
        rel = std::exp (-1.0 / (0.150 * fs));
    }
    void setAmount (double a)
    {
        amount = std::clamp (a, 0.0, 1.0);
        threshDb = -8.0 - 26.0 * amount;
        ratio = 1.5 + 2.5 * amount;
        makeupDb = -threshDb * (1.0 - 1.0 / ratio) * 0.5;   // give back about half the reduction at threshold-ish levels
    }
    // Returns the gain for this sample, from a linked detector level.
    inline double gainFor (double level)
    {
        if (amount <= 0.0) return 1.0;
        const double sq = level * level;
        env = sq > env ? sq + att * (env - sq) : sq + rel * (env - sq);
        const double lvlDb = 10.0 * std::log10 (env + 1e-12) + 3.0;  // RMS -> roughly peak-referenced
        const double over = lvlDb - threshDb;
        const double grDb = over > 0 ? over * (1.0 - 1.0 / ratio) : 0.0;
        return std::pow (10.0, (makeupDb - grDb) / 20.0);
    }

private:
    double fs = 48000, env = 0, att = 0, rel = 0, amount = 0.3, threshDb = -16, ratio = 2.25, makeupDb = 0;
};
} // namespace ao

namespace ao
{
//==============================================================================
// "Brighten": a dynamic air/presence lift in the style of the Dolby-A-derived exciters
// (Fresh Air and similar). Two high-passed bands (about 3 kHz "presence" and 9.5 kHz "air")
// each go through a fast compressor and are added back in parallel. Quiet top end gets lifted
// up to about +10 dB, while loud, already-bright material is lifted much less, so it opens up
// dark cabs without making pick attack or fret noise harsh.
class Brightener
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        mid = rbj::highPass (3000.0, fs, 0.5);
        high = rbj::highPass (9500.0, fs, 0.5);
        att = std::exp (-1.0 / (0.002 * fs));
        rel = std::exp (-1.0 / (0.060 * fs));
        reset();
    }
    void reset() { for (auto& c : ch) c = {}; }
    void setAmount (double a) { amount = std::clamp (a, 0.0, 1.0); }
    bool active() const { return amount > 0.001; }

    void process (float* data, int n, int channel)
    {
        auto& c = ch[(size_t) std::min (channel, 1)];
        const double kMid = amount * 1.3, kHigh = amount * 2.16;   // 2.16 -> +10 dB at low levels
        for (int i = 0; i < n; ++i)
        {
            const double x = data[i];
            const double sm = run (mid, c.m1, c.m2, x);
            const double sh = run (high, c.h1, c.h2, x);
            c.em = follow (c.em, std::abs (sm));
            c.eh = follow (c.eh, std::abs (sh));
            data[i] = (float) (x + kMid * sm / (1.0 + c.em / threshold) + kHigh * sh / (1.0 + c.eh / threshold));
        }
    }

private:
    struct S { double z1 = 0, z2 = 0; };
    struct Ch { S m1, m2, h1, h2; double em = 0, eh = 0; };
    static inline double one (const BiquadCoeffs& k, S& s, double x)
    {
        const double y = k.b0 * x + s.z1;
        s.z1 = k.b1 * x - k.a1 * y + s.z2;
        s.z2 = k.b2 * x - k.a2 * y;
        return y;
    }
    // 12 dB/oct like Dolby A's bands: its +90 degree phase at the corner adds to the dry signal instead of cancelling it.
    static inline double run (const BiquadCoeffs& k, S& a, S&, double x) { return one (k, a, x); }
    inline double follow (double e, double v) const { return v > e ? v + att * (e - v) : v + rel * (e - v); }

    double fs = 48000, amount = 0, att = 0, rel = 0;
    static constexpr double threshold = 0.02;   // about -34 dBFS, like Dolby A's low-level region
    BiquadCoeffs mid, high;
    std::array<Ch, 2> ch {};
};
} // namespace ao
