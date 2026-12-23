#pragma once

#include "Engine/DataTable.h"
#include "Engine/DeveloperSettings.h"
#include "CrosslineEconomy.h"
#include "CrosslineSupplySettings.generated.h"

USTRUCT(BlueprintType)
struct FCrosslineArmorRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Armor", meta=(ClampMin="1", ClampMax="4000"))
    int32 Price = 300;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Armor", meta=(ClampMin="1", ClampMax="999"))
    int32 Capacity = 50;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Armor", meta=(ClampMin="1", ClampMax="100"))
    int32 AbsorptionPercent = 50;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Crossline Supply"))
class TP_FIRSTPERSON_API UCrosslineSupplySettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    UPROPERTY(Config, EditAnywhere, Category="Round equipment")
    FCrosslineArmorRow Armor;

    FCrossArmorOffer GetOffer() const
    {
        return {FMath::Clamp(Armor.Price,1,FCrossRound::CreditCap),
            FMath::Clamp(Armor.Capacity,1,999),FMath::Clamp(Armor.AbsorptionPercent,1,100)};
    }
};
