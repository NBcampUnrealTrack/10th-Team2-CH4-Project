// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"

#include "Character/PlayerDataRow.h"
#include "Character/PlayerMovementTuningRow.h"

#include "Combat/ArmorComponent.h"

#include "DontDropCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
struct FInputActionInstance;
class UCombatComponent;
class UKnockbackComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class ADontDropCharacter : public ACharacter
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

private:
	// 이동 기본값: 테이블에서 읽어 보관한 뒤 이동 컴포넌트에 적용합니다.
	float BaseMaxWalkSpeed = 500.f;
	float BaseMaxAcceleration = 2048.f;
	float BaseBrakingDecelerationWalking = 2000.f;
	float BaseGroundFriction = 8.f;
	float BaseJumpZVelocity = 500.f;
	float BaseAirControl = 0.35f;
	float BaseBrakingDecelerationFalling = 1500.f;
	float BaseFallingLateralFriction = 0.f;
	float BaseRotationRateYaw = 500.f;
	bool bBaseUseSeparateBrakingFriction = false;
	float BaseBrakingFriction = 0.f;
	float BaseBrakingFrictionFactor = 2.f;

	// 계산 설정: 테이블에서 읽어 무게와 이동 입력 계산에 사용합니다.
	float WeightSpeedReductionFactor = 1.f;
	float MinSpeed = 150.f;
	float StartMoveSpeed = 150.f;
	float AccelerationTime = 2.f;
	float MinAccelerationAlpha = 0.3f;

	// 미사용 기본값: 해당 기능을 연결할 때 선언과 대입 코드를 함께 활성화합니다.
	/*
	float MaxWeightGravityScale = 2.f;
	float MaxArmorWeight = 100.f;
	float LookSensitivity = 1.f;
	float BaseGravityScale = 1.f;
	*/

public:

	/** Constructor */
	ADontDropCharacter();	

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual void BeginPlay() override;

protected:
	// 방어구 상태가 변경되면 이동 속도를 갱신합니다.
	UFUNCTION()
	void HandleArmorStateChanged(const FArmorSnapshot& State);

protected:

	// 방어구 무게를 받아 속도를 갱신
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

