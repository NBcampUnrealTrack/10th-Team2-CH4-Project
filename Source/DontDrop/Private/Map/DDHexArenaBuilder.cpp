#include "Map/DDHexArenaBuilder.h"
#include "Map/DDArenaZone.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#if WITH_EDITOR
#include "ScopedTransaction.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogDDHexArena, Log, All);

ADDHexArenaBuilder::ADDHexArenaBuilder()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	PlatformClass = ADDArenaZone::StaticClass();
}

int32 ADDHexArenaBuilder::CellDistance(int32 Q, int32 R)
{
	return FMath::Max3(FMath::Abs(Q), FMath::Abs(R), FMath::Abs(Q + R));
}

FVector ADDHexArenaBuilder::CellLocation(int32 Q, int32 R, float Radius, float EdgeGap)
{
	const float SpacingRadius = Radius + EdgeGap / FMath::Sqrt(3.f);
	return FVector(1.5f * SpacingRadius * Q, FMath::Sqrt(3.f) * SpacingRadius * (R + Q * 0.5f), 0.f);
}

void ADDHexArenaBuilder::ClearOwnedPlatforms()
{
#if WITH_EDITOR
	for (ADDArenaZone* Zone : GeneratedPlatforms)
	{
		// Never remove hand-placed zones or another builder's tiles.
		if (IsValid(Zone) && Zone->GetOwner() == this && Zone->GetWorld() == GetWorld())
		{
			Zone->Modify();
			GetWorld()->EditorDestroyActor(Zone, true);
		}
	}
	GeneratedPlatforms.Reset();
#endif
}

FVector ADDHexArenaBuilder::GetCellOffset(int32 Q, int32 R) const
{
	return CellLocation(Q, R, HexRadius, Gap);
}

void ADDHexArenaBuilder::BuildLayout(TMap<FIntPoint, int32>& CellRings) const
{
	for (int32 Q = -RingCount; Q <= RingCount; ++Q)
	{
		for (int32 R = -RingCount; R <= RingCount; ++R)
		{
			const int32 Distance = CellDistance(Q, R);
			if (Distance <= RingCount)
			{
				CellRings.Add(FIntPoint(Q, R), RingCount - Distance);
			}
		}
	}
}

bool ADDHexArenaBuilder::IsLayoutValid() const
{
	return FMath::IsFinite(HexRadius) && HexRadius >= 1.f;
}

void ADDHexArenaBuilder::ClearGeneratedPlatforms()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->WorldType != EWorldType::Editor) return;
	const FScopedTransaction Transaction(NSLOCTEXT("DDHexArena", "Clear", "Clear hex arena platforms"));
	Modify();
	ClearOwnedPlatforms();
	MarkPackageDirty();
#endif
}

void ADDHexArenaBuilder::GeneratePlatforms()
{
#if WITH_EDITOR
	if (!GetWorld() || GetWorld()->WorldType != EWorldType::Editor) return;
	if (!PlatformClass || PlatformClass->HasAnyClassFlags(CLASS_Abstract)
		|| (!HexMesh && PlatformClass == ADDArenaZone::StaticClass())
		|| RingCount < 0 || RingCount > 20 || !IsLayoutValid()
		|| !FMath::IsFinite(Gap) || Gap < 0.f || PlatformScale.ContainsNaN()
		|| PlatformScale.GetMin() <= 0.f || !FMath::IsFinite(MeshYawOffset))
	{
		UE_LOG(LogDDHexArena, Warning, TEXT("Choose a hex mesh (or hex ArenaZone BP), valid positive scale/radius and 0-20 rings. Existing tiles were kept."));
		return;
	}
	TMap<FIntPoint, int32> CellRings;
	BuildLayout(CellRings);
	const FScopedTransaction Transaction(NSLOCTEXT("DDHexArena", "Generate", "Generate arena platforms"));
	Modify();
	ClearOwnedPlatforms();
	for (const TPair<FIntPoint, int32>& Cell : CellRings)
	{
		const FTransform TileTransform(
			GetActorQuat() * FRotator(0.f, MeshYawOffset, 0.f).Quaternion(),
			GetActorTransform().TransformPosition(GetCellOffset(Cell.Key.X, Cell.Key.Y)),
			GetActorScale3D() * PlatformScale);
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.OverrideLevel = GetLevel();
		Params.ObjectFlags |= RF_Transactional;
		Params.bDeferConstruction = true;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADDArenaZone* Zone = GetWorld()->SpawnActor<ADDArenaZone>(PlatformClass, TileTransform, Params);
		if (!Zone) continue;
		Zone->RingIndex = Cell.Value;
		Zone->FinishSpawning(TileTransform);
		Zone->Modify();
		Zone->RingIndex = Cell.Value;
		if (HexMesh) Zone->PlatformMesh->SetStaticMesh(HexMesh);
		Zone->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		Zone->SetActorLabel(FString::Printf(TEXT("Hex_%d_%d_Ring%d"), Cell.Key.X, Cell.Key.Y, Zone->RingIndex));
		Zone->MarkPackageDirty();
		GeneratedPlatforms.Add(Zone);
	}
	MarkPackageDirty();
	UE_LOG(LogDDHexArena, Display, TEXT("%s generated %d arena platforms. Save the level."), *GetName(), GeneratedPlatforms.Num());
#endif
}
