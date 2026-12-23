#pragma once
#include "CrosslineEconomy.h"

// Presentation state only: supplied by authoritative input, world-geometry and round state.
// It cannot move actors, run timers, or settle a round.
enum class ECrossSiteReadout : unsigned char
{
    NoSite, Approach, WrongLevel, Blocked, Ready, Capturing, Defending, UnderDisarm, AwaitResult
};

struct FCrossRoundPresentation
{
    static constexpr ECrossSiteReadout Site(bool Available,bool Active,bool PlayerAlive,
        bool InsideXY,bool AtHeight,bool Accessible,float Held,float Disarm)
    {
        if(!Available)return ECrossSiteReadout::NoSite;
        if(Active)
        {
            if(Disarm>0.f)return ECrossSiteReadout::UnderDisarm;  // actual progress keeps priority even after player is out
            return PlayerAlive?ECrossSiteReadout::Defending:ECrossSiteReadout::AwaitResult;
        }
        if(!InsideXY)return ECrossSiteReadout::Approach;
        if(!AtHeight)return ECrossSiteReadout::WrongLevel;
        if(!Accessible)return ECrossSiteReadout::Blocked;
        return Held>0.f?ECrossSiteReadout::Capturing:ECrossSiteReadout::Ready;
    }
    static constexpr bool ShowPrompt(ECrossSiteReadout Status)
    {
        return Status!=ECrossSiteReadout::NoSite && Status!=ECrossSiteReadout::Approach;
    }
    static constexpr bool IsWarning(ECrossSiteReadout Status)
    {
        return Status==ECrossSiteReadout::UnderDisarm || Status==ECrossSiteReadout::Blocked
            || Status==ECrossSiteReadout::WrongLevel;
    }
    // Never round up to a completed-looking 100% before the state changes.
    static constexpr int PendingPercent(float Value,float Target)
    {
        if(!(Value>0.f) || !(Target>0.f))return 0;
        const float Percent=Value*100.f/Target;
        if(Percent>=99.f)return 99;
        return static_cast<int>(Percent);
    }
    static constexpr const wchar_t* Result(ECrossReason Reason,bool Active)
    {
        switch(Reason)
        {
            case ECrossReason::Cleared:return L"守方已全灭";
            case ECrossReason::KnockedOut:return L"你在安放前出局";
            case ECrossReason::Time:return L"回合超时，装置未安放";
            case ECrossReason::Secured:return Active?L"装置已引爆":L"爆破成功";
            case ECrossReason::Disabled:return L"守方已拆除装置";
            default:return L"回合结束";
        }
    }
};
