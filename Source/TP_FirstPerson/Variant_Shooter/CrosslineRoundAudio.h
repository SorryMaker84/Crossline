#pragma once

class UObject;
namespace CrosslineRoundAudio
{
    enum class EContact : unsigned char { Hit, Elimination, Injury };
    void PlayContact(const UObject* Context, EContact Kind);
}
