#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DDCombatTypes.h"
#include "CombatComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCombatAttackStateChanged, const FDDAttackState&, State);

/** D-01: weapon lookup and attack. Hit detection, defense and buffs remain deferred. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class DONTDROP_API UCombatComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCombatComponent();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Data") TObjectPtr<UDataTable> WeaponTable;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Data") FName DefaultWeaponID = TEXT("Bat");
    UPROPERTY(BlueprintAssignable, Category="Combat") FCombatAttackStateChanged OnAttackStateChanged;

    UFUNCTION(BlueprintCallable, Category="Combat") void RequestAttack();
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") bool InitializeWeapon(FName NewWeaponID);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool CanInitializeWeapon(FName NewWeaponID) const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool CanAttack() const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool IsInCounterWindow() const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void EndAttack();
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void CancelAttack();
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void SetCombatEnabled(bool bEnabled);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void SetEliminated(bool bNewEliminated);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") FDDAttackState GetAttackState() const { return AttackData; }
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool IsEquipmentReady() const { return bEquipmentReady; }
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool CanReceiveKnockback() const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") FDDWeaponRow GetWeaponData() const { return EquippedWeapon; }

    // Legacy entry points delegate to their new owning components.
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") bool InitializeCombatEquipment(FName NewWeaponID, FName ArmorID);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") bool ApplyBasicKnockback(FVector Direction, float HorizontalSpeed, float VerticalSpeed);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") FDDArmorRow GetEquippedArmor() const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") float GetInitialArmorWeight() const;

    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat") FName WeaponID;
    // Read-only mirrors of the atomic replicated packet; refreshed by NotifyAttackStateChanged.
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat") int32 AttackID = 0;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat") EAttackState AttackState = EAttackState::Idle;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat") double AttackStartTime = 0;

protected:
    virtual void BeginPlay() override;
    UFUNCTION(Server, Reliable) void ServerRequestAttack();
    UFUNCTION() void OnRep_AttackState();
private:
    UPROPERTY(Replicated) bool bEquipmentReady = false;
    UPROPERTY(Replicated) bool bCombatEnabled = true;
    UPROPERTY(Replicated) bool bEliminated = false;
    UPROPERTY(ReplicatedUsing=OnRep_AttackState) FDDAttackState AttackData;
    FDDWeaponRow EquippedWeapon;
    FDDWeaponRow ActiveWeapon;
    double NextAllowedAttackTime = 0;

    void CreateDefaultTablesIfMissing();
    double ServerTime() const;
    void StartAttack();
    void UpdateAttackPhase();
    void NotifyAttackStateChanged();
    static bool ValidateWeapon(const FDDWeaponRow& Row);
};
