#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArmorComponent.h"
#include "DDCombatTypes.h"
#include "Engine/HitResult.h"
#include "MeshSwingTrail.h"
#include "DDChargeTrail.h"
#include "CombatComponent.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimMontage;
class UWeaponHitDetectionComponent;
class ADDArenaZone;
class APlayerState;
class UNiagaraSystem;
class USoundBase;
class USoundAttenuation;
class USoundConcurrency;
class UStaticMesh;
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCombatBlockStateChanged, bool, bIsBlocking);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCombatAttackStateChanged, const FDDAttackState&, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FCombatHitConfirmed, int32, AttackID, ACharacter*, Target, const FHitResult&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FCombatHitWithArmorSnapshot, int32, AttackID, ACharacter*, Target, const FHitResult&, Hit, const FArmorSnapshot&, PreHitArmor);

/** Weapon lookup, attack phases and server hit detection. */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class DONTDROP_API UCombatComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCombatComponent();
    // Server-only victim-owned history. Not replicated and independent of equipped items.
    void RecordLastHit(APlayerState* Attacker);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat|Hit")
    void ClearLastHitInfo();
    bool GetLastHitInfo(APlayerState*& OutAttacker, double& OutServerHitTime) const;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Data") TObjectPtr<UDataTable> WeaponTable;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Data", meta=(RequiredAssetDataTags="RowStructure=/Script/DontDrop.DDWeaponCooldownRow"))
    TObjectPtr<UDataTable> WeaponCooldownTable;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Data") FName DefaultWeaponID = TEXT("Bat");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual") TMap<FName, TObjectPtr<UStaticMesh>> WeaponMeshes;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual") FName WeaponSocket = TEXT("HandGrip_R");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual") FName ChargeShieldSocket = TEXT("lowerarm_l");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual") FName TerrainHammerSocket = TEXT("lowerarm_r");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual") TMap<FName, FTransform> WeaponGripOffsets;
    // Re-bake Light and Heavy with author_legacy_arc_attacks.py when changing this angle.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual", meta=(Units="deg"))
    float HammerGripTwistDegrees = -45.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual") TObjectPtr<UMaterialInterface> TerrainHammerMaterial;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat|Weapon Visual") TObjectPtr<UStaticMeshComponent> EquippedWeaponMesh;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat|Weapon Visual") TObjectPtr<UStaticMeshComponent> OffhandWeaponMesh;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Hit", meta=(ClampMin="0", Units="cm")) float MeshHitPadding = 2.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Hit", meta=(ClampMin="1", Units="cm")) float UnarmedHitRadius = 62.f; // 12 cm glove plus 50 cm of extra reach.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Hit") TArray<FName> UnarmedHitBones = {TEXT("hand_r"), TEXT("hand_l")};
    // SK_DD_Body gloves are weighted to lowerarm_r/l, about 40 cm off the mannequin hand.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Hit") FVector RightGloveCenter = FVector(-37.f, 26.f, -28.f);
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Weapon Visual") TObjectPtr<UMaterialInterface> SwingTrailMaterial;
    UPROPERTY(BlueprintAssignable, Category="Combat") FCombatAttackStateChanged OnAttackStateChanged;

    // Broadcast on the server once per target per attack. This delegate is not replicated.
    UPROPERTY(BlueprintAssignable, Category="Combat|Hit") FCombatHitConfirmed OnServerHitConfirmed;

    // Server-only confirmed hit with armor copied before effects. ArmorID is None when unavailable.
    UPROPERTY(BlueprintAssignable, Category="Combat|Hit") FCombatHitWithArmorSnapshot OnServerHitWithArmorSnapshot;

    // Cosmetic assets. Damage and guard decisions remain server-authoritative.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX") TObjectPtr<UNiagaraSystem> HitEffect;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(ClampMin="0", Units="cm")) float HitEffectCameraOffset = 60.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(Units="cm")) float HitEffectHeightOffset = 25.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX") TObjectPtr<UNiagaraSystem> GuardHitEffect;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(ClampMin="0.01")) float GuardStartEffectScale = 2.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(ClampMin="0.01", Units="s")) float GuardStartEffectDuration = 0.25f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(Units="cm")) float GuardStartEffectForwardOffset = 65.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX") TObjectPtr<UNiagaraSystem> ParryEffect;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(ClampMin="0", Units="cm")) float ParryEffectCameraOffset = 60.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(Units="cm")) float ParryEffectHeightOffset = 25.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX") TObjectPtr<UNiagaraSystem> AttackEffect;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX", meta=(ClampMin="0.01")) float CombatEffectScale = 1.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|VFX") FDDHitEffectScaleSettings HitEffectScaling;

    // Non-shield parries store a bonus; ChargeShield instead reflects incoming damage/knockback.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="1")) float CounterDamageMultiplier = 2.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="1")) float ParryDamageMultiplier = 2.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="1")) float CounterKnockbackMultiplier = 1.5f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="1")) float ParryKnockbackMultiplier = 1.5f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="0")) float ParryWindow = 0.2f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="0")) float ParryCooldown = 0.6f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="0")) float ParryAttackLockDuration = 0.6f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="1")) float BodyDurabilityLimit = 100.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Special", meta=(ClampMin="1")) float FinisherKnockbackMultiplier = 3.f;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Combat|Special") bool bHasStoredParryBuff = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Audio") TObjectPtr<USoundBase> GuardSound;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Audio") TObjectPtr<USoundAttenuation> HitSoundAttenuation;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Audio") TObjectPtr<USoundConcurrency> HitSoundConcurrency;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Audio", meta=(ClampMin="1")) float HitSoundReferenceDamage = 100.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Audio", meta=(ClampMin="0", ClampMax="2")) float GuardSoundVolume = 0.7f;

    UFUNCTION(BlueprintCallable, Category="Combat") void RequestAttack();
    UFUNCTION(BlueprintCallable, Category="Combat") void RequestStopAttack();
    UFUNCTION(BlueprintCallable, Category="Combat|Defense") void RequestCombatBlock(bool bPressed);
    UFUNCTION(BlueprintPure, Category="Combat|Defense") bool IsBlocking() const { return bIsBlocking; }
    UPROPERTY(BlueprintAssignable, Category="Combat|Defense") FCombatBlockStateChanged OnBlockStateChanged;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") bool InitializeWeapon(FName NewWeaponID);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool CanInitializeWeapon(FName NewWeaponID) const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool CanAttack() const;
    UFUNCTION(BlueprintPure, Category="Combat") bool IsShieldCharging() const;
    UFUNCTION(BlueprintPure, Category="Combat") bool IsTerrainCharging() const;
    UFUNCTION(BlueprintPure, Category="Combat") float GetTerrainChargeProgress() const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool IsInCounterWindow() const;
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void EndAttack();
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void CancelAttack();
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void SetCombatEnabled(bool bEnabled);
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") void SetEliminated(bool bNewEliminated);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") FDDAttackState GetAttackState() const { return AttackData; }
    // Connected to the dynamic montage in ABP_Unarmed. Late replicas enter the same swing.
    UFUNCTION(BlueprintPure, Category="Combat|Animation")
    void GetAttackPlayback(FName& Slot, float& BlendIn, float& BlendOut, float& StartPosition, bool& bLoop) const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool IsEquipmentReady() const { return bEquipmentReady; }
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") bool CanReceiveKnockback() const { return CanMaintainAttack(); }
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") FDDWeaponRow GetWeaponData() const { return EquippedWeapon; }

    // Actual server equipment initialization; validates both slots before applying either.
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") bool InitializeEquipment(FName WeaponID, FName ArmorID);
    // Kept for existing Blueprint nodes; new character interface calls InitializeEquipment.
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Combat") bool InitializeCombatEquipment(FName NewWeaponID, FName ArmorID);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") FDDArmorRow GetEquippedArmor() const;
    UFUNCTION(BlueprintCallable, BlueprintPure, Category="Combat") float GetInitialArmorWeight() const;

    UPROPERTY(ReplicatedUsing=OnRep_WeaponID, BlueprintReadOnly, Category="Combat") FName WeaponID;
    // Read-only mirrors of the atomic replicated packet; refreshed by NotifyAttackStateChanged.
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat") int32 AttackID = 0;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat") EAttackState AttackState = EAttackState::Idle;
    UPROPERTY(Transient, BlueprintReadOnly, Category="Combat") double AttackStartTime = 0;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    UFUNCTION() void OnRep_WeaponID();
    UFUNCTION(Server, Reliable) void ServerRequestAttack(float ViewYaw);
    UFUNCTION(Server, Reliable) void ServerStopAttack();
    UFUNCTION() void OnRep_AttackState();
    UFUNCTION(NetMulticast, Unreliable) void MulticastHitEffect(FVector_NetQuantize Location, bool bGuarded, float DamageScale, bool bParried);
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastHitSound(USoundBase* Sound, FVector_NetQuantize Location, float Volume, float Pitch);
    UFUNCTION(NetMulticast, Unreliable) void MulticastGuardStartEffect();
    UFUNCTION(Server, Reliable) void ServerRequestBlock(bool bPressed);
    UFUNCTION() void OnRep_BlockState();
private:
    friend struct FDDSpinTestAccess;
    friend struct FDDMeshHitTestAccess;
    friend class UWeaponHitDetectionComponent;
    UPROPERTY(Transient) TObjectPtr<UWeaponHitDetectionComponent> WeaponHitDetection;
    void InitializeMeshHitDetection();
    UPROPERTY(Transient) TWeakObjectPtr<APlayerState> LastHitAttacker;
    double LastHitServerTime = 0.0;
    bool bHasLastHitInfo = false;
    UPROPERTY(Replicated) bool bEquipmentReady = false;
    UPROPERTY(Replicated) bool bCombatEnabled = true;
    UPROPERTY(Replicated) bool bEliminated = false;
    UPROPERTY(ReplicatedUsing=OnRep_AttackState) FDDAttackState AttackData;
    UPROPERTY(ReplicatedUsing=OnRep_BlockState) bool bIsBlocking = false;
    void SetBlocking(bool bNewBlocking);
#if !UE_BUILD_SHIPPING
    bool bDebugGuardLocked = false;
    bool bDebugForceCounter = false;
    bool bDebugForceParry = false;
    bool bDebugForceFinish = false;
    static void ExecuteSpecialDebugCommand(const FString& Command, const TArray<FString>& Args, UWorld* World);
#endif
    FDDWeaponRow EquippedWeapon;
    FDDWeaponRow ActiveWeapon;
    bool bPlayedSwingSound = false;
    double NextSwingSoundTime = 0.0;
    int32 LastSwingBeat = INDEX_NONE;
    void UpdateSwingSound(double Elapsed);
    double NextAllowedAttackTime = 0;
    UPROPERTY(Replicated) double NextTerrainAttackTime = 0.0;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TerrainCooldownMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TerrainPreviewMaterial;
    float LastCooldownAlpha = -1.f;
    float TerrainCooldownSeconds() const;
    void UpdateTerrainFeedback();
    void ClearTerrainPreview();
    TSet<TWeakObjectPtr<ADDArenaZone>> PreviewTerrainZones;
    double NextTerrainPreviewUpdate = 0.0;
    double ParryWindowEnd = -1.0;
    double NextParryTime = 0.0;
    UPROPERTY(Replicated) double ParryAttackLockedUntil = 0.0;
    void ResetSpecialCombatState();
    void ReflectParriedAttack(UCombatComponent* IncomingCombat, const FDDWeaponRow& IncomingWeapon,
        float ArmorDamage, float KnockbackMultiplier);
    TSet<TWeakObjectPtr<AActor>> HitActors;
    bool bHeldAttack = false; // Held spin, unarmed punches or shield rush.
    bool bTerrainHeld = false;
    bool bTerrainStruck = false;
    UAnimMontage* FindAttackMontage(UAnimInstance*& OutAnim) const;
    void UpdateHeldMontage(float DeltaTime);
    void UpdateTerrainMontage(float DeltaTime);
    void DestroyForwardTerrain();
    TSet<ADDArenaZone*> FindForwardTerrainZones() const;
    void UpdateTerrainWarnings();
    void ClearTerrainWarnings();
    TSet<TWeakObjectPtr<ADDArenaZone>> WarnedTerrainZones;
    TSet<TWeakObjectPtr<ADDArenaZone>> PendingTerrainZones;
    double NextTerrainWarningUpdate = 0.0;
    TMap<TWeakObjectPtr<AActor>, double> NextSpinHitTimes;
    FDDMeshSwingTrail MeshTrail;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> SwingTrail;
    FDDMeshSwingTrail OffhandTrail;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> OffhandSwingTrail;
    void ResetSwingTrails();
    FDDChargeTrail ChargeTrail;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> ChargeTrailMesh;
    UProceduralMeshComponent* CreateTrailMesh(FName Name);
    void ResetChargeTrail();
    void UpdateSwingTrail();

    void CreateDefaultTablesIfMissing();
    double ServerTime() const;
    void StartAttack(float ViewYaw);
    bool CanMaintainAttack() const;
    bool IsBlockingAttackFrom(const AActor* Attacker) const;
    void UpdateAttackPhase();
    void PerformHitCheck();
    double GetNextRepeatHitTime() const;
    float GetChargePower() const;
    float GetBaseArmorDamage() const;
    void PlayConfirmedHitSound(const FVector& Location, float AppliedDamage, bool bGuarded);
    void NotifyAttackStateChanged();
    void UpdateAttackEffect();
    void PlayAttackEffect(int32 ExpectedAttackID);
    FTimerHandle AttackEffectTimer;
    int32 LastVisualAttackID = INDEX_NONE;
public:
    // Shared by lobby validation and actual server equipment initialization.
    static bool ValidateWeapon(const FDDWeaponRow& Row);
};
