#include "ShooterCharacter.h"
#include "CrosslineGadget.h"
#include "Engine/World.h"

namespace
{
    int32 CrossUtilityIndex(ECrossUtilityKind Kind)
    {
        switch(Kind)
        {
        case ECrossUtilityKind::Flash:return 0;
        case ECrossUtilityKind::Pulse:return 1;
        case ECrossUtilityKind::Fire:return 2;
        case ECrossUtilityKind::Mist:return 3;
        default:return INDEX_NONE;
        }
    }
}

void AShooterCharacter::CrossInitializeUtilities()
{
    CrossUtilityNoticeUntil=-1.;
    SelectedUtility=ECrossUtilityKind::Flash;
    for(auto& Charge:UtilityStock)Charge=1;
}

int32 AShooterCharacter::CrossUtilityCharges(ECrossUtilityKind Kind)const
{
    const int32 I=CrossUtilityIndex(Kind);
    return I==INDEX_NONE?0:UtilityStock[I];
}

int32 AShooterCharacter::CrossSelectedUtilityCharges()const {return CrossUtilityCharges(SelectedUtility);}

FText AShooterCharacter::CrossUtilitySelectionNotice() const
{
    if(CrossUtilityNoticeUntil<0. || !GetWorld() ||
        GetWorld()->GetTimeSeconds()>=CrossUtilityNoticeUntil || !CrossAllowed())return FText::GetEmpty();
    if(bCrossUtilityUseBlocked)
        return NSLOCTEXT("CrosslineHUD","UtilityUseBlocked","\u524d\u65b9\u7a7a\u95f4\u4e0d\u8db3");
    return FText::Format(NSLOCTEXT("CrosslineHUD","UtilitySelectionEmpty","{0}\u5df2\u7528\u5b8c"),
        ACrosslineGadget::DisplayName(CrossDeniedUtility));
}

void AShooterCharacter::CrossSelectUtility(ECrossUtilityKind Kind)
{
    if(!CrossAllowed() || CrossUtilityIndex(Kind)==INDEX_NONE)return;
    if(CrossUtilityCharges(Kind)<=0)
    {
        bCrossUtilityUseBlocked=false;
        CrossDeniedUtility=Kind;
        CrossUtilityNoticeUntil=GetWorld()->GetTimeSeconds()+1.40;
        return;
    }
    CrossUtilityNoticeUntil=-1.;
    const bool bChange=Kind!=SelectedUtility;
    SelectedUtility=Kind;
    if(CrossSlot==4)
    {
        if(bChange)EquipAt=GetWorld()->GetTimeSeconds()+.21;
        return;
    }
    CrossSelect(4);
}

void AShooterCharacter::CrossConsumeSelectedUtility()
{
    const int32 I=CrossUtilityIndex(SelectedUtility);
    if(I!=INDEX_NONE && UtilityStock[I]>0)--UtilityStock[I];
}
