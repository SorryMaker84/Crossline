#pragma once

// Offline Crossline match policy; no engine, input, timer or renderer dependencies.
// Crossline units/prices are original for a short first-to-four match.
enum class ECrossPhase : unsigned char { Menu, Buy, Live, Recap, Match };
enum class ECrossReason : unsigned char { None, Cleared, KnockedOut, Time, Secured, Disabled };
enum class ECrossPurchase : unsigned char { None, Equipped, Refunded, AlreadySelected, Insufficient, Closed, Stowed, Reequipped, ArmorEquipped, ArmorInsufficient };

struct FCrossArmorOffer
{
    int Price=300, Capacity=50, AbsorptionPercent=50;
};

struct FCrossEconomyReceipt
{
    int Opening=0, Spent=0, ScheduledAward=0, Award=0, Closing=0;
    int TierBefore=0, TierAfter=0;
    int ArmorSpent=0;
    float ArmorAbsorbed=0.f;
    bool bSurvived=false, bHadRifle=false, bCarriesRifle=false;
};

// Read directly by the HUD. Only the public timeline survives in GameState.
struct FCrossMatch
{
    static constexpr int Target=4, MaxRounds=Target*2-1;
    static constexpr double RecapSeconds=6.;
    static constexpr float ArmSeconds=2.75f, DisarmSeconds=3.25f;
    ECrossPhase Phase=ECrossPhase::Menu;
    ECrossReason Reason=ECrossReason::None;
    ECrossReason History[MaxRounds]={};
    double Deadline=0.;
    int Round=0, Wins=0, Losses=0;
    bool bTerminalActive=false;
    FCrossArmorOffer ArmorOffer;

    static bool IsWin(ECrossReason Why) {return Why==ECrossReason::Cleared || Why==ECrossReason::Secured;}
    bool bQuick=false;
    int WinTarget() const { return bQuick?2:Target; }
    int RoundLimit() const { return WinTarget()*2-1; }
    bool Complete() const {return Wins>=WinTarget() || Losses>=WinTarget();}
    double Left(double Now) const {return Now<Deadline ? Deadline-Now : 0.;}
protected:
    double FreezeOpened=0.;
};

// One player's cross-life account. Armor is cleared by Next, not by Pawn destruction.
struct FCrossWallet
{
    static constexpr int StartingCredits=800, RiflePrice=650, CreditCap=4000;
    static constexpr int WinGrant=850, LossBase=350, LossStep=150, MaxLossTier=3;
    ECrossPurchase LastPurchase=ECrossPurchase::None;
    FCrossEconomyReceipt Ledger[FCrossMatch::MaxRounds]={};
    int Credits=0, LastAward=0, LossTier=0;
    float ArmorLeft=0.f;
    bool bRifle=false, bOwnsRifle=false, bPurchasedThisFreeze=false;

    int NextLossAward() const {return LossBase+LossTier*LossStep;}
    bool CanBuyRifle() const {return bOwnsRifle || Credits>=RiflePrice;}
    bool HasArmorReceipt(int Round) const {return Round>0 && Round<=FCrossMatch::MaxRounds && Ledger[Round-1].ArmorSpent>0;}
};

// Short-lived value transaction, also usable by engine-free tests. No UObject references.
struct FCrossRound : FCrossMatch, FCrossWallet
{
    FCrossRound()=default;
    FCrossRound(const FCrossMatch& InMatch, const FCrossWallet& InWallet)
        : FCrossMatch(InMatch), FCrossWallet(InWallet) {}
    bool BoughtArmor() const {return HasArmorReceipt(Round);}
    void Begin(double Now, FCrossArmorOffer Offer={})
    {
        *this=FCrossRound{}; ArmorOffer=Offer; Credits=StartingCredits; Next(Now);
    }
    void Next(double Now)
    {
        if(Complete() || (Round==0 ? Phase!=ECrossPhase::Menu : Phase!=ECrossPhase::Recap)) return;
        ++Round; bTerminalActive=false; bPurchasedThisFreeze=false; ArmorLeft=0.f;
        Reason=ECrossReason::None; LastPurchase=ECrossPurchase::None; LastAward=0;
        Ledger[Round-1].Opening=Credits;
        Phase=ECrossPhase::Buy; FreezeOpened=Now; Deadline=Now+(Round==1?20.:12.);
    }

    // Closed-on-deadline: safe even if a UI callback beats the world's phase Tick.
    bool Buy(bool WantRifle, double Now)
    {
        if(Phase!=ECrossPhase::Buy || !(Now>=FreezeOpened && Now<Deadline))
        {LastPurchase=ECrossPurchase::Closed;return false;}
        if(WantRifle==bRifle) {LastPurchase=ECrossPurchase::AlreadySelected;return true;}
        if(WantRifle)
        {
            if(!CanBuyRifle()) {LastPurchase=ECrossPurchase::Insufficient;return false;}
            if(!bOwnsRifle)
            {
                Credits-=RiflePrice; bOwnsRifle=true; bPurchasedThisFreeze=true;
                LastPurchase=ECrossPurchase::Equipped;
            }
            else LastPurchase=ECrossPurchase::Reequipped;
            bRifle=true;
        }
        else
        {
            bRifle=false;
            if(bPurchasedThisFreeze)
            {
                Credits+=RiflePrice; bOwnsRifle=false; bPurchasedThisFreeze=false;
                LastPurchase=ECrossPurchase::Refunded;
            }
            else LastPurchase=ECrossPurchase::Stowed;  // carried gear has no resale value
        }
        return true;
    }
    bool Engage(double Now)
    {
        if(Phase!=ECrossPhase::Buy || !(Now>=FreezeOpened))return false;
        bPurchasedThisFreeze=false; Phase=ECrossPhase::Live; Deadline=Now+82.; return true;
    }
    bool BuyArmor(double Now)
    {
        if(Phase!=ECrossPhase::Buy || !(Now>=FreezeOpened && Now<Deadline))
        {LastPurchase=ECrossPurchase::Closed;return false;}
        if(BoughtArmor()) {LastPurchase=ECrossPurchase::AlreadySelected;return true;}
        if(Credits<ArmorOffer.Price) {LastPurchase=ECrossPurchase::ArmorInsufficient;return false;}
        Credits-=ArmorOffer.Price;
        Ledger[Round-1].ArmorSpent=ArmorOffer.Price;
        ArmorLeft=static_cast<float>(ArmorOffer.Capacity);
        LastPurchase=ECrossPurchase::ArmorEquipped;
        return true;
    }
    float DamageAfterArmor(float Incoming)
    {
        if(Phase!=ECrossPhase::Live || ArmorLeft<=0.f || !(Incoming>0.f))return Incoming;
        const float Share=Incoming*(ArmorOffer.AbsorptionPercent/100.f);
        const float Absorbed=Share<ArmorLeft?Share:ArmorLeft;
        ArmorLeft-=Absorbed;
        Ledger[Round-1].ArmorAbsorbed+=Absorbed;
        return Incoming-Absorbed;
    }
    bool ActivateTerminal(double Now)
    {
        if(Phase!=ECrossPhase::Live || bTerminalActive || Left(Now)<=0.)return false;
        bTerminalActive=true; Deadline=Now+18.; return true;
    }
    // Use the explicit token for delayed work; the normal game end event is synchronous.
    bool ResolveFor(int ExpectedRound, ECrossReason In, double Now, bool bPlayerAlive)
    {
        if(Phase!=ECrossPhase::Live || In==ECrossReason::None || Round!=ExpectedRound ||
           Round<1 || Round>MaxRounds || History[Round-1]!=ECrossReason::None) return false;
        FCrossEconomyReceipt& Entry=Ledger[Round-1];
        Entry.Spent=Entry.Opening-Credits;
        Entry.TierBefore=LossTier;
        const bool Won=IsWin(In);
        Entry.ScheduledAward=Won ? WinGrant : NextLossAward();
        const int Room=CreditCap-Credits;
        Entry.Award=Entry.ScheduledAward<Room ? Entry.ScheduledAward : Room;
        Credits+=Entry.Award; LastAward=Entry.Award; Entry.Closing=Credits;
        if(Won) {++Wins; if(LossTier>0)--LossTier;}
        else {++Losses; if(LossTier<MaxLossTier)++LossTier;}
        Entry.TierAfter=LossTier;
        // The player's life, not team outcome, determines carry. A terminal win after
        // death grants the win but not the gear. Round-local ammo/charges are reset.
        Entry.bSurvived=bPlayerAlive && In!=ECrossReason::KnockedOut;
        Entry.bHadRifle=bOwnsRifle;
        if(!Entry.bSurvived) {bOwnsRifle=false;bRifle=false;}
        Entry.bCarriesRifle=bOwnsRifle;
        Reason=In; History[Round-1]=In; Phase=ECrossPhase::Recap; Deadline=Now+RecapSeconds;
        return true;
    }
    bool Resolve(ECrossReason In,double Now,bool bPlayerAlive) {return ResolveFor(Round,In,Now,bPlayerAlive);}
};
