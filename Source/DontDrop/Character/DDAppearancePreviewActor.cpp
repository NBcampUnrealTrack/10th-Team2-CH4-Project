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

	PickCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("PickCapture"));
	PickCapture->SetupAttachment(CaptureComponent);
	PickCapture->bCaptureEveryFrame = false;
	PickCapture->bCaptureOnMovement = false;
	PickCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	PickCapture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	PickCapture->FOVAngle = CaptureComponent->FOVAngle;
	PickCapture->ShowFlags.SetAtmosphere(false);
	PickCapture->ShowFlags.SetFog(false);
	PickCapture->ShowFlags.SetLighting(false);
	PickCapture->ShowFlags.SetPostProcessing(false);
	PickCapture->ShowFlags.SetAntiAliasing(false);

	MeshRoot = CreateDefaultSubobject<USceneComponent>(TEXT("MeshRoot"));
	MeshRoot->SetupAttachment(RootComponent);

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
	Component->SetupAttachment(MeshRoot);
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

void ADDAppearancePreviewActor::Build(const ADontDropCharacter& Character, const TMap<FName, int32>& Overrides, EDDArmorType ArmorType, bool bShowArmor, UTextureRenderTarget2D* Target)
{
	for (USkeletalMeshComponent* Component : Meshes)
	{
		if (IsValid(Component)) Component->DestroyComponent();
	}
	Meshes.Reset();
	BodyMesh = nullptr;
	PickMesh = nullptr;

	const USkeletalMeshComponent* Source = Character.GetMesh();
	if (!Source || !Source->GetSkeletalMeshAsset() || !Target) return;

	BodyMesh = AddMesh(Character, Source->GetSkeletalMeshAsset());
	for (int32 Index = 0; Index < Source->GetNumMaterials(); ++Index)
	{
		BodyMesh->SetMaterial(Index, Source->GetMaterial(Index));
	}

	const FDDArmorDesign* ArmorDesign = Character.FindArmorDesign(ArmorType,
		Overrides.FindRef(ADontDropCharacter::GetArmorDesignRowName(ArmorType)));
	for (const auto& Entry : Character.GetAppearancePartComponents())
	{
		if (!bShowArmor && Character.IsArmorAppearanceRow(Entry.Key)) continue;
		bool bRowVisible = true;
		TArray<USkeletalMesh*> PartMeshes;
		for (const USkeletalMeshComponent* Part : Entry.Value.Meshes)
		{
			if (!IsValid(Part)) continue;
			// 방어구는 부서졌거나 벗은 상태에서도 고르는 디자인을 볼 수 있게 합니다.
			bRowVisible = Character.IsArmorAppearanceRow(Entry.Key) || Part->GetVisibleFlag();
			PartMeshes.Add(Part->GetSkeletalMeshAsset());
		}

		const int32* Choice = Overrides.Find(Entry.Key);
		const FCharacterMeshPart* ChosenPart = Choice || Character.IsArmorAppearanceRow(Entry.Key)
			? Character.FindAppearancePart(Entry.Key, Choice ? *Choice : 0, ArmorDesign) : nullptr;
		if (ChosenPart)
		{
			PartMeshes.Reset();
			PartMeshes.Add(ChosenPart->SkeletalMesh.LoadSynchronous());
			for (const TSoftObjectPtr<USkeletalMesh>& Mesh : ChosenPart->AdditionalMeshes)
			{
				PartMeshes.Add(Mesh.LoadSynchronous());
			}
		}

		for (USkeletalMesh* Mesh : PartMeshes)
		{
			if (!Mesh) continue;
			USkeletalMeshComponent* Part = AddMesh(Character, Mesh);
			Part->SetVisibility(bRowVisible);
			if (Character.IsArmorAppearanceRow(Entry.Key)) Character.ApplyArmorColor(*Part, ArmorType);
		}
	}

	// 캡슐 높이에 모자 여유를 더해 전신이 들어오게 맞춥니다.
	const float HalfHeight = Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	ViewHalfWidth = HalfHeight * 1.3f * Target->SizeX / Target->SizeY;
	const float Distance = ViewHalfWidth / FMath::Tan(FMath::DegreesToRadians(CaptureComponent->FOVAngle * 0.5f));
	CaptureComponent->SetRelativeLocationAndRotation(FVector(Distance, 0.f, HalfHeight * 0.15f), FRotator(0.f, 180.f, 0.f));
	CaptureComponent->TextureTarget = Target;
	CaptureComponent->ShowOnlyComponents.Reset();
	for (USkeletalMeshComponent* Component : Meshes) CaptureComponent->ShowOnlyComponents.Add(Component);
}

void ADDAppearancePreviewActor::SetBodyColors(const TArray<FColor>& Colors, UTexture* Paint)
{
	if (IsValid(BodyMesh)) ADontDropCharacter::SetBodyMeshColors(*BodyMesh, Colors, Paint);
}

void ADDAppearancePreviewActor::Rotate(float Degrees)
{
	MeshRoot->AddLocalRotation(FRotator(0.f, Degrees, 0.f));
}

bool ADDAppearancePreviewActor::ReadBodyPositions(UMaterialInterface* PickMaterial, TArray<FLinearColor>& OutPixels, FIntPoint& OutSize)
{
	const UTextureRenderTarget2D* View = CaptureComponent->TextureTarget;
	if (!PickMaterial || !View || !IsValid(BodyMesh)) return false;

	if (!PickTarget)
	{
		PickTarget = NewObject<UTextureRenderTarget2D>(this);
		PickTarget->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
		PickTarget->InitCustomFormat(View->SizeX / 2, View->SizeY / 2, PF_FloatRGBA, true);
		PickTarget->UpdateResourceImmediate(true);
	}
	if (!IsValid(PickMesh))
	{
		const auto* Character = Cast<ADontDropCharacter>(BodyMesh->LeaderPoseComponent.IsValid()
			? BodyMesh->LeaderPoseComponent->GetOwner() : nullptr);
		if (!Character) return false;
		PickMesh = AddMesh(*Character, BodyMesh->GetSkeletalMeshAsset());
		for (int32 Index = 0; Index < PickMesh->GetNumMaterials(); ++Index) PickMesh->SetMaterial(Index, PickMaterial);
	}

	// 셰이더가 준비되기 전에 읽으면 첫 획의 위치가 틀어집니다.
	PickMaterial->EnsureIsComplete();
	PickCapture->TextureTarget = PickTarget;
	PickCapture->ShowOnlyComponents.Reset();
	PickCapture->ShowOnlyComponents.Add(PickMesh);
	PickCapture->CaptureScene();

	FTextureRenderTargetResource* Resource = PickTarget->GameThread_GetRenderTargetResource();
	OutSize = FIntPoint(PickTarget->SizeX, PickTarget->SizeY);
	return Resource && Resource->ReadLinearColorPixels(OutPixels) && OutPixels.Num() == OutSize.X * OutSize.Y;
}

void ADDAppearancePreviewActor::Capture()
{
	if (CaptureComponent->TextureTarget) CaptureComponent->CaptureSceneDeferred();
}
