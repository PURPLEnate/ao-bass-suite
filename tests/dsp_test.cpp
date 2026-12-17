// Offline checks for the circuit model: stability, levels, latency, control behaviour, speed.
#include "../Source/AODSP.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace ao;

static double rmsDb (const std::vector<float>& v, size_t from)
{
    double s = 0; for (size_t i = from; i < v.size(); ++i) s += (double) v[i] * v[i];
    return 10 * std::log10 (s / (v.size() - from) + 1e-30);
}
static std::vector<float> run (double fs, Controls c, double freq, double ampDbfs, double seconds = 0.5)
{
    Circuit ckt; ckt.setControls (c); ckt.prepare (fs);
    std::vector<float> x ((size_t) (fs * seconds));
    const double A = std::pow (10.0, ampDbfs / 20.0);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (A * std::sin (2 * kPi * freq * i / fs));
    for (size_t i = 0; i < x.size(); i += 512) ckt.process (x.data() + i, (int) std::min<size_t> (512, x.size() - i));
    return x;
}
int main()
{
    int fails = 0;
    auto expect = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++fails; };

    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Controls c; Circuit ckt; ckt.prepare (fs);
        std::printf ("fs %.0f latency %d\n", fs, ckt.latencySamples());
        auto y = run (fs, c, 110, -12);
        bool finite = true; for (float v : y) finite &= std::isfinite (v);
        expect (finite, "finite output");
    }
    // Blend fully dry should be unity (apart from the post filter's small dip).
    { Controls c; c.blend = 0; auto y = run (48000, c, 220, -12); std::printf ("dry-only level %.2f dB (input -15.05)\n", rmsDb (y, 12000)); expect (std::abs (rmsDb (y, 12000) + 15.05) < 0.3, "dry-only unity"); }
    { Controls c; c.bypass = true; auto y = run (48000, c, 220, -12); expect (std::abs (rmsDb (y, 12000) + 15.05) < 0.1, "bypass unity"); }
    // Level / drive / mod sweeps
    std::printf ("\nBlend full wet, A string 55 Hz at -12 dBFS\n level\\drive  0     0.25  0.5   0.75  1\n");
    for (double lv : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        std::printf ("  %.2f   ", lv);
        for (double dr : { 0.0, 0.25, 0.5, 0.75, 1.0 }) { Controls c; c.blend = 1; c.level = lv; c.drive = dr; std::printf ("%6.1f", rmsDb (run (48000, c, 55, -12), 12000)); }
        std::printf ("\n");
    }
    std::printf ("\nPot weights (omega, alpha, dry):\n");
    for (double m : { 0.0, 0.5, 1.0 }) for (double b : { 0.0, 0.5, 1.0 })
    { Controls c; c.mod = m; c.blend = b; c.level = 0.5; auto w = Circuit::potCoefficients (c); std::printf (" mod %.1f blend %.1f -> %.3f %.3f %.3f\n", m, b, w[0], w[1], w[2]); }

    std::printf ("\nDrive stage gain (dB) at 1 kHz vs knob:\n");
    for (double d : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    { double R = Circuit::driveResistance (d); double g = 1 + 330e3 / (3.3e3 + R); std::printf (" %.2f -> %.1f dB\n", d, 20 * std::log10 (g)); }

    // Spectrum check of wet signal: odd/even harmonics at moderate drive
    {
        Controls c; c.blend = 1; c.level = 1; c.drive = 0.5;
        auto y = run (48000, c, 100, -18, 1.0);
        std::printf ("\nHarmonics (dB rel fundamental) 100 Hz, drive noon: ");
        auto amp = [&] (double f) { double re = 0, im = 0; for (size_t i = 24000; i < 48000; ++i) { re += y[i] * std::cos (2 * kPi * f * i / 48000); im += y[i] * std::sin (2 * kPi * f * i / 48000); } return std::hypot (re, im); };
        double a1 = amp (100);
        for (int h = 2; h <= 7; ++h) std::printf ("H%d %.1f  ", h, 20 * std::log10 (amp (100.0 * h) / a1));
        std::printf ("\n");
        // aliasing check: 3.1 kHz tone at high drive, look for energy at non-harmonic bins
        auto z = run (48000, Controls { 1, 1, 1, 0.5 }, 3100, -12, 1.0);
        double re = 0, im = 0; for (size_t i = 24000; i < 48000; ++i) { re += z[i] * std::cos (2 * kPi * 1100 * i / 48000); im += z[i] * std::sin (2 * kPi * 1100 * i / 48000); }
        double re1 = 0, im1 = 0; for (size_t i = 24000; i < 48000; ++i) { re1 += z[i] * std::cos (2 * kPi * 3100 * i / 48000); im1 += z[i] * std::sin (2 * kPi * 3100 * i / 48000); }
        std::printf ("Alias product at 1.1 kHz from 3.1 kHz tone: %.1f dB rel fundamental\n", 20 * std::log10 (std::hypot (re, im) / std::hypot (re1, im1)));
    }
    // Speed
    {
        Circuit ckt; Controls c; ckt.prepare (48000); ckt.setControls (c);
        std::vector<float> buf (48000 * 10); for (size_t i = 0; i < buf.size(); ++i) buf[i] = 0.3f * std::sin (i * 0.01);
        auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < buf.size(); i += 256) ckt.process (buf.data() + i, 256);
        double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("\nCPU: 10 s of audio in %.3f s (%.1f%% of one core)\n", sec, sec * 10);
    }
    std::printf ("\n%d failures\n", fails);
    return fails;
}
