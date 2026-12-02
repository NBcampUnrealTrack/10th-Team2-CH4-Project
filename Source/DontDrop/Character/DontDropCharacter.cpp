// Copyright Epic Games, Inc. All Rights Reserved.

#include "DontDropCharacter.h"
#include "Materials/MaterialInterface.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "DontDrop.h"
#include "InputAction.h"
#include "Combat/CombatComponent.h"
#include "Combat/KnockbackComponent.h"
#include "System/DDMatchGameMode.h"
#include "System/DDUnlockSubsystem.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
    constexpr float ChargeViewBlendDuration = 0.25f;
}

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
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Silver(TEXT("/Game/Characters/Materials/Equipment/M_DD_Equipment_Silver"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Dark(TEXT("/Game/Characters/Materials/Equipment/M_DD_Equipment_Dark"));
	LightArmorShell = Silver.Object;
	HeavyArmorShell = Dark.Object;
    static ConstructorHelpers::FObjectFinder<UDataTable> AppearanceTable(
        TEXT("/Game/Characters/Data/DT_DD_CharacterAppearance.DT_DD_CharacterAppearance"));
    if (AppearanceTable.Succeeded()) DefaultAppearanceRow.DataTable = AppearanceTable.Object;

	// 캡슐 크기
	//GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// 캐릭터의 이동과 화면의 회전을 분리
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	// 캐릭터가 이동하는 방향으로 회전
	GetCharacterMovement()->bOrientRotationToMovement = true;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	PrimaryActorTick.bCanEverTick = true;
    CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("CombatComponent"));
	KnockbackComponent = CreateDefaultSubobject<UKnockbackComponent>(TEXT("KnockbackComponent"));
	ArmorComponent = CreateDefaultSubobject<UArmorComponent>(TEXT("ArmorComponent"));

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

bool ADontDropCharacter::InitializeCombatEquipment_Implementation(FName WeaponID, FName ArmorID)
{
    return CombatComponent && CombatComponent->InitializeEquipment(WeaponID, ArmorID);
}

void ADontDropCharacter::BeginPlay()
{
	Super::BeginPlay();
    SetActorTickEnabled(true);
    if (CombatComponent) { GetCharacterMovement()->AddTickPrerequisiteComponent(CombatComponent); }

	// 화면 밖 본 갱신과 이동 후 그림자 갱신
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Always;

	ApplyCharacterData();
    RefreshAppearance();
    if (CombatComponent)
    {
        CombatComponent->OnBlockStateChanged.AddUniqueDynamic(this, &ADontDropCharacter::HandleBlockMovementChanged);
        CombatComponent->OnAttackStateChanged.AddUniqueDynamic(this, &ADontDropCharacter::HandleAttackMovementChanged);
        HandleBlockMovementChanged(CombatComponent->IsBlocking());
    }

	// BP 또는 C++에서 붙여둔 방어구 컴포넌트를 찾습니다.
	if (UArmorComponent* Armor = FindComponentByClass<UArmorComponent>())
	{
		// 같은 함수가 중복으로 구독되지 않도록 연결합니다.
		Armor->OnArmorStateChanged.AddUniqueDynamic(
			this,
			&ADontDropCharacter::HandleArmorStateChanged
		);

		HandleArmorStateChanged(Armor->GetPreHitSnapshot());
	}
}

void ADontDropCharacter::HandleArmorStateChanged(const FArmorSnapshot& State)
{
	ApplyArmorWeightToMovement(State.CurrentWeight);

	if (GetNetMode() != NM_DedicatedServer && !State.ArmorID.IsNone())
	{
		RefreshArmorColor();
		UpdateArmorAppearance(State.RemainingParts);
	}
}

void ADontDropCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADontDropCharacter, AppearanceSelections);
}

void ADontDropCharacter::RefreshAppearance()
{
    TArray<FCharacterAppearanceSelection> Applied;
    if (UpdateAppearanceMeshes(AppearanceSelections, false, Applied) && HasAuthority())
        AppearanceSelections = MoveTemp(Applied);
}

void ADontDropCharacter::OnRep_AppearanceSelections()
{
    if (HasActorBegunPlay()) RefreshAppearance();
}

bool ADontDropCharacter::CanSelectHelmet(int32 Index) const
{
    const int32 RequiredWins = UDDUnlockSubsystem::GetRequiredHelmetWins(Index);
    if (RequiredWins <= 0) return RequiredWins == 0;

    const APlayerController* PlayerController = Cast<APlayerController>(GetController());
    UDDUnlockSubsystem* Unlocks = ULocalPlayer::GetSubsystem<UDDUnlockSubsystem>(
        PlayerController ? PlayerController->GetLocalPlayer() : nullptr);
    return Unlocks && Unlocks->GetProgress(EDDUnlockStat::Wins) >= RequiredWins;
}

bool ADontDropCharacter::CanSelectFace(int32 Index) const
{
    const int32 RequiredKills = UDDUnlockSubsystem::GetRequiredFaceKills(Index);
    if (RequiredKills <= 0) return RequiredKills == 0;

    const APlayerController* PlayerController = Cast<APlayerController>(GetController());
    UDDUnlockSubsystem* Unlocks = ULocalPlayer::GetSubsystem<UDDUnlockSubsystem>(
        PlayerController ? PlayerController->GetLocalPlayer() : nullptr);
    return Unlocks && Unlocks->GetProgress(EDDUnlockStat::Kills) >= RequiredKills;
}

void ADontDropCharacter::ApplyAppearanceSelections(const TArray<FCharacterAppearanceSelection>& Selections)
{
    // Unlock progress lives in the owning local player's profile.
    if (IsLocallyControlled())
    {
        static const FName HelmetRowName(TEXT("Helmet"));
        static const FName FaceRowName(TEXT("Face"));
        for (const FCharacterAppearanceSelection& Selection : Selections)
        {
            if (Selection.RowName == HelmetRowName && !CanSelectHelmet(Selection.PartIndex)) return;
            if (Selection.RowName == FaceRowName && !CanSelectFace(Selection.PartIndex)) return;
        }
    }

    if (!HasAuthority())
    {
        if (IsLocallyControlled()) ServerApplyAppearanceSelections(Selections);
        return;
    }
    TArray<FCharacterAppearanceSelection> Applied;
    if (UpdateAppearanceMeshes(Selections, true, Applied))
    {
        AppearanceSelections = MoveTemp(Applied);
        ForceNetUpdate();
    }
}

void ADontDropCharacter::ServerApplyAppearanceSelections_Implementation(const TArray<FCharacterAppearanceSelection>& Selections)
{
    ApplyAppearanceSelections(Selections);
}

void ADontDropCharacter::HandleBlockMovementChanged(bool bBlocking)
{
    const bool bCharging = CombatComponent && CombatComponent->IsShieldCharging();
    GetCharacterMovement()->bOrientRotationToMovement = !bBlocking && !bCharging;
	GetCharacterMovement()->bUseControllerDesiredRotation = bBlocking || bCharging;

    ApplyArmorWeightToMovement(ArmorComponent ? ArmorComponent->CurrentWeight : 0.f);
}

bool ADontDropCharacter::UpdateAppearanceMeshes(
	const TArray<FCharacterAppearanceSelection>& Selections,
	bool bValidateRequestedSelections,
	TArray<FCharacterAppearanceSelection>& AppliedSelections)
{
	const UDataTable* AppearanceTable = DefaultAppearanceRow.DataTable;
	USkeletalMeshComponent* BodyComponent = GetMesh();
	const USkeletalMesh* BodyMesh = BodyComponent ? BodyComponent->GetSkeletalMeshAsset() : nullptr;
	if (!AppearanceTable || AppearanceTable->GetRowStruct() != FCharacterAppearanceRow::StaticStruct()
		|| !BodyMesh || !BodyMesh->GetSkeleton())
	{
		return false;
	}

	const TArray<FName> RowNames = AppearanceTable->GetRowNames();
	if (bValidateRequestedSelections && Selections.Num() > RowNames.Num())
	{
		return false;
	}

	TMap<FName, int32> RequestedIndices;
	for (const FCharacterAppearanceSelection& Selection : Selections)
	{
		if (bValidateRequestedSelections &&
			(!AppearanceTable->GetRowMap().Contains(Selection.RowName) || RequestedIndices.Contains(Selection.RowName)))
		{
			return false;
		}
		RequestedIndices.Add(Selection.RowName, Selection.PartIndex);
	}

	// 모든 요청을 확인한 뒤 메시를 교체합니다.
	TMap<FName, TArray<USkeletalMesh*>> ResolvedMeshes;
	for (const FName RowName : RowNames)
	{
		const FCharacterAppearanceRow* Row = AppearanceTable->FindRow<FCharacterAppearanceRow>(
			RowName, TEXT("ApplyAppearanceSelections"));
		const int32* RequestedIndex = RequestedIndices.Find(RowName);
		if (Row && !Row->bCustomizable)
		{
			if (bValidateRequestedSelections && RequestedIndex)
			{
				return false;
			}
			RequestedIndex = nullptr;
		}
		int32 PartIndex = RequestedIndex ? *RequestedIndex : 0;

		if (Row && !Row->MeshParts.IsValidIndex(PartIndex) && !bValidateRequestedSelections)
		{
			PartIndex = 0;
		}

		TArray<USkeletalMesh*> PartMeshes;
		if (Row && Row->MeshParts.IsValidIndex(PartIndex))
		{
			const FCharacterMeshPart& Part = Row->MeshParts[PartIndex];
			USkeletalMesh* MainMesh = Part.SkeletalMesh.LoadSynchronous();
			if (MainMesh && MainMesh->GetSkeleton() == BodyMesh->GetSkeleton())
			{
				PartMeshes.Add(MainMesh);
				for (const TSoftObjectPtr<USkeletalMesh>& MeshAsset : Part.AdditionalMeshes)
				{
					USkeletalMesh* AdditionalMesh = MeshAsset.LoadSynchronous();
					if (!AdditionalMesh || AdditionalMesh->GetSkeleton() != BodyMesh->GetSkeleton())
					{
						PartMeshes.Reset();
						break;
					}
					PartMeshes.Add(AdditionalMesh);
				}
			}
		}

		if (PartMeshes.IsEmpty())
		{
			if (bValidateRequestedSelections && RequestedIndex)
			{
				UE_LOG(LogDontDrop, Warning, TEXT("외형 파츠를 적용할 수 없습니다: %s [%d]"), *RowName.ToString(), PartIndex);
				return false;
			}
			continue;
		}

		ResolvedMeshes.Add(RowName, MoveTemp(PartMeshes));
		if (Row->bCustomizable)
		{
			FCharacterAppearanceSelection& Applied = AppliedSelections.AddDefaulted_GetRef();
			Applied.RowName = RowName;
			Applied.PartIndex = PartIndex;
		}
	}

	if (GetNetMode() == NM_DedicatedServer)
	{
		return true;
	}

	for (auto It = AppearancePartComponents.CreateIterator(); It; ++It)
	{
		if (!ResolvedMeshes.Contains(It.Key()))
		{
			for (USkeletalMeshComponent* Component : It.Value().Meshes)
			{
				if (IsValid(Component))
				{
					Component->DestroyComponent();
				}
			}
			It.RemoveCurrent();
		}
	}

	for (const TPair<FName, TArray<USkeletalMesh*>>& Entry : ResolvedMeshes)
	{
		const TArray<USkeletalMesh*>& Meshes = Entry.Value;
		TArray<TObjectPtr<USkeletalMeshComponent>>& Components =
			AppearancePartComponents.FindOrAdd(Entry.Key).Meshes;

		// 이전 후보보다 메시가 적으면 남는 컴포넌트를 제거합니다.
		while (Components.Num() > Meshes.Num())
		{
			USkeletalMeshComponent* ExtraComponent = Components.Pop(EAllowShrinking::No);
			if (IsValid(ExtraComponent))
			{
				ExtraComponent->DestroyComponent();
			}
		}

		Components.SetNum(Meshes.Num());
		for (int32 MeshIndex = 0; MeshIndex < Meshes.Num(); ++MeshIndex)
		{
			TObjectPtr<USkeletalMeshComponent>& PartComponent = Components[MeshIndex];
			if (!IsValid(PartComponent.Get()))
			{
				PartComponent = NewObject<USkeletalMeshComponent>(this);
				PartComponent->SetupAttachment(BodyComponent);
				PartComponent->bUseAttachParentBound = true;
				PartComponent->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Always;
				PartComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				PartComponent->SetGenerateOverlapEvents(false);
				PartComponent->RegisterComponent();
			}

			USkeletalMesh* PartMesh = Meshes[MeshIndex];
			if (PartComponent->GetSkeletalMeshAsset() != PartMesh)
			{
				PartComponent->SetSkeletalMesh(PartMesh);
				PartComponent->SetLeaderPoseComponent(BodyComponent, true);
			}
		}
	}

	AppliedArmorColorID = NAME_None;
	RefreshArmorColor();
	if (ArmorComponent && !ArmorComponent->ArmorID.IsNone())
	{
		UpdateArmorAppearance(ArmorComponent->RemainingParts);
	}
	return true;
}

void ADontDropCharacter::RefreshArmorColor()
{
	if (!ArmorComponent || AppliedArmorColorID == ArmorComponent->ArmorID) return;
	AppliedArmorColorID = ArmorComponent->ArmorID;
	UMaterialInterface* Tint = nullptr;
	if (AppliedArmorColorID == TEXT("Light")) Tint = LightArmorShell;
	if (AppliedArmorColorID == TEXT("Heavy")) Tint = HeavyArmorShell;

	for (const auto& Entry : ArmorAppearanceParts)
	{
		const auto* Parts = AppearancePartComponents.Find(Entry.Key);
		if (!Parts) continue;
		for (USkeletalMeshComponent* Part : Parts->Meshes)
		{
			if (!IsValid(Part) || !Part->GetSkeletalMeshAsset()) continue;
			const auto& Slots = Part->GetSkeletalMeshAsset()->GetMaterials();
			for (int32 Index = 0; Index < Slots.Num(); ++Index)
			{
				const auto* Original = Slots[Index].MaterialInterface.Get();
				if (Original && Original->GetFName() == TEXT("M_DD_Shell"))
					Part->SetMaterial(Index, Tint);
			}
		}
	}
}

void ADontDropCharacter::UpdateArmorAppearance(const TArray<EDDArmorPart>& RemainingParts)
{

	for (const auto& Entry : ArmorAppearanceParts)
	{
		FCharacterAppearanceComponents* Parts =
			AppearancePartComponents.Find(Entry.Key);

		if (!Parts)
		{
			continue;
		}

		const bool bVisible = RemainingParts.Contains(Entry.Value);

		for (USkeletalMeshComponent* Component : Parts->Meshes)
		{
			if (IsValid(Component))
			{
				Component->SetVisibility(bVisible);
			}
		}
	}

}

void ADontDropCharacter::ApplyArmorWeightToMovement(float ArmorWeight)
{
	if (ArmorWeight < 0.0f)
	{
		UE_LOG(LogDontDrop, Warning, TEXT("Armor weight cannot be negative. Value: %f"), ArmorWeight);
		return;
	}
	// 무게에 따른 이동속도 적용
	float NewMaxWalkSpeed = BaseMaxWalkSpeed - (ArmorWeight * WeightSpeedReductionFactor);
	NewMaxWalkSpeed = FMath::Max(NewMaxWalkSpeed, MinSpeed);
    const bool bBlocking = CombatComponent && CombatComponent->IsBlocking();
    GetCharacterMovement()->MaxWalkSpeed = NewMaxWalkSpeed * (bBlocking ? BlockMoveSpeedMultiplier : 1.f);
    const float WeightedAcceleration = FMath::Max(BaseMaxAcceleration - ArmorWeight * WeightAccelerationReductionFactor, 0.f);
    GetCharacterMovement()->MaxAcceleration = WeightedAcceleration * (bBlocking ? BlockAccelerationMultiplier : 1.f);
    if (CombatComponent && CombatComponent->IsShieldCharging())
    {
        const FDDWeaponRow Weapon = CombatComponent->GetWeaponData();
        GetCharacterMovement()->MaxWalkSpeed *= FMath::Clamp(Weapon.ChargeSpeedMultiplier, 1.f, 3.f);
        GetCharacterMovement()->MaxAcceleration *= FMath::Clamp(Weapon.ChargeAccelerationMultiplier, 1.f, 3.f);
    }
	// 무게에 따른 지상 감속도 적용
	float NewBrakingDecelerationWalking = BaseBrakingDecelerationWalking + (ArmorWeight * WeightGroundBrakingReductionFactor);
	NewBrakingDecelerationWalking = FMath::Max(NewBrakingDecelerationWalking, 0.f);
	GetCharacterMovement()->BrakingDecelerationWalking = NewBrakingDecelerationWalking;

	// 무게에 따른 공중 감속도 적용
	float NewBrakingDecelerationFalling = BaseBrakingDecelerationFalling + (ArmorWeight * WeightFallingBrakingReductionFactor);
	NewBrakingDecelerationFalling = FMath::Max(NewBrakingDecelerationFalling, 0.0f);
	GetCharacterMovement()->BrakingDecelerationFalling = NewBrakingDecelerationFalling;

	// 무게에 따른 지상 마찰력 적용
	float NewGroundFriction = BaseGroundFriction - (ArmorWeight * WeightGroundFrictionReductionFactor);
	NewGroundFriction = FMath::Max(NewGroundFriction, 0.f);
	GetCharacterMovement()->GroundFriction = NewGroundFriction;

	// 무게에 따른 공중 마찰력 적용
	float NewFallingLateralFriction = BaseFallingLateralFriction - (ArmorWeight * WeightFallingFrictionReductionFactor);
	NewFallingLateralFriction = FMath::Max(NewFallingLateralFriction, 0.f);
	GetCharacterMovement()->FallingLateralFriction = NewFallingLateralFriction;

	// 무게에 따른 중력 배율 적용
	float NewGravityScale = BaseGravityScale + (ArmorWeight * WeightGravityIncreaseFactor);
	GetCharacterMovement()->GravityScale = FMath::Max(NewGravityScale, 0.f);

	UE_LOG(LogDontDrop, Log, TEXT("Applied armor weight: %f. New MaxWalkSpeed: %f"), ArmorWeight, NewMaxWalkSpeed);
}

void ADontDropCharacter::ApplyCharacterData()
{
	FPlayerMovementTuningRow MovementTuning;
	if (PlayerMovementTuning.DataTable && !PlayerMovementTuning.RowName.IsNone())
	{
		if (const FPlayerMovementTuningRow* Row =
			PlayerMovementTuning.DataTable->FindRow<FPlayerMovementTuningRow>(
				PlayerMovementTuning.RowName, TEXT("ApplyMovementTuning")))
		{
			MovementTuning = *Row;
		}
		else
		{
			UE_LOG(LogDontDrop, Warning, TEXT("PlayerMovementTuning 행을 찾을 수 없습니다: %s. 구조체 기본값을 사용합니다."), *PlayerMovementTuning.RowName.ToString());
		}
	}
	else
	{
		UE_LOG(LogDontDrop, Warning, TEXT("PlayerMovementTuning 테이블 또는 행 이름이 지정되지 않았습니다. 구조체 기본값을 사용합니다."));
	}
	WeightSpeedReductionFactor = MovementTuning.WeightSpeedReductionFactor;
	WeightAccelerationReductionFactor = FMath::Max(MovementTuning.WeightAccelerationReductionFactor, 0.f);
	WeightGroundBrakingReductionFactor = FMath::Max(MovementTuning.WeightGroundBrakingReductionFactor, 0.f);
	WeightFallingBrakingReductionFactor = FMath::Max(MovementTuning.WeightFallingBrakingReductionFactor, 0.f);
	WeightGroundFrictionReductionFactor = FMath::Max(MovementTuning.WeightGroundFrictionReductionFactor, 0.f);
	WeightFallingFrictionReductionFactor = FMath::Max(MovementTuning.WeightFallingFrictionReductionFactor, 0.f);
	WeightGravityIncreaseFactor = FMath::Max(MovementTuning.WeightGravityIncreaseFactor, 0.f);
    BlockMoveSpeedMultiplier = FMath::Clamp(MovementTuning.BlockMoveSpeedMultiplier, 0.f, 1.f);
    BlockAccelerationMultiplier = FMath::Clamp(MovementTuning.BlockAccelerationMultiplier, 0.f, 1.f);
	MinSpeed = FMath::Max(MovementTuning.MinSpeed, 0.f);
	StartMoveSpeed = FMath::Max(MovementTuning.StartMoveSpeed, 0.f);
	AccelerationTime = FMath::Max(MovementTuning.AccelerationTime, 0.f);
	MinAccelerationAlpha = FMath::Clamp(MovementTuning.MinAccelerationAlpha, 0.f, 1.f);

	/*
	MaxArmorWeight = MovementTuning.MaxArmorWeight;
	LookSensitivity = MovementTuning.LookSensitivity;
	*/

	// 테이블이나 행이 없으면 새 구조체의 기본값을 그대로 사용합니다.
	FPlayerDataRow CharacterData;
	if (PlayerData.DataTable && !PlayerData.RowName.IsNone())
	{
		if (const FPlayerDataRow* Row = PlayerData.DataTable->FindRow<FPlayerDataRow>(PlayerData.RowName, TEXT("ApplyCharacterData")))
		{
			CharacterData = *Row;
		}
		else
		{
			UE_LOG(LogDontDrop, Warning, TEXT("PlayerData 행을 찾을 수 없습니다: %s. 구조체 기본값을 사용합니다."), *PlayerData.RowName.ToString());
		}
	}
	else
	{
		UE_LOG(LogDontDrop, Warning, TEXT("PlayerData 테이블 또는 행 이름이 지정되지 않았습니다. 구조체 기본값을 사용합니다."));
	}

	// 기본값 저장
	BaseMaxWalkSpeed = CharacterData.MaxSpeed;
	BaseMaxAcceleration = CharacterData.MaxAcceleration;
	BaseBrakingDecelerationWalking = CharacterData.BrakingDeceleration;
	BaseGroundFriction = CharacterData.GroundFriction;
	BaseGravityScale = FMath::Max(CharacterData.GravityScale, 0.f);
	BaseJumpZVelocity = CharacterData.JumpZVelocity;
	BaseAirControl = CharacterData.AirControl;
	BaseBrakingDecelerationFalling = CharacterData.BrakingDecelerationFalling;
	BaseFallingLateralFriction = CharacterData.FallingLateralFriction;
	BaseRotationRateYaw = CharacterData.RotationRateYaw;

	GetCharacterMovement()->MaxWalkSpeed = BaseMaxWalkSpeed;
	GetCharacterMovement()->MaxAcceleration = BaseMaxAcceleration;
	GetCharacterMovement()->BrakingDecelerationWalking = BaseBrakingDecelerationWalking;
	GetCharacterMovement()->GroundFriction = BaseGroundFriction;
	GetCharacterMovement()->GravityScale = BaseGravityScale;
	GetCharacterMovement()->JumpZVelocity = BaseJumpZVelocity;
	GetCharacterMovement()->AirControl = BaseAirControl;
	GetCharacterMovement()->BrakingDecelerationFalling = BaseBrakingDecelerationFalling;
	GetCharacterMovement()->FallingLateralFriction = BaseFallingLateralFriction;
	GetCharacterMovement()->RotationRate.Yaw = BaseRotationRateYaw;
}



void ADontDropCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ADontDropCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Started, this, &ADontDropCharacter::StartMoving);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADontDropCharacter::Move);
        EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ADontDropCharacter::StopSteering);
        EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &ADontDropCharacter::StopSteering);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADontDropCharacter::Look);
		// 공격
		EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Triggered, this, &ADontDropCharacter::Attack);
        EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Completed, this, &ADontDropCharacter::StopAttack);
        EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Canceled, this, &ADontDropCharacter::StopAttack);

		// 가드
		EnhancedInputComponent->BindAction(BlockAction, ETriggerEvent::Started, this, &ADontDropCharacter::StartBlock);
		EnhancedInputComponent->BindAction(BlockAction, ETriggerEvent::Completed, this, &ADontDropCharacter::StopBlock);
	}
	else
	{
		UE_LOG(LogDontDrop, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ADontDropCharacter::StartMoving(const FInputActionInstance& Instance)
{
    if (CombatComponent && CombatComponent->IsShieldCharging()) { return; }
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

	const float Speed = FMath::Min(StartMoveSpeed, FMath::Max(Movement->MaxWalkSpeed, 0.f))
		* FMath::Min(Input.Size(), 1.f);
	Movement->Velocity.X = Direction.X * Speed;
	Movement->Velocity.Y = Direction.Y * Speed;
}

void ADontDropCharacter::Move(const FInputActionInstance& Instance)
{
	// input is a Vector2D
	FVector2D MovementVector = Instance.GetValue().Get<FVector2D>();
    if (CombatComponent && CombatComponent->IsShieldCharging())
    {
        ChargeSteering = FMath::Clamp(MovementVector.X, -1.f, 1.f);
        return;
    }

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
    if (CombatComponent && CombatComponent->IsShieldCharging()) { return; }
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

	CombatComponent->RequestAttack();
}

void ADontDropCharacter::StopAttack()
{
    if (CombatComponent) { CombatComponent->RequestStopAttack(); }
}

void ADontDropCharacter::StartBlock()
{

	if (CombatComponent)
	{
		CombatComponent->RequestCombatBlock(true);
	}
}

void ADontDropCharacter::StopBlock()
{

	if (CombatComponent)
	{
		CombatComponent->RequestCombatBlock(false);
	}
}

void ADontDropCharacter::DoMove(float Right, float Forward)
{
    if (CombatComponent && CombatComponent->IsShieldCharging()) { ChargeSteering = FMath::Clamp(Right, -1.f, 1.f); return; }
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
    if (CombatComponent && CombatComponent->IsShieldCharging()) { return; }
	// signal the character to jump
	Jump();
}

void ADontDropCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

bool ADontDropCharacter::GetLastHitInfo(APlayerState*& OutAttacker, double& OutServerHitTime) const
{
    OutAttacker = nullptr;
    OutServerHitTime = 0.0;
    return CombatComponent && CombatComponent->GetLastHitInfo(OutAttacker, OutServerHitTime);
}

void ADontDropCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    ChargeViewBlendRemaining = FMath::Max(0.f, ChargeViewBlendRemaining - DeltaSeconds);
    UpdateChargeMovement(DeltaSeconds);
}

FRotator ADontDropCharacter::GetViewRotation() const
{
    FRotator ViewRotation = Super::GetViewRotation();
    if (ChargeViewBlendRemaining > 0.f && IsLocallyControlled())
    {
        const float Remaining = ChargeViewBlendRemaining / ChargeViewBlendDuration;
        const float ViewOffset = ChargeViewStartYawOffset * FMath::SmoothStep(0.f, 1.f, Remaining);
        ViewRotation.Yaw = FRotator::NormalizeAxis(ViewRotation.Yaw + ViewOffset);
    }
    return ViewRotation;
}

void ADontDropCharacter::HandleAttackMovementChanged(const FDDAttackState& State)
{
    UpdateChargeMovement(0.f);
}

void ADontDropCharacter::StopSteering() { ChargeSteering = 0.f; }

void ADontDropCharacter::UpdateChargeMovement(float DeltaSeconds)
{
    const bool bCharging = CombatComponent && CombatComponent->IsShieldCharging();
    const int32 CurrentID = CombatComponent ? CombatComponent->GetAttackState().AttackID : INDEX_NONE;
    if (bCharging != bChargeMovementApplied || (bCharging && CurrentID != ChargeMovementAttackID))
    {
        bChargeMovementApplied = bCharging;
        ChargeMovementAttackID = CurrentID;
        ChargeSteering = 0.f;
        if (bCharging && Controller)
        {
            const double PreviousViewYaw = GetViewRotation().Yaw;
            ChargeCameraRotation = Controller->GetControlRotation();
            ChargeCameraRotation.Yaw = CombatComponent->GetAttackState().SwingYaw;
            ChargeCameraRotation.Roll = 0.f;

            if (IsLocallyControlled())
            {
                // Keep the charge's control yaw immediate and blend only the camera view.
                ChargeViewStartYawOffset = FMath::FindDeltaAngleDegrees(ChargeCameraRotation.Yaw, PreviousViewYaw);
                ChargeViewBlendRemaining = ChargeViewBlendDuration;
            }
        }
        HandleBlockMovementChanged(CombatComponent && CombatComponent->IsBlocking());
    }
    if (!bCharging || !Controller || !IsLocallyControlled()) { return; }
    const FDDWeaponRow Weapon = CombatComponent->GetWeaponData();
    ChargeCameraRotation.Yaw = FRotator::NormalizeAxis(ChargeCameraRotation.Yaw
        + ChargeSteering * FMath::Clamp(Weapon.ChargeTurnRate, 0.f, 180.f) * DeltaSeconds);
    Controller->SetControlRotation(ChargeCameraRotation);
    // CharacterMovement handles acceleration, collisions and network movement prediction.
    if (!IsMoveInputIgnored() && CombatComponent->GetAttackState().Phase == EAttackState::Active)
    {
        AddMovementInput(FRotator(0.f, ChargeCameraRotation.Yaw, 0.f).Vector(), 1.f);
    }
}
