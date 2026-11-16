#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Map/DDHexArenaBuilder.h"
#include "Map/DDSquareHexArenaBuilder.h"
#include "Map/DDArenaZone.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDHexArenaTest, "DontDrop.Arena.HexPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDDHexArenaTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Editor, false);
	GEngine->CreateNewWorldContext(EWorldType::Editor).SetCurrentWorld(World);
	ADDHexArenaBuilder* Builder = World->SpawnActor<ADDHexArenaBuilder>();
	ADDArenaZone* HandPlaced = World->SpawnActor<ADDArenaZone>();
	// Fixture mesh only: test actor placement independently from the user's hex asset.
	Builder->HexMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Builder->RingCount = 1;
	Builder->SetActorLocation(FVector(500, 700, 200));
	Builder->GeneratePlatforms();
	int32 Count = 0, Outer = 0, Center = 0;
	for (TActorIterator<ADDArenaZone> It(World); It; ++It)
	{
		if (It->GetOwner() != Builder) continue;
		++Count;
		if (It->GetRingIndex() == 0)
		{
			++Outer;
			TestTrue(TEXT("Six neighbors touch at the expected center spacing"),
				FMath::IsNearlyEqual(FVector::Distance(It->GetActorLocation(), Builder->GetActorLocation()), FMath::Sqrt(3.f) * 100.f, .01f));
		}
		else if (It->GetRingIndex() == 1)
		{
			++Center;
			TestTrue(TEXT("Last surviving ring is at the builder center"), It->GetActorLocation().Equals(Builder->GetActorLocation(), .01f));
		}
	}
	TestEqual(TEXT("One ring generates seven platforms"), Count, 7);
	TestEqual(TEXT("Outer ring collapses first"), Outer, 6);
	TestEqual(TEXT("One center platform"), Center, 1);
	TestTrue(TEXT("Gap is measured between edges"), FMath::IsNearlyEqual(
		ADDHexArenaBuilder::CellLocation(1, 0, 100.f, 10.f).Size(), FMath::Sqrt(3.f) * 100.f + 10.f, .01f));
	Builder->RingCount = 2;
	Builder->GeneratePlatforms();
	Count = 0;
	for (TActorIterator<ADDArenaZone> It(World); It; ++It) if (It->GetOwner() == Builder) ++Count;
	TestEqual(TEXT("Regeneration replaces old tiles instead of accumulating"), Count, 19);
	Builder->ClearGeneratedPlatforms();
	Count = 0;
	for (TActorIterator<ADDArenaZone> It(World); It; ++It) if (It->GetOwner() == Builder) ++Count;
	TestEqual(TEXT("Clear removes generated platforms"), Count, 0);
	TestTrue(TEXT("Hand-placed platform survives regeneration and clear"), IsValid(HandPlaced));
	ADDSquareHexArenaBuilder* Square = World->SpawnActor<ADDSquareHexArenaBuilder>();
	Square->RingCount = 2;
	Square->GeneratePlatforms();
	TMap<int32, int32> Rows;
	Count = 0;
	for (TActorIterator<ADDArenaZone> It(World); It; ++It)
	{
		if (It->GetOwner() != Square) continue;
		++Count;
		const FVector Position = It->GetActorLocation();
		const int32 Row = FMath::RoundToInt(Position.Y / 100.f);
		++Rows.FindOrAdd(Row);
		TestTrue(TEXT("Square platforms retain grid row spacing"), FMath::IsNearlyEqual(Position.Y, Row * 100., .01));
	}
	TestEqual(TEXT("Square hex silhouette contains nineteen platforms"), Count, 19);
	for (int32 Row = -2; Row <= 2; ++Row)
		TestEqual(TEXT("Square row widths form 3-4-5-4-3 hex silhouette"), Rows.FindRef(Row), 5 - FMath::Abs(Row));
	Square->ClearGeneratedPlatforms();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
