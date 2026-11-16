#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DDCombatTypes.h"
#include "ArmorComponent.generated.h"

USTRUCT(BlueprintType)
struct DONTDROP_API FArmorSnapshot
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Armor") FName ArmorID;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float CurrentDurability = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float CurrentWeight = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") TArray<EDDArmorPart> RemainingParts;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float BodyAccumulatedDamage = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FArmorStateChanged, const FArmorSnapshot&, State);

USTRUCT()
struct FArmorReplicatedState
{
    GENERATED_BODY()
    UPROPERTY() FArmorSnapshot State;
    UPROPERTY() FDDArmorRow Data;
};

/** D-07 armor initialization, durability, part breaks and replicated weight. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class DONTDROP_API UArmorComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UArmorComponent();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor") TObjectPtr<UDataTable> ArmorTable;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor") FName DefaultArmorID = TEXT("Medium");
    // Fires on weight changes from part loss or a debug unarmored weight override.
    UPROPERTY(BlueprintAssignable, Category="Armor") FArmorStateChanged OnArmorStateChanged;

    UPROPERTY(BlueprintReadOnly, Category="Armor") FName ArmorID;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float MaxDurability = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float CurrentDurability = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float HelmetBreakThreshold = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float LegArmorBreakThreshold = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float ChestArmorBreakThreshold = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") TArray<EDDArmorPart> RemainingParts;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float CurrentWeight = 0;
    UPROPERTY(BlueprintReadOnly, Category="Armor") float BodyAccumulatedDamage = 0;

    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Armor") bool InitializeArmor(FName NewArmorID);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Armor") void ApplyDurabilityDamage(float Damage);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Armor") bool CanInitializeArmor(FName NewArmorID) const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Armor") FArmorSnapshot GetPreHitSnapshot() const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Armor") FDDArmorRow GetArmorData() const { return EquippedArmor; }
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Armor") void RecalculateWeight();
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Armor") void ResetForRound();
#if !UE_BUILD_SHIPPING
    bool SetDebugUnarmoredWeight(float Weight);
#endif
protected:
    virtual void BeginPlay() override;
    UFUNCTION() void OnRep_ArmorState();
private:
    // One atomic property carries related data together; public fields are read-only mirrors.
    UPROPERTY(ReplicatedUsing=OnRep_ArmorState) FArmorReplicatedState ReplicatedArmorState;
    FDDArmorRow EquippedArmor;
    void PublishArmorState();
    const FDDArmorRow* FindArmorRow(FName RowID) const;
public:
    static bool ValidateArmor(const FDDArmorRow& Row);
};
