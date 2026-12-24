#include "Map/DDArenaZone.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ADDArenaZone::ADDArenaZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	PlatformMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatformMesh"));
	SetRootComponent(PlatformMesh);
	PlatformMesh->SetMobility(EComponentMobility::Movable);
	PlatformMesh->SetCollisionProfileName(TEXT("BlockAll"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) PlatformMesh->SetStaticMesh(Cube.Object);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> HammerWarning(TEXT("/Game/CombatVFX/M_TerrainHammerWarning.M_TerrainHammerWarning"));
    HammerWarningMaterial = HammerWarning.Object;
}

int32 ADDArenaZone::GetRingIndex() const { return RingIndex; }
FZoneStateData ADDArenaZone::GetZoneData() const { return ZoneData; }

void ADDArenaZone::BeginWarning(float CollapseServerTime)
{
	if (!HasAuthority() || ZoneData.State != EZoneState::Active) return;
	ZoneData.State = EZoneState::Warning;
	ZoneData.CollapseServerTime = CollapseServerTime;
	ApplyZoneState();
	ForceNetUpdate();
}

void ADDArenaZone::CollapseZone()
{
	if (!HasAuthority() || ZoneData.State == EZoneState::Collapsed) return;
	ZoneData.State = EZoneState::Collapsed;
	ZoneData.CollapseServerTime = -1.0f;
	ApplyZoneState();
	ForceNetUpdate();
}

void ADDArenaZone::ResetZone()
{
	if (!HasAuthority()) return;
    HammerPreviewMaterial = nullptr;
    HammerWarningSources.Reset();
    bHammerWarning = false;
	ZoneData = FZoneStateData();
	ApplyZoneState();
	ForceNetUpdate();
}

void ADDArenaZone::BeginPlay()
{
	Super::BeginPlay();
	ApplyZoneState();
}

void ADDArenaZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADDArenaZone, ZoneData);
    DOREPLIFETIME(ADDArenaZone, bHammerWarning);
}

void ADDArenaZone::OnRep_ZoneData() { ApplyZoneState(); }

void ADDArenaZone::ApplyZoneState()
{
	if (!bAppearanceCached)
	{
		for (int32 Slot = 0; Slot < PlatformMesh->GetNumMaterials(); ++Slot)
		{
			OriginalMaterials.Add(PlatformMesh->GetMaterial(Slot));
		}
		bAppearanceCached = true;
	}
	const bool bCollapsed = ZoneData.State == EZoneState::Collapsed;
    if (bCollapsed) { HammerPreviewMaterial = nullptr; }
	PlatformMesh->SetVisibility(!bCollapsed, true);
	TArray<USceneComponent*> Components;
	PlatformMesh->GetChildrenComponents(true, Components);
	Components.Add(PlatformMesh);
	if (bCollapsed)
	{
		for (USceneComponent* Component : Components)
		{
			if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
			{
				if (!SavedCollisionModes.Contains(Primitive))
					SavedCollisionModes.Add(Primitive, Primitive->GetCollisionEnabled());
				Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
	}
	else
	{
		for (const auto& Entry : SavedCollisionModes)
		{
			if (UPrimitiveComponent* Primitive = Entry.Key.Get()) Primitive->SetCollisionEnabled(Entry.Value);
		}
		SavedCollisionModes.Reset();
	}
    ApplyWarningMaterials();
	OnZoneStateUpdated(ZoneData);
}

void ADDArenaZone::ApplyWarningMaterials()
{
    UMaterialInterface* Override = bHammerWarning && HammerWarningMaterial ? HammerWarningMaterial.Get()
        : (ZoneData.State == EZoneState::Warning ? WarningMaterial.Get() : HammerPreviewMaterial.Get());
    for (int32 Slot = 0; Slot < OriginalMaterials.Num(); ++Slot)
    {
        PlatformMesh->SetMaterial(Slot, Override ? Override : OriginalMaterials[Slot].Get());
    }
}

void ADDArenaZone::SetHammerPreview(UMaterialInterface* Material)
{
    if (HammerPreviewMaterial == Material) { return; }
    HammerPreviewMaterial = Material;
    if (bAppearanceCached) { ApplyWarningMaterials(); }
}

void ADDArenaZone::OnRep_HammerWarning()
{
    // Initial property replication may arrive before BeginPlay caches the base materials.
    if (bAppearanceCached) { ApplyWarningMaterials(); }
}

void ADDArenaZone::SetHammerWarning(AActor* Source, bool bEnabled)
{
    if (!HasAuthority() || !Source) { return; }
    for (auto It = HammerWarningSources.CreateIterator(); It; ++It)
    {
        if (!It->IsValid()) { It.RemoveCurrent(); }
    }
    if (bEnabled && ZoneData.State != EZoneState::Collapsed) { HammerWarningSources.Add(Source); }
    else { HammerWarningSources.Remove(Source); }
    const bool bNewWarning = !HammerWarningSources.IsEmpty();
    if (bHammerWarning == bNewWarning) { return; }
    bHammerWarning = bNewWarning;
    OnRep_HammerWarning();
    ForceNetUpdate();
}
