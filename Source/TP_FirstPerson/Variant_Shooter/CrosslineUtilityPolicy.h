#pragma once

namespace CrosslineUtilityPolicy
{
    // Rules for an arcade screen cue only. Inputs are normalized from the game camera.
    constexpr float FlashExposure(float FacingDot, float DistanceFraction, bool bClear)
    {
        if (!bClear || DistanceFraction < 0.f || DistanceFraction >= 1.f || FacingDot <= .30f)
            return 0.f;
        const float Facing = (FacingDot - .30f) / .70f;
        const float Near = 1.f - DistanceFraction;
        return Facing * (.4f + .6f * Near);
    }
    constexpr bool IsFieldEligible(float PlanarDistanceFraction, float HeightFraction, bool bClear)
    {
        return bClear && PlanarDistanceFraction >= 0.f && PlanarDistanceFraction <= 1.f &&
            HeightFraction >= 0.f && HeightFraction <= 1.f;
    }
}
