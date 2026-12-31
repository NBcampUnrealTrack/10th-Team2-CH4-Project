#pragma once

#include "CoreMinimal.h"
#include "Combat/DDCombatTypes.h"
#include "GameFramework/Actor.h"
#include "DDAppearancePreviewActor.generated.h"

class ADontDropCharacter;
class UPointLightComponent;
class USceneCaptureComponent2D;
class USkeletalMeshComponent;
class UTextureRenderTarget2D;
class UMaterialInterface;
class UTexture;

/** 커스터마이징 UI에 띄울 캐릭터를 찍는 로컬 전용 액터. 실제 캐릭터의 외형은 바꾸지 않습니다. */
UCLASS(NotBlueprintable, NotPlaceable, Transient)
class ADDAppearancePreviewActor : public AActor
{
	GENERATED_BODY()

public:
	ADDAppearancePreviewActor();

	/** 캐릭터를 복사하고, Overrides에 있는 행만 지정한 후보로 바꿔 보여줍니다. bShowArmor를 끄면 투구를 포함한 방어구를 숨깁니다. */
	void Build(const ADontDropCharacter& Character, const TMap<FName, int32>& Overrides, EDDArmorType ArmorType, bool bShowArmor, UTextureRenderTarget2D* Target);
	void SetBodyColors(const TArray<FColor>& Colors, UTexture* Paint);
	/** 캐릭터를 좌우로 돌립니다. */
	void Rotate(float Degrees);
	/** 화면 가로 절반이 캐릭터 위치에서 몇 cm인지 돌려줍니다. */
	float GetViewHalfWidth() const { return ViewHalfWidth; }
	/** 화면 각 픽셀에 보이는 몸 표면의 위치를 읽습니다. 값은 위치 텍스처의 0~1 값이고, 몸이 없는 픽셀은 알파가 1입니다. */
	bool ReadBodyPositions(UMaterialInterface* PickMaterial, TArray<FLinearColor>& OutPixels, FIntPoint& OutSize);
	void Capture();

private:
	USkeletalMeshComponent* AddMesh(const ADontDropCharacter& Character, class USkeletalMesh* Mesh);
	UPointLightComponent* MakeLight(const TCHAR* Name, const FVector& Location, float Intensity);

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> CaptureComponent;

	// 칠할 위치를 찾는 캡처. 화면에는 보이지 않습니다.
	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> PickCapture;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> PickTarget;
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> PickMesh;
	UPROPERTY()
	TObjectPtr<USceneComponent> MeshRoot;
	float ViewHalfWidth = 100.f;

	UPROPERTY()
	TArray<TObjectPtr<USkeletalMeshComponent>> Meshes;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> BodyMesh;
};
