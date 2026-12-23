#pragma once

#include "CoreMinimal.h"

enum class ECrossFootfall : uint8 { Quiet, Run, Sprint };

struct FCrossFootfallCadence
{
    FVector LastLocation = FVector::ZeroVector;
    double Distance = 0.;
    bool bHasLastLocation = false;

    void Reset()
    {
        Distance = 0.;
        bHasLastLocation = false;
    }

    bool Advance(const FVector& Location, float Delta, float SpeedCap, bool bGroundedAndMoving, ECrossFootfall Gait)
    {
        if (!bGroundedAndMoving || Delta <= 0.f || Delta > .25f)
        {
            Reset();
            return false;
        }
        const double Travel = bHasLastLocation ? FVector::Dist2D(LastLocation, Location) : 0.;
        LastLocation = Location;
        bHasLastLocation = true;
        if (Travel <= 3. * Delta || Travel > SpeedCap * Delta * 1.6 + 4.)
        {
            Distance = 0.;
            return false;
        }
        const double Stride = Gait == ECrossFootfall::Sprint ? 148. : Gait == ECrossFootfall::Quiet ? 94. : 118.;
        Distance += Travel;
        if (Distance < Stride) return false;
        Distance = FMath::Fmod(Distance, Stride);
        return true;
    }
};
