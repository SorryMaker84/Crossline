#pragma once
#include "CoreMinimal.h"

enum class ECrossUtilityKind : uint8 { Flash, Pulse, Fire, Mist };
enum class ECrossUtilityState : uint8 { Flight, Burst, Area, Expired };

struct FCrossUtilityReceipt
{
    ECrossUtilityKind Kind = ECrossUtilityKind::Flash;
    ECrossUtilityState State = ECrossUtilityState::Flight;
    FVector Center = FVector::ZeroVector;
    double StartWorldTime = 0.0;
    double ExpiryWorldTime = 0.0;
    float Radius = 0.f;
    int32 PulseCount = 0;
    int32 AffectedLast = 0;
    int32 AffectedTotal = 0; // Applications, not unique pawns, for a persistent field.
    int32 VisiblePieces = 0;
};
