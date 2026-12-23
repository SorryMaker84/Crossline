#pragma once
// Decision rules independent of navigation and perception queries.
namespace CrosslineBotPolicy
{
    enum Mode : unsigned char { Patrol=0, Investigate=1, Contact=2, Blinded=3, Terminal=4, Inactive=5 };
    constexpr bool RoundActive(bool livePhase,bool botAlive) { return livePhase && botAlive; }
    constexpr bool CanObserve(bool active,bool blind,bool playerAlive) { return active && !blind && playerAlive; }
    constexpr Mode Select(bool active,bool blind,bool visible,bool terminal,bool memory)
    { return !active ? Inactive : blind ? Blinded : visible ? Contact : terminal ? Terminal : memory ? Investigate : Patrol; }
    enum class Difficulty { Rookie, Regular, Veteran };
    struct Profile { double Reaction, Burst, Rest, AimScale, SightRange, Speed; };
    constexpr Profile Settings(Difficulty d)
    {
        switch(d) {
        case Difficulty::Rookie: return {1.00,.25,.90,1.45,1900.,205.};
        case Difficulty::Veteran: return {.45,.45,.52,.77,2500.,260.};
        default: return {.70,.35,.67,1.00,2300.,235.};
        }
    }
    constexpr bool InView(bool alive,bool held,double d2,double dot,double range=2300.)
    { return alive && d2 < range*range && dot > (held ? .12 : .24); }
    constexpr bool MemoryLive(double now,double deadline) { return now < deadline; }
    constexpr bool RetryStalled(double now,double progressTime,double displacementSq)
    { return now-progressTime >= 1.65 && displacementSq < 35.*35.; }
    enum class TerminalStep { Approach, RecheckArrival, Settle, Hold };
    constexpr double SettleSpeed=35.;
    constexpr TerminalStep TerminalAction(bool access,bool arrived,double speedSquared)
    {
        return access ? (speedSquared<=SettleSpeed*SettleSpeed ? TerminalStep::Hold : TerminalStep::Settle)
            : arrived ? TerminalStep::RecheckArrival : TerminalStep::Approach;
    }
    constexpr bool TerminalCounterSettled(bool holding,bool grounded,bool blind,bool firing,double speedSquared)
    { return holding && grounded && !blind && !firing && speedSquared<=SettleSpeed*SettleSpeed; }

    constexpr unsigned MoveBudget=5;
    // First try the console center, then four offsets rotated by the local seed.
    constexpr int TerminalSlot(unsigned attempt,unsigned phase)
    { return attempt<=1 ? -1 : static_cast<int>((attempt-2+phase)%4u); }
    constexpr bool CanIssue(unsigned issued) { return issued < MoveBudget; }
    constexpr double NextTry(unsigned attempts) { return attempts < 2 ? .38 : attempts < 4 ? .80 : 1.40; }
    constexpr bool CompletionMatches(unsigned activeId,unsigned finishedId)
    { return activeId!=0u && activeId==finishedId; }
    constexpr double SearchYaw(double elapsed,int sign)
    { return sign * (elapsed < .42 ? 0. : elapsed < 1.04 ? 53. : elapsed < 1.68 ? -61. : 16.); }
    constexpr unsigned RouteSeed(int x,int y,unsigned round)
    {
        unsigned u=static_cast<unsigned>(x)*73856093u ^ static_cast<unsigned>(y)*19349663u ^ round*83492791u;
        u ^= u>>16u; u *= 0x7feb352du; u ^= u>>15u; u *= 0x846ca68bu; u ^= u>>16u;
        return u ? u : 0x9e3779b9u;
    }
    struct Deck {
        unsigned indices[8]{}, Count=0, Cursor=0, State=1, Last=8;
        constexpr unsigned Draw() { State^=State<<13u; State^=State>>17u; State^=State<<5u; return State; }
        constexpr void Refill() {
            for(unsigned i=0;i<Count;++i) indices[i]=i;
            for(unsigned i=Count;i>1;--i) {const unsigned j=Draw()%i,k=i-1,t=indices[k]; indices[k]=indices[j]; indices[j]=t;}
            if(Count>1 && indices[0]==Last){const unsigned t=indices[0]; indices[0]=indices[1]; indices[1]=t;}
            Cursor=0;
        }
        constexpr void Init(unsigned count,unsigned seed) {Count=count<8?count:8; State=seed?seed:1; Last=8; Refill();}
        constexpr unsigned Next() {if(!Count) return 8; if(Cursor==Count) Refill(); return Last=indices[Cursor++];}
    };
}
