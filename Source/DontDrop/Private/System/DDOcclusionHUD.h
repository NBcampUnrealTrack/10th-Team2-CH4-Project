#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/HUD.h"
#include "DDOcclusionHUD.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

// Per-view camera adjustment, including when spectating a remote pawn.
UCLASS()
class UDDOcclusionModifier : public UCameraModifier
{
    GENERATED_BODY()
public:
    void CacheLevelOccluders(UWorld& World);
    virtual bool ModifyCamera(float DeltaTime, FMinimalViewInfo& POV) override;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> Occluders;
    TWeakObjectPtr<AActor> Subject;
    float RadiusScale = 0.f;

private:
    TArray<TWeakObjectPtr<UPrimitiveComponent>> LevelOccluders;
};

UCLASS()
class ADDOcclusionHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void DrawHUD() override;
private:
    UPROPERTY(Transient)
    TObjectPtr<UDDOcclusionModifier> Modifier;
    UPROPERTY(Transient)
    TObjectPtr<USceneCaptureComponent2D> Capture;
    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> Target;
};
