// Copyright Epic Games, Inc. All Rights Reserved.

#include "DontDropCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "DontDrop.h"
#include "InputAction.h"
#include "Combat/CombatComponent.h"
#include "Combat/KnockbackComponent.h"
//#include "Combat/ArmorComponent.h"


ADontDropCharacter::ADontDropCharacter()
{
	bReplicates = true;

	// 캡슐 크기
	//GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// 캐릭터의 이동과 화면의 회전을 분리
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	// 캐릭터가 이동하는 방향으로 회전
	GetCharacterMovement()->bOrientRotationToMovement = true;
	// 캐릭터의 회전 속도
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	
	/*
	// 점프 속도
	GetCharacterMovement()->JumpZVelocity = 500.f;
	// 공중에서의 속도
	GetCharacterMovement()->AirControl = 0.35f;
	// 지면에서의 속도
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	// 지면 감속도
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	// 공중 감속도
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	*/

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("CombatComponent"));
	KnockbackComponent = CreateDefaultSubobject<UKnockbackComponent>(TEXT("KnockbackComponent"));

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void ADontDropCharacter::BeginPlay()
{
	Super::BeginPlay();

	ApplyCharacterData();
}

void ADontDropCharacter::ApplyArmorWeightToMovement(float ArmorWeight)
{
	// 음수 체크
	if (ArmorWeight < 0.0f)
	{
		return;
	}

	float NewMaxWalkSpeed = BaseMaxWalkSpeed - (ArmorWeight * BaseWeightSpeedReductionFactor);

	NewMaxWalkSpeed = FMath::Max(NewMaxWalkSpeed, BaseMinMoveSpeed);

	// 속도변경
	GetCharacterMovement()->MaxWalkSpeed = NewMaxWalkSpeed;

	// 전달받은 무게와 적용된 속도 출력
	UE_LOG(LogDontDrop, Log, TEXT("Applied armor weight: %f. New MaxWalkSpeed: %f"), ArmorWeight, NewMaxWalkSpeed);
}

// 두 데이터 테이블에서 수치를 읽어 캐릭터의 기본 이동 설정을 적용합니다.
void ADontDropCharacter::ApplyCharacterData()
{
	// 계산용 구조체를 기본값으로 생성합니다.
	// 테이블이나 행을 읽지 못하면 이 기본값을 사용합니다.
	FPlayerMovementTuningRow MovementTuning;

	// 계산용 테이블과 행 이름이 모두 지정됐는지 확인합니다.
	if (PlayerMovementTuning.DataTable && !PlayerMovementTuning.RowName.IsNone())
	{
		// 지정한 이름의 행을 FPlayerMovementTuningRow 형식으로 찾습니다.
		// "ApplyMovementTuning"은 행 이름이 아니라 오류 로그에 사용할 설명입니다.
		if (const FPlayerMovementTuningRow* Row =
			PlayerMovementTuning.DataTable->FindRow<FPlayerMovementTuningRow>(
				PlayerMovementTuning.RowName,
				TEXT("ApplyMovementTuning")))
		{
			// 찾은 행의 값을 복사합니다. 원본 데이터 테이블은 변경하지 않습니다.
			MovementTuning = *Row;
		}
	}

	// 계산용 테이블의 수치를 Base에 저장하고 각 처리 함수에서 사용합니다.
	BaseWeightSpeedReductionFactor = MovementTuning.WeightSpeedReductionFactor;
	BaseMinMoveSpeed = MovementTuning.MinSpeed;
	BaseLookSensitivity = MovementTuning.LookSensitivity;
	BaseAccelerationTime = MovementTuning.AccelerationTime;
	BaseMinAccelerationAlpha = FMath::Clamp(MovementTuning.MinAccelerationAlpha, 0.f, 1.f);

	// 미사용 기본값: 기능 연결 전까지 대입하지 않습니다.
	/*
	BaseMaxWeightGravityScale = MovementTuning.MaxWeightGravityScale;
	BaseMaxArmorWeight = MovementTuning.MaxArmorWeight;
	BaseGravityScale = MovementTuning.BaseGravityScale;
	BaseStartMoveSpeed = MovementTuning.StartMoveSpeed;
	*/

	// 기본 이동 수치가 들어 있는 테이블이 지정됐는지 확인합니다.
	if (PlayerData.DataTable)
	{
		// 지정한 이름의 행을 FPlayerDataRow 형식으로 찾습니다.
		FPlayerDataRow* PlayerDataRow =
			PlayerData.DataTable->FindRow<FPlayerDataRow>(
				PlayerData.RowName,
				TEXT("ApplyCharacterData"));

		if (PlayerDataRow)
		{
			// 테이블의 기본 수치를 멤버 변수에 보관합니다.
			// 특히 BaseMaxWalkSpeed는 무게 적용 전 기준 속도로 유지합니다.
			// 현재 속도를 기준으로 계속 빼면 무게를 적용할 때마다 중복 감소할 수 있습니다.
			BaseMaxWalkSpeed = PlayerDataRow->MaxSpeed;
			BaseMaxAcceleration = PlayerDataRow->MaxAcceleration;
			BaseBrakingDecelerationWalking = PlayerDataRow->BrakingDeceleration;
			BaseGroundFriction = PlayerDataRow->GroundFriction;
			BaseJumpZVelocity = PlayerDataRow->JumpZVelocity;
			BaseAirControl = PlayerDataRow->AirControl;
			BaseBrakingDecelerationFalling = PlayerDataRow->BrakingDecelerationFalling;
			BaseFallingLateralFriction = PlayerDataRow->FallingLateralFriction;
			BaseRotationRateYaw = PlayerDataRow->RotationRateYaw;
			bBaseUseSeparateBrakingFriction = PlayerDataRow->bUseSeparateBrakingFriction;
			BaseBrakingFriction = PlayerDataRow->BrakingFriction;
			BaseBrakingFrictionFactor = PlayerDataRow->BrakingFrictionFactor;

			// 보관한 기본 수치를 이동 컴포넌트에 적용합니다.
			// 이 단계에서는 방어구 무게에 따른 속도 감소를 적용하지 않습니다.
			GetCharacterMovement()->MaxWalkSpeed = BaseMaxWalkSpeed;
			GetCharacterMovement()->MaxAcceleration = BaseMaxAcceleration;
			GetCharacterMovement()->BrakingDecelerationWalking = BaseBrakingDecelerationWalking;
			GetCharacterMovement()->GroundFriction = BaseGroundFriction;
			GetCharacterMovement()->JumpZVelocity = BaseJumpZVelocity;
			GetCharacterMovement()->AirControl = BaseAirControl;
			GetCharacterMovement()->BrakingDecelerationFalling = BaseBrakingDecelerationFalling;
			GetCharacterMovement()->FallingLateralFriction = BaseFallingLateralFriction;
			GetCharacterMovement()->RotationRate = FRotator(0.f, BaseRotationRateYaw, 0.f);
			GetCharacterMovement()->bUseSeparateBrakingFriction = bBaseUseSeparateBrakingFriction;
			GetCharacterMovement()->BrakingFriction = BaseBrakingFriction;
			GetCharacterMovement()->BrakingFrictionFactor = BaseBrakingFrictionFactor;
		}
		else
		{
			// 테이블은 있지만 지정한 이름의 행을 찾지 못한 경우입니다.
			UE_LOG(LogDontDrop, Warning, TEXT("Failed to find player data row: %s"), *PlayerData.RowName.ToString());
		}
	}
	else
	{
		// 기본 이동 데이터 테이블이 지정되지 않은 경우입니다.
		UE_LOG(LogDontDrop, Warning, TEXT("Player data table is not set."));
	}
}


void ADontDropCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADontDropCharacter::Move);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADontDropCharacter::Look);

		EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Triggered, this, &ADontDropCharacter::Attack);

	}
	else
	{
		UE_LOG(LogDontDrop, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ADontDropCharacter::Move(const FInputActionInstance& Instance)
{
	// input is a Vector2D
	FVector2D MovementVector = Instance.GetValue().Get<FVector2D>();

	// 가속 시간이 0 이하이면 시간 보정 없이 원래 입력을 사용합니다.
	if (BaseAccelerationTime > 0.f)
	{
		const float Alpha = FMath::Clamp(
			Instance.GetElapsedTime() / BaseAccelerationTime,
			BaseMinAccelerationAlpha,
			1.f
		);

		// 시간이 지날수록 입력 강도가 빠르게 증가
		MovementVector *= Alpha * Alpha;
	}

	DoMove(MovementVector.X, MovementVector.Y);
}

void ADontDropCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	if (GetController() != nullptr)
	{
		// 카메라의 수평 및 수직 회전 처리
		AddControllerYawInput(LookAxisVector.X * BaseLookSensitivity);
		AddControllerPitchInput(LookAxisVector.Y * BaseLookSensitivity);
	}
}

void ADontDropCharacter::Attack()
{
	BPAttack();

	CombatComponent->RequestAttack();
}

void ADontDropCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ADontDropCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void ADontDropCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}
