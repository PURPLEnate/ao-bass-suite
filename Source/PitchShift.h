// Transpose (whole-plug-in pitch shift, -12..+12 semitones): low-latency time-domain shifter.
// Two read heads sweep a delay line at the new pitch and splice with a crossfade; each splice
// point is chosen by cross-correlation (WSOLA style) so bass waveforms line up instead of phasing.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace ao
{
class LiveShifter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        corrLen = ms (6.0);
        searchLen = ms (26.0);       // longest bass period we align (about 38 Hz)
        sweepLen = ms (12.0);        // short sweep keeps the delay (latency) low
        fadeLen = ms (8.0);
        size = 1;
        while (size < ms (200.0)) size <<= 1;
        mask = size - 1;
        buf.assign ((size_t) size, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        w = 0;
        heads[0] = { (double) latencyFor (1.0), 1.0 };
        heads[1] = { 0.0, 0.0 };
        fading = 0;
    }

    // Average delay through the shifter; reported to the host as latency.
    int latencyFor (double ratio) const
    {
        const double lo = corrLen * std::max (1.0, ratio) + ms (1.0);
        return (int) (lo + (searchLen + sweepLen) * 0.5);
    }

    void setRatio (double r) { ratio = r; }

    float process (float x)
    {
        buf[(size_t) (w & mask)] = x;

        const double lo = corrLen * std::max (1.0, ratio) + ms (1.0);
        const double hi = lo + searchLen + sweepLen;
        auto& a = heads[active];
        if (fading == 0 && (a.delay > hi || a.delay < lo))
            splice (lo, hi);

        double y = 0;
        if (fading > 0)
        {
            const double t = 1.0 - (double) fading / fadeLen;          // 0 -> 1
            const double gNew = std::sin (0.5 * 3.14159265358979 * t);
            const double gOld = std::cos (0.5 * 3.14159265358979 * t);
            y = gNew * read (heads[active].delay) + gOld * read (heads[1 - active].delay);
            --fading;
        }
        else
            y = read (a.delay);

        for (auto& h : heads) h.delay += 1.0 - ratio;
        ++w;
        return (float) y;
    }

private:
    struct Head { double delay = 0, unused = 0; };  // unused kept for aggregate init

    int ms (double m) const { return (int) std::lround (m * 0.001 * fs); }

    // 4-point Hermite interpolation at (w - delay).
    double read (double delay) const
    {
        const double pos = (double) w - delay;
        const long i = (long) std::floor (pos);
        const double f = pos - (double) i;
        const double xm1 = buf[(size_t) ((i - 1) & mask)], x0 = buf[(size_t) (i & mask)],
                     x1 = buf[(size_t) ((i + 1) & mask)], x2 = buf[(size_t) ((i + 2) & mask)];
        const double c1 = 0.5 * (x1 - xm1), c2 = xm1 - 2.5 * x0 + 2 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    void splice (double lo, double hi)
    {
        const auto& old = heads[active];
        // Candidate region for the new head: the far end of the sweep, so it has room to travel.
        const bool down = ratio < 1.0;                 // delay grows when shifting down
        const double base = down ? lo : hi - searchLen;

        // Compare what the old head is about to play with what each candidate would play.
        const int step = std::max (1, corrLen / 96);
        double bestScore = -1e30, bestK = down ? 0 : searchLen;
        for (int k = 0; k <= searchLen; k += 2)
        {
            const double cand = base + k;
            double xy = 0, yy = 1e-12;
            for (int j = 0; j < corrLen; j += step)
            {
                // Sample j steps ahead: a head at delay d will read (now - d + j * ratio).
                const double o = read (old.delay - j * ratio);
                const double c = read (cand - j * ratio);
                xy += o * c; yy += c * c;
            }
            const double score = xy / std::sqrt (yy);
            if (score > bestScore) { bestScore = score; bestK = k; }
        }
        active = 1 - active;
        heads[active].delay = base + bestK;
        fading = fadeLen;
    }

    double fs = 48000, ratio = 1;
    int corrLen = 384, searchLen = 1248, sweepLen = 1440, fadeLen = 480;
    int size = 1, mask = 0, fading = 0, active = 0;
    long w = 0;
    std::vector<float> buf;
    Head heads[2];
};

} // namespace ao
