#pragma once

#include "Engine/DataTable.h"
#include "CrosslineDefenderProfile.generated.h"

/** Extra time granted by the selected solo defender profile, in seconds. */
USTRUCT(BlueprintType)
struct TP_FIRSTPERSON_API FCrosslineDefenderProfile : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Defender", meta=(ClampMin="0.0", Units="s"))
    double FirstSightDelayBonus = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Defender", meta=(ClampMin="0.0", Units="s"))
    double BurstRestBonus = 0.0;
};
