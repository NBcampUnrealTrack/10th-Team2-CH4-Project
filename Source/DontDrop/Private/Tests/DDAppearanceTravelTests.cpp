#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/DDAppearanceSubsystem.h"
#include "Character/DontDropCharacter.h"
#include "Character/DontDropPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "System/DDLobbyGameMode.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDAppearanceTravelTest, "DontDrop.Character.AppearanceTravel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDAppearanceTravelTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ADontDropCharacter>(nullptr, TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
	if (!TestNotNull(TEXT("Character Blueprint loads"), CharacterClass)) return false;

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	Context.OwningGameInstance = Instance;
	World->SetGameInstance(Instance);
	Instance->Init();
	World->GetWorldSettings()->DefaultGameMode = ADDLobbyGameMode::StaticClass();
	World->SetGameMode(FURL());
	World->InitializeActorsForPlay(FURL());

	auto* First = World->SpawnActor<ADontDropPlayerController>();
	auto* Second = World->SpawnActor<ADontDropPlayerController>();
	if (TestNotNull(TEXT("Player state"), First->PlayerState.Get()) && TestNotNull(TEXT("Player state"), Second->PlayerState.Get()))
	{
		First->PlayerState->SetPlayerName(TEXT("First"));
		Second->PlayerState->SetPlayerName(TEXT("Second"));

		auto* Old = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		const TArray<FColor> Colors = { FColor::Red, FColor::Green, FColor::Blue, FColor(0, 0, 0, 0) };
		FDDPaintStroke Stroke;
		Stroke.Color = FColor::Yellow;
		Stroke.Points = { FVector(0., 10., 100.), FVector(5., 10., 100.) };
		FCharacterAppearanceSelection Face;
		Face.RowName = TEXT("Face");
		Face.PartIndex = 1;
		// 직접 조종하면 해금 기록을 검사하므로 조종하기 전에 고릅니다.
		Old->ApplyAppearanceSelections({ Face });
		First->Possess(Old);
		Old->ApplyBodyColors(Colors);
		Old->ApplyBodyPaint({ Stroke });
		const auto HasFace = [](const ADontDropCharacter& Character)
		{
			return Character.GetAppearanceSelections().ContainsByPredicate([](const auto& Entry) { return Entry.RowName == TEXT("Face") && Entry.PartIndex == 1; });
		};
		TestTrue(TEXT("Face is applied"), HasFace(*Old));
		First->UnPossess();
		Old->Destroy();

		auto* New = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		First->Possess(New);
		TestTrue(TEXT("Face returns on the new character"), HasFace(*New));
		TestTrue(TEXT("Colors return on the new character"), New->GetBodyColors() == Colors);
		TestTrue(TEXT("Paint returns on the new character"), New->GetBodyPaint() == TArray<FDDPaintStroke>{ Stroke });

		auto* Other = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		Second->Possess(Other);
		TestTrue(TEXT("Another player keeps the default look"), Other->GetBodyColors().IsEmpty() && Other->GetBodyPaint().IsEmpty() && !HasFace(*Other));

		// 모두 지운 상태도 그대로 이어져야 합니다.
		New->ApplyBodyPaint({});
		First->UnPossess();
		auto* Last = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		First->Possess(Last);
		TestTrue(TEXT("Cleared paint stays cleared"), Last->GetBodyPaint().IsEmpty() && Last->GetBodyColors() == Colors);
	}

	Instance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return !HasAnyErrors();
}
#endif
