#pragma once

#include "GameFramework/CheatManager.h"
#include "CrosslinePracticeCheats.generated.h"

/** Local commands installed and removed by the optional CrosslinePractice Game Feature. */
UCLASS()
class TP_FIRSTPERSON_API UCrosslinePracticeCheats : public UCheatManagerExtension
{
    GENERATED_BODY()
public:
    UFUNCTION(Exec)
    void CrossPracticeSite(FString Site);

    UFUNCTION(Exec)
    void CrossPracticeStatus();

private:
    void Report(const FString& Message) const;
};
