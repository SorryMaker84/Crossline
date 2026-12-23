#pragma once

#include "CoreMinimal.h"

struct lua_State;
struct FCrosslineBadge
{
    FString Title,Hint;
    int32 Count=0,Goal=1;
    bool bEarned=false;
};

// The VM sees only copies of plain values after a successful round commit.
// One board per world. Snapshot, selection and settlement are the only VM calls.
class FCrosslineCareer final
{
public:
    FCrosslineCareer();
    ~FCrosslineCareer();
    FCrosslineCareer(const FCrosslineCareer&)=delete;
    FCrosslineCareer& operator=(const FCrosslineCareer&)=delete;
    void Select(bool bSquare,bool bPractice,bool bQuick);
    void BeginMatch();
    void RetryPendingSave();
    void Settle(bool bWon,bool bComplete,int32 Site);
    bool IsReady() const {return bReady;}
    bool IsSaved() const {return bSaved;}
    int32 Wins() const {return Stats.Wins;}
    int32 Played() const {return Stats.Played;}
    int32 Best() const {return Stats.Best;}
    int32 Streak() const {return Stats.Streak;}
    const FCrosslineBadge& Card(int32 I) const {check(I>=0 && I<3); return Cards[I];}
    const FString& Unlocked() const { return LastUnlock; }
    FString Summary() const;
    FString NextGoal() const;
    FString Report() const;
private:
    struct FStats { int32 Routes=0,Streak=0,Best=0,Wins=0,Played=0; };
    FStats Stats;
    FCrosslineBadge Cards[3];
    lua_State* VM=nullptr;
    int32 FunctionRef=-1;
    FString Profile,LastUnlock;
    bool bReady=false,bSaved=true,bReadOnly=false;
    bool Evaluate(bool bEvent,bool bWon=false,bool bComplete=false,int32 Site=-1);
    void Disable(const TCHAR* Reason);
    void LoadProfile();
    void StoreProfile();
};
