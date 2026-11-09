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
#include "System/DDMatchGameMode.h"
#include "Engine/World.h"

void ADontDropCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	// Kill Z may destroy the pawn before the next FallDetector timer fires.
	if (ADDMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ADDMatchGameMode>())
	{
		Mode->RequestElimination(GetPlayerState(), EEliminationReason::Fall, Mode->GetRoundId());
	}
	Super::FellOutOfWorld(DamageType);
}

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
	ArmorComponent = CreateDefaultSubobject<UArmorComponent>(TEXT("ArmorComponent"));

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void ADontDropCharacter::BeginPlay()
{
	Super::BeginPlay();

	ApplyCharacterData();

	// BP 또는 C++에서 붙여둔 방어구 컴포넌트를 찾습니다.
	if (UArmorComponent* Armor = FindComponentByClass<UArmorComponent>())
	{
		// 같은 함수가 중복으로 구독되지 않도록 연결합니다.
		Armor->OnArmorStateChanged.AddUniqueDynamic(
			this,
			&ADontDropCharacter::HandleArmorStateChanged
		);

		ApplyArmorWeightToMovement(Armor->CurrentWeight);
	}
}

void ADontDropCharacter::HandleArmorStateChanged(const FArmorSnapshot& State)
{
	ApplyArmorWeightToMovement(State.CurrentWeight);
}

void ADontDropCharacter::ApplyArmorWeightToMovement(float ArmorWeight)
{
	if (ArmorWeight < 0.0f)
	{
		UE_LOG(LogDontDrop, Warning, TEXT("Armor weight cannot be negative. Value: %f"), ArmorWeight);
		return;
	}
	float NewMaxWalkSpeed = BaseMaxWalkSpeed - (ArmorWeight * WeightSpeedReductionFactor);
	NewMaxWalkSpeed = FMath::Max(NewMaxWalkSpeed, MinSpeed);
	GetCharacterMovement()->MaxWalkSpeed = NewMaxWalkSpeed;
	UE_LOG(LogDontDrop, Log, TEXT("Applied armor weight: %f. New MaxWalkSpeed: %f"), ArmorWeight, NewMaxWalkSpeed);
}

void ADontDropCharacter::ApplyCharacterData()
{
	// 이동 튜닝 테이블이 미지정이면 구조체 기본값을 사용합니다.
	FPlayerMovementTuningRow MovementTuning;
	if (PlayerMovementTuning.DataTable && !PlayerMovementTuning.RowName.IsNone())
	{
		if (const FPlayerMovementTuningRow* Row =
			PlayerMovementTuning.DataTable->FindRow<FPlayerMovementTuningRow>(
				PlayerMovementTuning.RowName, TEXT("ApplyMovementTuning")))
		{
			MovementTuning = *Row;
		}
	}
	WeightSpeedReductionFactor = MovementTuning.WeightSpeedReductionFactor;
	MinSpeed = FMath::Max(MovementTuning.MinSpeed, 0.f);
	StartMoveSpeed = FMath::Max(MovementTuning.StartMoveSpeed, 0.f);
	AccelerationTime = FMath::Max(MovementTuning.AccelerationTime, 0.f);
	MinAccelerationAlpha = FMath::Clamp(MovementTuning.MinAccelerationAlpha, 0.f, 1.f);

	// 보류 중인 계산 설정은 기능을 연결할 때 활성화합니다.
	/*
	MaxWeightGravityScale = MovementTuning.MaxWeightGravityScale;
	MaxArmorWeight = MovementTuning.MaxArmorWeight;
	LookSensitivity = MovementTuning.LookSensitivity;
	BaseGravityScale = MovementTuning.BaseGravityScale;
	*/

	if (PlayerData.DataTable)
	{
		FPlayerDataRow* PlayerDataRow = PlayerData.DataTable->FindRow<FPlayerDataRow>(PlayerData.RowName, TEXT("ApplyCharacterData"));
		if (PlayerDataRow)
		{
			// 테이블의 이동 수치를 기본값으로 보관합니다.
			BaseMaxWalkSpeed = PlayerDataRow->MaxSpeed;
			BaseMaxAcceleration = PlayerDataRow->MaxAcceleration;
			BaseBrakingDecelerationWalking = PlayerDataRow->BrakingDeceleration;
			BaseGroundFriction = PlayerDataRow->GroundFriction;
			BaseJumpZVelocity = PlayerDataRow->JumpZVelocity;
			BaseAirControl = PlayerDataRow->AirControl;
			BaseBrakingDecelerationFalling = PlayerDataRow->BrakingDecelerationFalling;
			BaseFallingLateralFriction = PlayerDataRow->FallingLateralFriction;
			BaseRotationRateYaw = PlayerDataRow->RotationRateYaw;

			// 보관한 기본값을 이동 컴포넌트에 적용합니다.
			GetCharacterMovement()->MaxWalkSpeed = BaseMaxWalkSpeed;
			GetCharacterMovement()->MaxAcceleration = BaseMaxAcceleration;
			GetCharacterMovement()->BrakingDecelerationWalking = BaseBrakingDecelerationWalking;
			GetCharacterMovement()->GroundFriction = BaseGroundFriction;
			GetCharacterMovement()->JumpZVelocity = BaseJumpZVelocity;
			GetCharacterMovement()->AirControl = BaseAirControl;
			GetCharacterMovement()->BrakingDecelerationFalling = BaseBrakingDecelerationFalling;
			GetCharacterMovement()->FallingLateralFriction = BaseFallingLateralFriction;
			GetCharacterMovement()->RotationRate.Yaw = BaseRotationRateYaw;
		}
		else
		{
			UE_LOG(LogDontDrop, Warning, TEXT("Failed to find player data row: %s"), *PlayerData.RowName.ToString());
		}
	}
	else
	{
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
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Started, this, &ADontDropCharacter::StartMoving);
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

void ADontDropCharacter::StartMoving(const FInputActionInstance& Instance)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Controller || IsMoveInputIgnored() || !Movement->IsMovingOnGround()
		|| Movement->Velocity.SizeSquared2D() > 1.f)
	{
		return;
	}

	const FVector2D Input = Instance.GetValue().Get<FVector2D>();
	if (Input.IsNearlyZero())
	{
		return;
	}

	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Direction = (FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X) * Input.Y
		+ FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y) * Input.X).GetSafeNormal();

	// 대각선 입력의 속도 증가를 막고, 약한 스틱 입력에는 비례해 적용합니다.
	const float Speed = FMath::Min(StartMoveSpeed, FMath::Max(Movement->MaxWalkSpeed, 0.f))
		* FMath::Min(Input.Size(), 1.f);
	Movement->Velocity.X = Direction.X * Speed;
	Movement->Velocity.Y = Direction.Y * Speed;
}

void ADontDropCharacter::Move(const FInputActionInstance& Instance)
{
	// input is a Vector2D
	FVector2D MovementVector = Instance.GetValue().Get<FVector2D>();

    if (AccelerationTime > 0.0f)
    {
        const float Alpha = FMath::Clamp(
            Instance.GetElapsedTime() / AccelerationTime,
            MinAccelerationAlpha,
            1.0f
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
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

void ADontDropCharacter::Attack()
{
	if (IsMoveInputIgnored() || !CombatComponent || !CombatComponent->CanAttack()) return;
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
