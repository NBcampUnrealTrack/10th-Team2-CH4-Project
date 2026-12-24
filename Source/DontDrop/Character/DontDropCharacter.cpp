// Copyright Epic Games, Inc. All Rights Reserved.

#include "DontDropCharacter.h"
#include "DDAppearanceSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "System/DDPlayerSettings.h"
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
#include "Combat/ChargeMovementComponent.h"
#include "System/DDMatchGameMode.h"
#include "System/DDUnlockSubsystem.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// 방어구 색을 바꿀 슬롯을 찾는 이름입니다.
	const FName ArmorShellMaterialName(TEXT("M_DD_Shell"));
	const FName ArmorTintParameterName(TEXT("ArmorTint"));

	// EDDBodyRegion 순서와 같아야 합니다.
	const FName BodyColorParameterNames[] =
	{
		TEXT("BodyColor_Head"), TEXT("BodyColor_Torso"), TEXT("BodyColor_Arms"), TEXT("BodyColor_Legs")
	};
	static_assert(UE_ARRAY_COUNT(BodyColorParameterNames) == DDBodyRegionCount);
	const FName BodyPaintParameterName(TEXT("BodyPaintTexture"));

	constexpr EDDArmorType DesignedArmorTypes[] = { EDDArmorType::Light, EDDArmorType::Medium, EDDArmorType::Heavy };
}

FName ADontDropCharacter::GetArmorDesignRowName(EDDArmorType Type)
{
	static const FName LightRow(TEXT("Armor_Light")), MediumRow(TEXT("Armor_Medium")), HeavyRow(TEXT("Armor_Heavy"));
	switch (Type)
	{
	case EDDArmorType::Light: return LightRow;
	case EDDArmorType::Medium: return MediumRow;
	case EDDArmorType::Heavy: return HeavyRow;
	default: return NAME_None;
	}
}

TConstArrayView<FDDArmorDesign> ADontDropCharacter::GetArmorDesigns(EDDArmorType Type) const
{
	const UDataTable* Table = GetAppearanceTable();
	const FCharacterAppearanceRow* Row = Table
		? Table->FindRow<FCharacterAppearanceRow>(GetArmorDesignRowName(Type), TEXT("GetArmorDesigns"), false) : nullptr;
	return Row ? TConstArrayView<FDDArmorDesign>(Row->ArmorDesigns) : TConstArrayView<FDDArmorDesign>();
}

const FDDArmorDesign* ADontDropCharacter::FindArmorDesign(EDDArmorType Type, int32 Index) const
{
	const TConstArrayView<FDDArmorDesign> Designs = GetArmorDesigns(Type);
	return Designs.IsValidIndex(Index) ? &Designs[Index] : nullptr;
}

EDDArmorType ADontDropCharacter::GetWornArmorType() const
{
	return ArmorComponent ? ArmorComponent->GetArmorData().ArmorType : EDDArmorType::Unarmored;
}

const FCharacterMeshPart* ADontDropCharacter::FindAppearancePart(FName RowName, int32 PartIndex, const FDDArmorDesign* ArmorDesign) const
{
	const UDataTable* Table = GetAppearanceTable();
	const FCharacterAppearanceRow* Row = Table
		? Table->FindRow<FCharacterAppearanceRow>(RowName, TEXT("FindAppearancePart"), false) : nullptr;
	if (!Row || !Row->MeshParts.IsValidIndex(PartIndex)) return nullptr;

	const FCharacterMeshPart* DesignPart = PartIndex == 0 && ArmorDesign ? ArmorDesign->Parts.Find(RowName) : nullptr;
	return DesignPart ? DesignPart : &Row->MeshParts[PartIndex];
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
    ChargeMovementComponent = CreateDefaultSubobject<UChargeMovementComponent>(TEXT("ChargeMovementComponent"));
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
	// 이미 등록된 컴포넌트는 렌더 프록시를 다시 만들어야 그림자 설정이 적용됩니다(움직일 때 그림자 잔상 방지).
	GetMesh()->MarkRenderStateDirty();

	ApplyCharacterData();
    RefreshAppearance();
	if (!BodyPaint) OnRep_BodyPaint();	// 서버에서 BeginPlay 전에 복원한 칠을 그립니다.
	OnRep_BodyColors();
    if (CombatComponent)
    {
        CombatComponent->OnBlockStateChanged.AddUniqueDynamic(this, &ADontDropCharacter::HandleBlockMovementChanged);
        ChargeMovementComponent->OnMovementStateChanged.AddUObject(this, &ADontDropCharacter::HandleChargeMovementChanged);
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
		// 갑옷을 갈아입었으면 그 종류로 골라 둔 디자인으로 바꿉니다.
		if (AppliedArmorColorID != State.ArmorID) RefreshAppearance();
		UpdateArmorAppearance(State.RemainingParts);
	}
}

void ADontDropCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ADontDropCharacter, AppearanceSelections);
	DOREPLIFETIME(ADontDropCharacter, BodyColors);
	DOREPLIFETIME(ADontDropCharacter, BodyPaintData);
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
        SaveAppearance();
        ForceNetUpdate();
    }
}

void ADontDropCharacter::ServerApplyAppearanceSelections_Implementation(const TArray<FCharacterAppearanceSelection>& Selections)
{
    ApplyAppearanceSelections(Selections);
}

void ADontDropCharacter::ApplyBodyColors(const TArray<FColor>& Colors)
{
	if (Colors.Num() != DDBodyRegionCount) return;
	if (!HasAuthority())
	{
		if (IsLocallyControlled()) ServerApplyBodyColors(Colors);
		return;
	}

	BodyColors = Colors;
	for (FColor& Color : BodyColors)
	{
		// 알파는 색을 골랐는지만 나타냅니다. 반투명한 값이 섞이지 않게 정리합니다.
		Color = Color.A > 0 ? FColor(Color.R, Color.G, Color.B, 255) : FColor(0, 0, 0, 0);
	}
	OnRep_BodyColors();
	SaveAppearance();
	ForceNetUpdate();
}

void ADontDropCharacter::ServerApplyBodyColors_Implementation(const TArray<FColor>& Colors)
{
	ApplyBodyColors(Colors);
}

void ADontDropCharacter::OnRep_BodyColors()
{
	if (GetNetMode() != NM_DedicatedServer && GetMesh())
	{
		SetBodyMeshColors(*GetMesh(), BodyColors, BodyPaint ? BodyPaint->GetTexture() : nullptr);
	}
}

void ADontDropCharacter::ApplyBodyPaint(const TArray<FDDPaintStroke>& Strokes)
{
	FDDBodyPaintData Paint;
	Paint.Strokes = UDDBodyPaintCanvas::LimitStrokes(Strokes);
	if (!HasAuthority())
	{
		if (IsLocallyControlled()) ServerApplyBodyPaint(Paint);
		return;
	}
	if (Paint == BodyPaintData) return;

	BodyPaintData = MoveTemp(Paint);
	OnRep_BodyPaint();
	SaveAppearance();
	ForceNetUpdate();
}

void ADontDropCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	RestoreAppearance();
}

void ADontDropCharacter::SaveAppearance() const
{
	UDDAppearanceSubsystem* Store = UGameInstance::GetSubsystem<UDDAppearanceSubsystem>(GetGameInstance());
	if (Store) Store->Save(GetPlayerState(), { AppearanceSelections, BodyColors, BodyPaintData });
}

void ADontDropCharacter::RestoreAppearance()
{
	// 같은 플레이어가 같은 캐릭터를 다시 맡을 때는 이미 입고 있으므로 건드리지 않습니다.
	if (!GetPlayerState() || AppearanceOwner == GetPlayerState()) return;
	AppearanceOwner = GetPlayerState();

	const UDDAppearanceSubsystem* Store = UGameInstance::GetSubsystem<UDDAppearanceSubsystem>(GetGameInstance());
	const FDDSavedAppearance* Saved = Store ? Store->Find(GetPlayerState()) : nullptr;
	if (!Saved) return;

	// 처음 고를 때 이미 검사한 값입니다. BeginPlay 전이면 BeginPlay가 입힙니다.
	AppearanceSelections = Saved->Selections;
	BodyColors = Saved->BodyColors;
	BodyPaintData = Saved->BodyPaint;
	if (HasActorBegunPlay())
	{
		RefreshAppearance();
		OnRep_BodyPaint();
		OnRep_BodyColors();
	}
	ForceNetUpdate();
}

void ADontDropCharacter::ServerApplyBodyPaint_Implementation(const FDDBodyPaintData& Paint)
{
	ApplyBodyPaint(Paint.Strokes);
}

void ADontDropCharacter::OnRep_BodyPaint()
{
	if (GetNetMode() == NM_DedicatedServer || (!BodyPaint && BodyPaintData.Strokes.IsEmpty())) return;
	if (!BodyPaint) BodyPaint = NewObject<UDDBodyPaintCanvas>(this);
	BodyPaint->SetStrokes(BodyPaintData.Strokes, true);
	OnRep_BodyColors();
}

void ADontDropCharacter::SetBodyMeshColors(USkeletalMeshComponent& Body, const TArray<FColor>& Colors, UTexture* Paint)
{
	const bool bPainted = Paint || Colors.ContainsByPredicate([](const FColor& Color) { return Color.A > 0; });
	for (int32 Index = 0; Index < Body.GetNumMaterials(); ++Index)
	{
		UMaterialInterface* Material = Body.GetMaterial(Index);
		FLinearColor Unused;
		if (!Material || !Material->GetVectorParameterValue(FHashedMaterialParameterInfo(BodyColorParameterNames[0]), Unused))
			continue;

		UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Material);
		// 다른 캐릭터의 인스턴스를 물려받았다면 함께 바뀌지 않도록 새로 만듭니다.
		if (!Dynamic || Dynamic->GetOuter() != &Body)
		{
			if (!Dynamic && !bPainted) continue;
			Dynamic = UMaterialInstanceDynamic::Create(Dynamic ? Dynamic->Parent.Get() : Material, &Body);
			Body.SetMaterial(Index, Dynamic);
		}
		for (int32 Region = 0; Region < DDBodyRegionCount; ++Region)
		{
			const FColor Color = Colors.IsValidIndex(Region) ? Colors[Region] : FColor(0, 0, 0, 0);
			Dynamic->SetVectorParameterValue(BodyColorParameterNames[Region], FLinearColor(Color));
		}
		UTexture* PaintTexture = Paint;
		if (!PaintTexture) Dynamic->Parent->GetTextureParameterValue(FHashedMaterialParameterInfo(BodyPaintParameterName), PaintTexture);
		Dynamic->SetTextureParameterValue(BodyPaintParameterName, PaintTexture);
	}
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GBodyColorCommand(TEXT("DD.BodyColor"),
	TEXT("Set the local character's body colors: DD.BodyColor <head> <torso> <arms> <legs> (RRGGBB or 'none')."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		ADontDropCharacter* Character = PC ? Cast<ADontDropCharacter>(PC->GetPawn()) : nullptr;
		if (!Character || Args.Num() != DDBodyRegionCount) return;
		TArray<FColor> Colors;
		for (const FString& Arg : Args) Colors.Add(Arg == TEXT("none") ? FColor(0, 0, 0, 0) : FColor::FromHex(Arg));
		Character->ApplyBodyColors(Colors);
	}));
#endif

void ADontDropCharacter::HandleBlockMovementChanged(bool bBlocking)
{
    GetCharacterMovement()->bOrientRotationToMovement = !bBlocking;
	GetCharacterMovement()->bUseControllerDesiredRotation = bBlocking;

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

	// 디자인은 갑옷 종류마다 따로 기억하고, 지금 입은 종류의 것만 메시에 씁니다.
	const EDDArmorType WornType = GetWornArmorType();
	const FDDArmorDesign* ArmorDesign = nullptr;
	for (const EDDArmorType Type : DesignedArmorTypes)
	{
		const FName DesignRow = GetArmorDesignRowName(Type);
		const int32* Requested = RequestedIndices.Find(DesignRow);
		int32 Index = Requested ? *Requested : 0;
		if (!FindArmorDesign(Type, Index))
		{
			if (bValidateRequestedSelections && Requested) return false;
			Index = 0;
		}
		if (Type == WornType) ArmorDesign = FindArmorDesign(Type, Index);
		if (!AppearanceTable->GetRowMap().Contains(DesignRow)) continue;
		FCharacterAppearanceSelection& Applied = AppliedSelections.AddDefaulted_GetRef();
		Applied.RowName = DesignRow;
		Applied.PartIndex = Index;
	}

	// 모든 요청을 확인한 뒤 메시를 교체합니다.
	TMap<FName, TArray<USkeletalMesh*>> ResolvedMeshes;
	for (const FName RowName : RowNames)
	{
		if (AppliedSelections.ContainsByPredicate([RowName](const auto& Entry) { return Entry.RowName == RowName; })) continue;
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
		if (const FCharacterMeshPart* FoundPart = FindAppearancePart(RowName, PartIndex, ArmorDesign))
		{
			const FCharacterMeshPart& Part = *FoundPart;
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
				// 이전 메시에 적용한 방어구 색 머티리얼이 새 메시에 남지 않게 지웁니다.
				PartComponent->EmptyOverrideMaterials();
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

	for (const auto& Entry : ArmorAppearanceParts)
	{
		const auto* Parts = AppearancePartComponents.Find(Entry.Key);
		if (!Parts) continue;
		for (USkeletalMeshComponent* Part : Parts->Meshes)
		{
			if (IsValid(Part)) ApplyArmorColor(*Part, GetWornArmorType());
		}
	}
}

void ADontDropCharacter::ApplyArmorColor(USkeletalMeshComponent& Part, EDDArmorType Type) const
{
	if (!ArmorComponent || !Part.GetSkeletalMeshAsset()) return;
	FDDArmorRow ArmorData = ArmorComponent->GetArmorData();
	if (ArmorData.ArmorType != Type && ArmorComponent->ArmorTable)
	{
		// 미리보기에서 입지 않은 종류를 볼 때는 그 종류의 색을 씁니다.
		ArmorComponent->ArmorTable->ForeachRow<FDDArmorRow>(TEXT("ApplyArmorColor"),
			[&ArmorData, Type](const FName&, const FDDArmorRow& Row) { if (Row.ArmorType == Type) ArmorData = Row; });
	}
	const auto& Slots = Part.GetSkeletalMeshAsset()->GetMaterials();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		UMaterialInterface* Original = Slots[Index].MaterialInterface.Get();
		if (!Original) continue;

		// 기존 방어구: M_DD_Shell 슬롯을 통째로 교체합니다. 비어 있으면 원래 머티리얼로 되돌립니다.
		if (Original->GetFName() == ArmorShellMaterialName)
		{
			Part.SetMaterial(Index, ArmorData.ShellMaterial);
			continue;
		}

		// 텍스처가 있는 방어구: ArmorTint 파라미터로 색만 적용합니다.
		FLinearColor DefaultTint;
		if (!Original->GetVectorParameterValue(FHashedMaterialParameterInfo(ArmorTintParameterName), DefaultTint))
			continue;

		if (!ArmorData.bApplyShellTint)
		{
			Part.SetMaterial(Index, nullptr);
			continue;
		}

		UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Index));
		if (!Dynamic || Dynamic->Parent != Original)
		{
			Dynamic = UMaterialInstanceDynamic::Create(Original, &Part);
			Part.SetMaterial(Index, Dynamic);
		}
		Dynamic->SetVectorParameterValue(ArmorTintParameterName, ArmorData.ShellTint);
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
    ChargeMovementComponent->ApplyMovementModifiers();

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
        EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, ChargeMovementComponent, &UChargeMovementComponent::StopSteering);
        EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, ChargeMovementComponent, &UChargeMovementComponent::StopSteering);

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
    if (ChargeMovementComponent && ChargeMovementComponent->IsCharging()) { return; }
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
    if (ChargeMovementComponent->HandleMovementInput(MovementVector.X)) { return; }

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
	// Keep 5 at normal speed and 10 at double speed, with usable aim at 0.
	const float Sensitivity = GetDefault<UDDPlayerSettings>()->Sensitivity;
	const float LookScale = Sensitivity < 5.f
		? FMath::Lerp(0.2f, 1.f, Sensitivity / 5.f)
		: Sensitivity / 5.f;
	LookAxisVector *= LookScale;

	if (GetController() != nullptr)
	{
		// Steering controls yaw during a rush. Pitch always uses the normal camera limits.
		if (!ChargeMovementComponent || !ChargeMovementComponent->IsCharging())
		{
			AddControllerYawInput(LookAxisVector.X);
		}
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
    if (ChargeMovementComponent->HandleMovementInput(Right)) { return; }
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
    if (ChargeMovementComponent && ChargeMovementComponent->IsCharging()) { return; }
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

FRotator ADontDropCharacter::GetViewRotation() const
{
    FRotator ViewRotation = Super::GetViewRotation();
    if (ChargeMovementComponent && IsLocallyControlled())
    {
        ViewRotation.Yaw = FRotator::NormalizeAxis(ViewRotation.Yaw + ChargeMovementComponent->GetViewYawOffset());
    }
    return ViewRotation;
}

void ADontDropCharacter::HandleChargeMovementChanged()
{
    HandleBlockMovementChanged(CombatComponent && CombatComponent->IsBlocking());
}
