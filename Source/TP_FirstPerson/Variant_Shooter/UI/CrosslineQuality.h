#pragma once

#include "CoreTypes.h"

class AShooterGameMode;

namespace CrosslineQuality
{
    enum class EPreset : uint8 { Custom, Fidelity, Smooth };

    // Read the active engine groups. Opening the menu never chooses a preset.
    EPreset Current();

    // Standalone menu action. Returns true only after applying AND saving.
    bool Apply(AShooterGameMode& Mode, EPreset Choice);
}
