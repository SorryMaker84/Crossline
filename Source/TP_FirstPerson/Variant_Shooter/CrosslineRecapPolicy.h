#pragma once
#include "CrosslineEconomy.h"

namespace CrosslineRecapPolicy
{
    // Label the stakes of the NEXT round only; never relabel the settled result.
    inline const TCHAR* NextRoundStake(const FCrossMatch& State)
    {
        if (State.Phase != ECrossPhase::Recap || State.Complete()) return TEXT("");
        const bool Ours = State.Wins == State.WinTarget() - 1;
        const bool Theirs = State.Losses == State.WinTarget() - 1;
        if (Ours && Theirs) return TEXT("决胜回合");
        if (Ours) return TEXT("我方局点");
        if (Theirs) return TEXT("对手局点");
        return TEXT("");
    }
}
