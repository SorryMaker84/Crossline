#pragma once

#include <cmath>
#include <cstdint>

namespace CrosslineSurfaceAudio
{
    constexpr int Rate = 24000;
    constexpr double Pi = 3.14159265358979323846;
    struct FStyle
    {
        int Lead;
        int Body;
        float Gain;
    };
    constexpr FStyle Style(bool bMetal)
    {
        // Short fixed audio edit for the game mix. It is not calculated from distance or simulated travel.
        return bMetal ? FStyle{624, 3660, .52f} : FStyle{792, 2328, .68f};
    }

    inline void Write(bool bMetal, std::int16_t* Out)
    {
        const FStyle A = Style(bMetal);
        for (int I = 0; I < A.Lead; ++I) Out[I] = 0;
        std::uint32_t NoiseState = bMetal ? 0x4a632681u : 0x2108ca27u;
        double Smoothed = 0.;
        for (int I = 0; I < A.Body; ++I)
        {
            const double T = static_cast<double>(I) / Rate;
            const double U = static_cast<double>(I) / (A.Body - 1);
            NoiseState = NoiseState * 1664525u + 1013904223u;
            const double White = static_cast<double>(NoiseState >> 16) / 32767.5 - 1.;
            Smoothed += .19 * (White - Smoothed);

            const double Ramp = U < .028 ? U / .028 : 1.;
            const double Tail = 1. - U;
            const double Tone = bMetal
                ? .54 * std::sin(2. * Pi * 1390. * T) + .23 * Tail * std::sin(2. * Pi * 2085. * T)
                    + .16 * Tail * std::sin(2. * Pi * 3270. * T) + .07 * Smoothed
                : .40 * std::sin(2. * Pi * (215. - 37. * U) * T)
                    + .16 * std::sin(2. * Pi * 412. * T) * Tail + .44 * Smoothed;
            Out[A.Lead + I] = static_cast<std::int16_t>(Tone * Ramp * Tail * Tail * 15500.);
        }
    }
}
