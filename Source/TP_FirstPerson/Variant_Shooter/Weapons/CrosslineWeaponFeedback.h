#pragma once

// Presentation states do not authorize actions. The character owns round/equip/reload/knife gates.
enum class ECrossWeaponState : unsigned char { Blocked, Equipping, Reloading, Empty, Cooldown, Ready };
enum class ECrossWeaponCue : unsigned char { None, Equip, Shot, Dry, ReloadStart, ReloadComplete, KnifeSwing, ImpactConcrete, ImpactMetal, Count };

struct FCrossWeaponCueStamp
{
    ECrossWeaponCue Kind = ECrossWeaponCue::None;
    unsigned int Serial = 0;
    double WorldTime = 0.0;

    void Record(ECrossWeaponCue InKind, double Now)
    {
        Kind = InKind;
        ++Serial;
        WorldTime = Now;
    }
};

class AActor;
namespace UE::Math { template<typename T> struct TVector; }

namespace CrossWeaponFeedback
{
    constexpr ECrossWeaponState Classify(bool bAllowed, bool bEquipping, bool bReloading, bool bEmpty, bool bCooling)
    {
        if (!bAllowed) return ECrossWeaponState::Blocked;
        if (bEquipping) return ECrossWeaponState::Equipping;
        if (bReloading) return ECrossWeaponState::Reloading;
        if (bEmpty) return ECrossWeaponState::Empty;
        if (bCooling) return ECrossWeaponState::Cooldown;
        return ECrossWeaponState::Ready;
    }

    // Local player presentation only. Does not produce AI perception noise or change gameplay.
    void Play(const AActor* Holder, ECrossWeaponCue Cue, bool bBrighter = false);
    void PlaySurfaceImpact(const AActor* Holder, bool bMetal, const UE::Math::TVector<double>& Location);
}
