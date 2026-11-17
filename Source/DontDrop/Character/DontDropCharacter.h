// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"

#include "Character/PlayerDataRow.h"
#include "Character/PlayerMovementTuningRow.h"
#include "Character/CharacterAppearanceRow.h"

#include "Combat/ArmorComponent.h"
#include "Combat/CombatEquipmentInterface.h"

#include "DontDropCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
struct FInputActionInstance;
class UCombatComponent;
class UKnockbackComponent;
class APlayerState;
class UAnimSequence;
struct FDDAttackState;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
USTRUCT()
struct FCharacterAppearanceComponents
{
    GENERATED_BODY()
    UPROPERTY(Transient)
    TArray<TObjectPtr<USkeletalMeshComponent>> Meshes;
};

UCLASS(abstract)
class ADontDropCharacter : public ACharacter, public ICombatEquipmentInterface
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;


	// 플레이어 스탯용 데이터 테이블
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	FDataTableRowHandle PlayerData;

	// 플레이어 변경 스탯용 데이터 테이블
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	FDataTableRowHandle PlayerMovementTuning;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Data")
    FDataTableRowHandle DefaultAppearanceRow;

    UPROPERTY(Transient)
    TMap<FName, FCharacterAppearanceComponents> AppearancePartComponents;

	// 전투 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cobat")
	UCombatComponent* CombatComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cobat")
	UArmorComponent* ArmorComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cobat")
	UKnockbackComponent* KnockbackComponent = nullptr;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* AttackAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* BlockAction;
protected:
    UPROPERTY(EditDefaultsOnly, Category="Combat|Animation")
    TObjectPtr<UAnimSequence> CombatAttackAnimation;
    UPROPERTY(EditDefaultsOnly, Category="Combat|Animation")
    TObjectPtr<UAnimSequence> CombatGuardEnterAnimation;
    UPROPERTY(EditDefaultsOnly, Category="Combat|Animation")
    TObjectPtr<UAnimSequence> CombatGuardLoopAnimation;
    UPROPERTY(EditDefaultsOnly, Category="Combat|Animation")
    TObjectPtr<UAnimSequence> CombatGuardExitAnimation;
private:
    friend struct FDDCharacterAnimationTestAccess;
    void UpdateCombatAnimation(const FDDAttackState& State, bool bBlocking, float DeltaSeconds, double ServerTime);
    void ShowCombatAnimation(UAnimSequence* Animation, float Position, bool bLoop);
    void RestoreLocomotionAnimation();
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> CurrentCombatAnimation;
    bool bAnimationWasBlocking = false;
    float GuardAnimationTime = 0.f;
    bool bGuardExiting = false;
    // Pawn-owned appearance; no dependency on the removed character PlayerState.
    UPROPERTY(ReplicatedUsing=OnRep_AppearanceSelections)
    TArray<FCharacterAppearanceSelection> AppearanceSelections;
    UFUNCTION()
    void OnRep_AppearanceSelections();
    void RefreshAppearance();
    bool UpdateAppearanceMeshes(const TArray<FCharacterAppearanceSelection>& Selections,
        bool bValidateRequestedSelections, TArray<FCharacterAppearanceSelection>& AppliedSelections);
    UFUNCTION(Server, Reliable)
    void ServerApplyAppearanceSelections(const TArray<FCharacterAppearanceSelection>& Selections);
    UFUNCTION()
    void HandleBlockMovementChanged(bool bBlocking);
    float BlockMoveSpeedMultiplier = 0.1f;
    float BlockAccelerationMultiplier = 0.1f;

	// ApplyCharacterData에서 테이블 값 또는 구조체 기본값을 저장합니다.
	float BaseMaxWalkSpeed {};
	float BaseMaxAcceleration {};
	float BaseBrakingDecelerationWalking {};
	float BaseGroundFriction {};
	float BaseGravityScale {};
	float BaseJumpZVelocity {};
	float BaseAirControl {};
	float BaseBrakingDecelerationFalling {};
	float BaseFallingLateralFriction {};
	float BaseRotationRateYaw {};

	float WeightSpeedReductionFactor {};
	float WeightGroundBrakingReductionFactor {};
	float WeightFallingBrakingReductionFactor {};
	float WeightGroundFrictionReductionFactor {};
	float WeightFallingFrictionReductionFactor {};
	float WeightGravityIncreaseFactor {};
	float MinSpeed {};
	float StartMoveSpeed {};
	float AccelerationTime {};
	float MinAccelerationAlpha {};

	/*
	bool bBaseUseSeparateBrakingFriction = false;
	float BaseBrakingFriction = 0.f;
	float BaseBrakingFrictionFactor = 2.f;
	float MaxArmorWeight = 100.f;
	float LookSensitivity = 1.f;
	*/

public:

	/** Constructor */
	ADontDropCharacter();
    // Server getter only; the CombatComponent owns all hit-history data.
    UFUNCTION(BlueprintPure, Category="Combat|Hit")
    bool GetLastHitInfo(APlayerState*& OutAttacker, double& OutServerHitTime) const;
    virtual bool InitializeCombatEquipment_Implementation(FName WeaponID, FName ArmorID) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UFUNCTION(BlueprintCallable, Category="Appearance")
    void ApplyAppearanceSelections(const TArray<FCharacterAppearanceSelection>& Selections);	

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

protected:
	// 방어구 상태가 변경되면 이동 속도를 갱신합니다.
	UFUNCTION()
	void HandleArmorStateChanged(const FArmorSnapshot& State);

protected:

	// 방어구 무게로 속도, 공중 감속도, 마찰력, 중력을 갱신합니다.
	void ApplyArmorWeightToMovement(float ArmorWeight);

	//플레이어 데이터 적용
	void ApplyCharacterData();

	/** Called for movement input */
	void Move(const FInputActionInstance& Instance);

	// 지상에서 정지 상태로 입력을 시작하면 출발 속도를 적용합니다.
	void StartMoving(const FInputActionInstance& Instance);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

	void Attack();
    void StopAttack();

	void StartBlock();

	void StopBlock();

	//캐릭터 BP -> ABP 순서로 에니메이션을 실행
	UFUNCTION(BlueprintImplementableEvent, Category = "Input")
	void BPAttack();
public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);


	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

