#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Character/DontDropCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDBodyColorTest, "DontDrop.Character.BodyColor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDBodyColorTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	UClass* Class = LoadClass<ADontDropCharacter>(nullptr, TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter.BP_DontDropCharacter_C"));
	ADontDropCharacter* First = Class ? World->SpawnActor<ADontDropCharacter>(Class) : nullptr;
	ADontDropCharacter* Second = Class ? World->SpawnActor<ADontDropCharacter>(Class) : nullptr;
	if (TestNotNull(TEXT("First character spawns"), First) && TestNotNull(TEXT("Second character spawns"), Second))
	{
		const auto Param = [](const ADontDropCharacter* Character, const TCHAR* Name)
		{
			FLinearColor Value(-1.f, -1.f, -1.f, -1.f);
			const UMaterialInterface* Material = Character->GetMesh()->GetMaterial(0);
			if (Material) Material->GetVectorParameterValue(FHashedMaterialParameterInfo(Name), Value);
			return Value;
		};
		const FColor None(0, 0, 0, 0);
		TestEqual(TEXT("Body material exposes region colors, off by default"), Param(First, TEXT("BodyColor_Torso")).A, 0.f);

		First->ApplyBodyColors({ FColor::Red, FColor(10, 20, 30, 90), None, FColor::Blue });
		TestEqual(TEXT("Head"), Param(First, TEXT("BodyColor_Head")), FLinearColor(FColor::Red));
		TestEqual(TEXT("Partial alpha becomes opaque"), Param(First, TEXT("BodyColor_Torso")), FLinearColor(FColor(10, 20, 30, 255)));
		TestEqual(TEXT("Unpainted region keeps the original color"), Param(First, TEXT("BodyColor_Arms")).A, 0.f);
		TestEqual(TEXT("Legs"), Param(First, TEXT("BodyColor_Legs")), FLinearColor(FColor::Blue));
		TestEqual(TEXT("Other characters are unaffected"), Param(Second, TEXT("BodyColor_Head")).A, 0.f);

		// 미리보기는 원본의 머티리얼을 물려받으므로, 미리보기 색이 원본에 새지 않아야 합니다.
		Second->GetMesh()->SetMaterial(0, First->GetMesh()->GetMaterial(0));
		ADontDropCharacter::SetBodyMeshColors(*Second->GetMesh(), { FColor::Green, None, None, None });
		TestEqual(TEXT("Copied material changes on its own"), Param(Second, TEXT("BodyColor_Head")), FLinearColor(FColor::Green));
		TestEqual(TEXT("Source material is unchanged"), Param(First, TEXT("BodyColor_Head")), FLinearColor(FColor::Red));

		First->ApplyBodyColors({ FColor::Green });
		TestEqual(TEXT("Wrong region count is rejected"), First->GetBodyColors().Num(), DDBodyRegionCount);
		TestEqual(TEXT("Rejected request changes nothing"), Param(First, TEXT("BodyColor_Head")), FLinearColor(FColor::Red));

		First->ApplyBodyColors({ None, None, None, None });
		TestEqual(TEXT("Colors can be cleared"), Param(First, TEXT("BodyColor_Head")).A, 0.f);
	}
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return !HasAnyErrors();
}
#endif
