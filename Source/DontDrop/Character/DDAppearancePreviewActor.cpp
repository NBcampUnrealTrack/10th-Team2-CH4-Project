#include "DDAppearancePreviewActor.h"
#include "DontDropCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"

ADDAppearancePreviewActor::ADDAppearancePreviewActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	CaptureComponent = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	CaptureComponent->SetupAttachment(RootComponent);
	CaptureComponent->bCaptureEveryFrame = false;
	CaptureComponent->bCaptureOnMovement = false;
	CaptureComponent->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	// 알파에 배경 여부가 남아서 UI에서 배경을 투명하게 뺄 수 있습니다.
	CaptureComponent->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	CaptureComponent->FOVAngle = 20.f;
	CaptureComponent->ShowFlags.SetAtmosphere(false);
	CaptureComponent->ShowFlags.SetFog(false);
	CaptureComponent->ShowFlags.SetSkyLighting(false);
	CaptureComponent->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
	CaptureComponent->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	CaptureComponent->PostProcessSettings.bOverride_ReflectionMethod = true;
	CaptureComponent->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;

	// 맵 조명과 상관없이 항상 같은 밝기로 보이도록 조명 채널을 따로 씁니다.
	MakeLight(TEXT("KeyLight"), FVector(400.f, -250.f, 250.f), 3.f);
	MakeLight(TEXT("FillLight"), FVector(400.f, 300.f, 0.f), 1.5f);
}

UPointLightComponent* ADDAppearancePreviewActor::MakeLight(const TCHAR* Name, const FVector& Location, float Intensity)
{
	UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(Location);
	Light->bUseInverseSquaredFalloff = false;
	Light->LightFalloffExponent = 1.f;
	Light->AttenuationRadius = 3000.f;
	Light->Intensity = Intensity;
	Light->CastShadows = false;
	Light->LightingChannels.bChannel0 = false;
	Light->LightingChannels.bChannel1 = true;
	return Light;
}

USkeletalMeshComponent* ADDAppearancePreviewActor::AddMesh(const ADontDropCharacter& Character, USkeletalMesh* Mesh)
{
	USkeletalMeshComponent* Component = NewObject<USkeletalMeshComponent>(this);
	Component->SetupAttachment(RootComponent);
	Component->SetRelativeTransform(Character.GetMesh()->GetRelativeTransform());
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCastShadow(false);
	Component->SetVisibleInSceneCaptureOnly(true);
	Component->SetLightingChannels(false, true, false);
	Component->SetForcedLOD(1);
	Component->SetSkeletalMesh(Mesh);
	Component->RegisterComponent();
	// 실제 캐릭터의 현재 자세를 그대로 따라갑니다.
	Component->SetLeaderPoseComponent(Character.GetMesh(), true);
	Meshes.Add(Component);
	return Component;
}

void ADDAppearancePreviewActor::Build(const ADontDropCharacter& Character, const TMap<FName, int32>& Overrides, UTextureRenderTarget2D* Target)
{
	for (USkeletalMeshComponent* Component : Meshes)
	{
		if (IsValid(Component)) Component->DestroyComponent();
	}
	Meshes.Reset();

	const USkeletalMeshComponent* Source = Character.GetMesh();
	if (!Source || !Source->GetSkeletalMeshAsset() || !Target) return;

	USkeletalMeshComponent* Body = AddMesh(Character, Source->GetSkeletalMeshAsset());
	for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index)
	{
		Body->SetMaterial(Index, Source->GetMaterial(Index));
	}

	const UDataTable* Table = Character.GetAppearanceTable();
	for (const auto& Entry : Character.GetAppearancePartComponents())
	{
		bool bRowVisible = true;
		TArray<USkeletalMesh*> PartMeshes;
		for (const USkeletalMeshComponent* Part : Entry.Value.Meshes)
		{
			if (!IsValid(Part)) continue;
			bRowVisible = Part->GetVisibleFlag();
			PartMeshes.Add(Part->GetSkeletalMeshAsset());
		}

		const int32* Choice = Overrides.Find(Entry.Key);
		const FCharacterAppearanceRow* Row = Choice && Table
			? Table->FindRow<FCharacterAppearanceRow>(Entry.Key, TEXT("AppearancePreview")) : nullptr;
		if (Row && Row->MeshParts.IsValidIndex(*Choice))
		{
			PartMeshes.Reset();
			PartMeshes.Add(Row->MeshParts[*Choice].SkeletalMesh.LoadSynchronous());
			for (const TSoftObjectPtr<USkeletalMesh>& Mesh : Row->MeshParts[*Choice].AdditionalMeshes)
			{
				PartMeshes.Add(Mesh.LoadSynchronous());
			}
		}

		for (USkeletalMesh* Mesh : PartMeshes)
		{
			if (!Mesh) continue;
			USkeletalMeshComponent* Part = AddMesh(Character, Mesh);
			Part->SetVisibility(bRowVisible);
			if (Character.IsArmorAppearanceRow(Entry.Key)) Character.ApplyArmorColor(*Part);
		}
	}

	// 캡슐 높이에 모자 여유를 더해 전신이 들어오게 맞춥니다.
	const float HalfHeight = Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float ViewHalfWidth = HalfHeight * 1.3f * Target->SizeX / Target->SizeY;
	const float Distance = ViewHalfWidth / FMath::Tan(FMath::DegreesToRadians(CaptureComponent->FOVAngle * 0.5f));
	CaptureComponent->SetRelativeLocationAndRotation(FVector(Distance, 0.f, HalfHeight * 0.15f), FRotator(0.f, 180.f, 0.f));
	CaptureComponent->TextureTarget = Target;
	CaptureComponent->ShowOnlyActors = { this };
}

void ADDAppearancePreviewActor::Capture()
{
	if (CaptureComponent->TextureTarget) CaptureComponent->CaptureSceneDeferred();
}
