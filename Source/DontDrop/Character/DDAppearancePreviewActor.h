#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DDAppearancePreviewActor.generated.h"

class ADontDropCharacter;
class UPointLightComponent;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UTextureRenderTarget2D;

/** 커스터마이징 UI에 띄울 캐릭터를 찍는 로컬 전용 액터. 실제 캐릭터의 외형은 바꾸지 않습니다. */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class ADDAppearancePreviewActor : public AActor
{
	GENERATED_BODY()

public:
	ADDAppearancePreviewActor();

	/** 캐릭터를 복사하고, Overrides에 있는 행만 지정한 후보로 바꿔 보여줍니다. */
	void Build(const ADontDropCharacter& Character, const TMap<FName, int32>& Overrides, UTextureRenderTarget2D* Target);
	void Capture();

private:
	USkeletalMeshComponent* AddMesh(const ADontDropCharacter& Character, class USkeletalMesh* Mesh);
	UPointLightComponent* MakeLight(const TCHAR* Name, const FVector& Location, float Intensity);

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> CaptureComponent;

	UPROPERTY()
	TArray<TObjectPtr<USkeletalMeshComponent>> Meshes;
};
