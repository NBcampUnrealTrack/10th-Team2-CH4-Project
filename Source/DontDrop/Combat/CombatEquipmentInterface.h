#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CombatEquipmentInterface.generated.h"

UINTERFACE(BlueprintType)
class DONTDROP_API UCombatEquipmentInterface : public UInterface
{
    GENERATED_BODY()
};

class DONTDROP_API ICombatEquipmentInterface
{
    GENERATED_BODY()
public:
    // Server-side character entry point; actual equipment logic belongs to CombatComponent.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, BlueprintAuthorityOnly, Category="Combat|Equipment")
    bool InitializeCombatEquipment(FName WeaponID, FName ArmorID);
};
