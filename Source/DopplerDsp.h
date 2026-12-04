#pragma once
#include <cmath>
#include <vector>
#include <juce_core/juce_core.h>

// Klangbild Doppler – künstliche Doppelspur (ADT).
// Jede Kopie: Verzögerung mit langsamer Schwankung (Bandlauf bzw. menschliches Timing) + kleiner
// Tonhöhenversatz über einen Zwei-Abgriff-Pitchshifter mit Überblendung.
namespace doppler
{
struct DelayLine
{
    std::vector<float> buf;
    int w = 0, mask = 0;
    void prepare (int maxSamples)
    {
        int n = 1; while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
    }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d in Samples (>= 1), kubische Interpolation
    inline float read (double d) const
    {
        double rp = (double) w - d;
        while (rp < 0) rp += (double) (mask + 1);
        const int i1 = (int) rp;
        const float f = (float) (rp - i1);
        const float y0 = buf[(size_t) ((i1 - 1) & mask)], y1 = buf[(size_t) (i1 & mask)];
        const float y2 = buf[(size_t) ((i1 + 1) & mask)], y3 = buf[(size_t) ((i1 + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
};

// langsames, glattes Zufallssignal (−1 … 1)
struct Wander
{
    juce::Random rnd;
    double cur = 0, target = 0, inc = 0;
    int left = 0;
    explicit Wander (int seed = 1) : rnd (seed) {}
    inline double next (double sr, double meanSeconds)
    {
        if (left <= 0)
        {
            target = rnd.nextDouble() * 2.0 - 1.0;
            left = juce::jmax (1, (int) (sr * meanSeconds * (0.6 + 0.8 * rnd.nextDouble())));
            inc = (target - cur) / left;
        }
        --left;
        cur += inc;
        return cur;
    }
};

struct Voice
{
    double phase = 0;          // Pitchshifter-Fenster 0..1
    double lfo = 0;            // Bandlauf-Schwankung
    Wander timing { 1 }, pitchW { 2 }, level { 3 };
    float lp = 0;              // Ton der Kopie
    void seed (int s) { timing = Wander (s * 11 + 1); pitchW = Wander (s * 13 + 2); level = Wander (s * 17 + 3); lfo = 0.37 * s; }
};
} // namespace doppler
