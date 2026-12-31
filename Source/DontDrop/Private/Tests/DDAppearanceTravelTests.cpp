#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/DDAppearanceSubsystem.h"
#include "Character/DontDropCharacter.h"
#include "Character/DontDropPlayerController.h"
#include "Components/SkeletalMeshComponent.h"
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
		FCharacterAppearanceSelection Armor;
		Armor.RowName = ADontDropCharacter::GetArmorDesignRowName(EDDArmorType::Medium);	// 처음 입는 갑옷은 중형입니다.
		Armor.PartIndex = 1;
		Old->ApplyAppearanceSelections({ Face, Armor });
		First->Possess(Old);
		Old->ApplyBodyColors(Colors);
		Old->ApplyBodyPaint({ Stroke });
		const auto HasFace = [](const ADontDropCharacter& Character)
		{
			return Character.GetAppearanceSelections().ContainsByPredicate([](const auto& Entry) { return Entry.RowName == TEXT("Face") && Entry.PartIndex == 1; });
		};
		TestTrue(TEXT("Face is applied"), HasFace(*Old));
		// 고른 디자인의 메시가 방어구 행마다 빠짐없이 붙어 있는지 봅니다.
		const auto HasDesign = [](const ADontDropCharacter& Character, int32 Design, TArray<FName> Rows, EDDArmorType Type = EDDArmorType::Medium)
		{
			for (const FName Row : Rows)
			{
				const FCharacterMeshPart* Part = Character.FindAppearancePart(Row, 0, Character.FindArmorDesign(Type, Design));
				const FCharacterAppearanceComponents* Worn = Character.GetAppearancePartComponents().Find(Row);
				if (!Part || !Worn || Worn->Meshes.Num() != Part->AdditionalMeshes.Num() + 1
					|| Worn->Meshes[0]->GetSkeletalMeshAsset() != Part->SkeletalMesh.LoadSynchronous()) return false;
				for (int32 Index = 0; Index < Part->AdditionalMeshes.Num(); ++Index)
				{
					if (Worn->Meshes[Index + 1]->GetSkeletalMeshAsset() != Part->AdditionalMeshes[Index].LoadSynchronous()) return false;
				}
			}
			return true;
		};
		const TArray<FName> ArmorRows = { TEXT("Helmet"), TEXT("Chest"), TEXT("Legs") };
		TestTrue(TEXT("At least two medium armor designs"), Old->GetArmorDesigns(EDDArmorType::Medium).Num() >= 2);
		TestTrue(TEXT("Light and heavy armor have designs"),
			Old->GetArmorDesigns(EDDArmorType::Light).Num() >= 1 && Old->GetArmorDesigns(EDDArmorType::Heavy).Num() >= 1);
		// 종류와 디자인이 다르면 모두 다른 메시여야 합니다.
		TSet<FString> ChestMeshes;
		int32 DesignCount = 0;
		for (const EDDArmorType Type : { EDDArmorType::Light, EDDArmorType::Medium, EDDArmorType::Heavy })
		{
			for (const FDDArmorDesign& Design : Old->GetArmorDesigns(Type))
			{
				ChestMeshes.Add(Old->FindAppearancePart(TEXT("Chest"), 0, &Design)->SkeletalMesh.ToString());
				++DesignCount;
			}
		}
		TestEqual(TEXT("Designs use different meshes"), ChestMeshes.Num(), DesignCount);
		TestTrue(TEXT("Armor design is worn"), HasDesign(*Old, 1, ArmorRows));
		First->UnPossess();
		Old->Destroy();

		auto* New = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		First->Possess(New);
		TestTrue(TEXT("Face returns on the new character"), HasFace(*New));
		TestTrue(TEXT("Armor design returns on the new character"), New->GetAppearanceSelections().ContainsByPredicate(
			[](const auto& Entry) { return Entry.RowName == ADontDropCharacter::GetArmorDesignRowName(EDDArmorType::Medium) && Entry.PartIndex == 1; }));
		TestTrue(TEXT("Colors return on the new character"), New->GetBodyColors() == Colors);
		TestTrue(TEXT("Paint returns on the new character"), New->GetBodyPaint() == TArray<FDDPaintStroke>{ Stroke });

		auto* Other = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		Second->Possess(Other);
		TestTrue(TEXT("Another player keeps the default look"), Other->GetBodyColors().IsEmpty() && Other->GetBodyPaint().IsEmpty() && !HasFace(*Other));

		// 없는 디자인은 거절하고 입던 것을 유지합니다. 모자는 방어구 디자인을 바꿔도 그대로입니다.
		Armor.PartIndex = 99;
		Other->ApplyAppearanceSelections({ Armor });
		TestTrue(TEXT("Unknown design is rejected"), Other->GetAppearanceSelections().ContainsByPredicate([](const auto& Entry)
			{ return Entry.RowName == ADontDropCharacter::GetArmorDesignRowName(EDDArmorType::Medium) && Entry.PartIndex == 99; }) == false);
		auto* Hat = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		FCharacterAppearanceSelection Fedora;
		Fedora.RowName = TEXT("Helmet");
		Fedora.PartIndex = 1;
		Armor.PartIndex = 1;
		Hat->ApplyAppearanceSelections({ Fedora, Armor });
		TestTrue(TEXT("Hat stays with another armor design"), HasDesign(*Hat, 1, { TEXT("Chest"), TEXT("Legs") }) && !HasDesign(*Hat, 1, { TEXT("Helmet") }));
		Armor.PartIndex = 0;
		Hat->ApplyAppearanceSelections({ Armor });
		TestTrue(TEXT("Default design can be chosen again"), HasDesign(*Hat, 0, ArmorRows));

		// 갑옷 종류를 바꾸면 그 종류의 디자인으로 갈아입고, 다른 종류로 고른 것은 기억합니다.
		auto* Changer = World->SpawnActor<ADontDropCharacter>(CharacterClass);
		Changer->DispatchBeginPlay();
		UArmorComponent* ChangerArmor = Changer->FindComponentByClass<UArmorComponent>();
		Armor.PartIndex = 1;
		Changer->ApplyAppearanceSelections({ Armor });
		TestTrue(TEXT("Medium armor wears the medium design"), HasDesign(*Changer, 1, ArmorRows));
		ChangerArmor->InitializeArmor(TEXT("Light"));
		TestTrue(TEXT("Light armor wears the light design"), HasDesign(*Changer, 0, ArmorRows, EDDArmorType::Light));
		ChangerArmor->InitializeArmor(TEXT("Heavy"));
		TestTrue(TEXT("Heavy armor wears the heavy design"), HasDesign(*Changer, 0, ArmorRows, EDDArmorType::Heavy));
		// 부서진 부위는 디자인을 다시 골라도 숨겨진 채로 남습니다.
		ChangerArmor->ApplyDurabilityDamage(ChangerArmor->MaxDurability - ChangerArmor->HelmetBreakThreshold);
		Changer->ApplyAppearanceSelections({ Armor });
		TestTrue(TEXT("Broken helmet stays hidden"), !Changer->GetAppearancePartComponents()[TEXT("Helmet")].Meshes[0]->GetVisibleFlag()
			&& Changer->GetAppearancePartComponents()[TEXT("Chest")].Meshes[0]->GetVisibleFlag());
		ChangerArmor->InitializeArmor(TEXT("Medium"));
		TestTrue(TEXT("Medium design is remembered"), HasDesign(*Changer, 1, ArmorRows));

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
