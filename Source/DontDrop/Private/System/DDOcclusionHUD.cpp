#include "DDOcclusionHUD.h"

#include "Character/DontDropCharacter.h"
#include "Map/DDArenaZone.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "SceneView.h"

namespace
{
    bool IsTorch(const AActor* Owner)
    {
        static const FName TorchClass(TEXT("BP_Torch_C"));
        return Owner && Owner->GetClass()->GetFName() == TorchClass;
    }

    bool IsLevelOccluder(const UPrimitiveComponent* Component)
    {
        if (!Component) return false;
        if (IsTorch(Component->GetOwner()))
        {
            return Component->IsA<UStaticMeshComponent>() || Component->IsA<USkeletalMeshComponent>();
        }
        static const FName Column(TEXT("ColumnBig_001"));
        const UStaticMeshComponent* Static = Cast<UStaticMeshComponent>(Component);
        return Static && Static->GetStaticMesh() && Static->GetStaticMesh()->GetFName() == Column;
    }

    bool IsExcluded(const UPrimitiveComponent* Component)
    {
        static const FName Exclude(TEXT("NoCameraFade"));
        return !Component || !Component->GetOwner() || Component->ComponentHasTag(Exclude)
            || Component->GetOwner()->ActorHasTag(Exclude);
    }

    bool CanCutAway(const FHitResult& Hit)
    {
        if (IsExcluded(Hit.GetComponent())) return false;
        if (IsLevelOccluder(Hit.GetComponent())) return true;
        const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Hit.GetComponent());
        const AActor* Owner = Hit.GetActor();
        if (!Mesh || !Owner || Hit.ImpactNormal.Z >= 0.65)
        {
            return false;
        }

        // Some zones carry decorations as children. Others use the decoration
        // itself as the collapsing root (e.g. BP_DDTree in Arena 5).
        if (Owner->IsA<ADDArenaZone>() && Owner->GetRootComponent() == Mesh)
        {
            const FString Asset = GetNameSafe(Mesh->GetStaticMesh());
            return Asset.StartsWith(TEXT("Free_Tree_")) || Asset.StartsWith(TEXT("Free_Rock_"))
                || Asset.StartsWith(TEXT("Free_Mushroom")) || Asset.StartsWith(TEXT("Free_Cliff_"));
        }

        // A platform edge can report a horizontal normal even on flat ground.
        const FVector Extent = Mesh->Bounds.BoxExtent;
        return Extent.Z > 0.25 * FMath::Min(Extent.X, Extent.Y);
    }
}

void UDDOcclusionModifier::CacheLevelOccluders(UWorld& World)
{
    LevelOccluders.Reset();
    for (TActorIterator<AActor> It(&World); It; ++It)
    {
        TInlineComponentArray<UMeshComponent*> Meshes(*It);
        for (UMeshComponent* Mesh : Meshes)
        {
            if (IsLevelOccluder(Mesh)) LevelOccluders.Add(Mesh);
        }
    }
}

bool UDDOcclusionModifier::ModifyCamera(float DeltaTime, FMinimalViewInfo& POV)
{
    Occluders.Reset();
    APlayerController* PC = CameraOwner->GetOwningPlayerController();
    const AHUD* HUD = PC ? PC->GetHUD() : nullptr;
    ADontDropCharacter* Pawn = Cast<ADontDropCharacter>(CameraOwner->GetViewTarget());
    const USpringArmComponent* Arm = Pawn ? Pawn->GetCameraBoom() : nullptr;
    if (!Arm || !IsValid(HUD) || !HUD->bShowHUD || HUD->bShowDebugInfo
        || POV.ProjectionMode != ECameraProjectionMode::Perspective)
    {
        RadiusScale = 0.f;
        Subject.Reset();
        return false;
    }

    const FVector Start = Arm->GetComponentLocation() + Arm->TargetOffset;
    const FVector End = Arm->GetUnfixedCameraPosition();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(DDCameraOcclusion), false, Pawn);
    const FCollisionShape Probe = FCollisionShape::MakeSphere(Arm->ProbeSize);
    FVector Resolved = End;
    // Repeat the original spring arm sweep, skipping only accepted components.
    // A blocking floor behind a wall must still shorten the arm.
    for (int32 Index = 0; Arm->IsCollisionFixApplied() && Index < 16; ++Index)
    {
        FHitResult Hit;
        if (!Pawn->GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity,
            Arm->ProbeChannel, Probe, Query))
        {
            break;
        }
        if (!Hit.GetComponent() || Index == 15)
        {
            Occluders.Reset();
            return false;
        }
        if (Cast<APawn>(Hit.GetActor()))
        {
            Query.AddIgnoredActor(Hit.GetActor());
            continue;
        }
        if (!CanCutAway(Hit))
        {
            Resolved = Hit.Location;
            break;
        }
        Query.AddIgnoredComponent(Hit.GetComponent());
        Occluders.Add(Hit.GetComponent());
    }

    // Keep the camera component offset and camera shakes intact.
    if (Arm->IsCollisionFixApplied())
    {
        POV.Location += Resolved - Arm->GetSocketLocation(USpringArmComponent::SocketName);
    }

    // Flames and non-blocking columns can cover the pawn without retracting the arm.
    // Check their current bounds only up to the final camera position.
    const FVector Focus = Pawn->GetActorLocation();
    const FVector Ray = POV.Location - Focus;
    for (const TWeakObjectPtr<UPrimitiveComponent>& WeakMesh : LevelOccluders)
    {
        UPrimitiveComponent* Mesh = WeakMesh.Get();
        if (IsExcluded(Mesh) || !Mesh->IsRegistered() || !Mesh->IsVisible() || Mesh->GetOwner()->IsHidden())
        {
            continue;
        }
        const FBox Box = Mesh->Bounds.GetBox().ExpandBy(Arm->ProbeSize);
        if (FMath::LineBoxIntersection(Box, Focus, POV.Location, Ray))
        {
            Occluders.AddUnique(Mesh);
        }
    }
    // Hide the flame and brazier together, leaving the point light intact.
    const int32 HitCount = Occluders.Num();
    for (int32 Index = 0; Index < HitCount; ++Index)
    {
        AActor* Owner = Occluders[Index]->GetOwner();
        if (!IsTorch(Owner)) continue;
        TInlineComponentArray<UMeshComponent*> Parts(Owner);
        for (UMeshComponent* Part : Parts)
        {
            if (IsLevelOccluder(Part) && !IsExcluded(Part)) Occluders.AddUnique(Part);
        }
    }
    if (Occluders.IsEmpty())
    {
        Subject.Reset();
        RadiusScale = 0.f;
        return false;
    }
    RadiusScale = FMath::FInterpTo(Subject.Get() == Pawn ? RadiusScale : 0.55f, 1.f, DeltaTime, 18.f);
    Subject = Pawn;
    return false;
}

void ADDOcclusionHUD::BeginPlay()
{
    Super::BeginPlay();
    if (PlayerOwner && PlayerOwner->IsLocalPlayerController() && PlayerOwner->PlayerCameraManager)
    {
        Modifier = Cast<UDDOcclusionModifier>(PlayerOwner->PlayerCameraManager->AddNewCameraModifier(
            UDDOcclusionModifier::StaticClass()));
        if (Modifier) Modifier->CacheLevelOccluders(*GetWorld());
    }
}

void ADDOcclusionHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Modifier && PlayerOwner && IsValid(PlayerOwner->PlayerCameraManager))
    {
        PlayerOwner->PlayerCameraManager->RemoveCameraModifier(Modifier);
    }
    Super::EndPlay(Reason);
}

void ADDOcclusionHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Modifier || !PlayerOwner || !PlayerOwner->PlayerCameraManager
        || Modifier->Occluders.IsEmpty() || !Modifier->Subject.IsValid()
        || Modifier->Subject.Get() != PlayerOwner->GetViewTarget() || !Canvas || !Canvas->SceneView)
    {
        return;
    }

    const FVector Projected = Canvas->Project(Modifier->Subject->GetActorLocation());
    if (Projected.Z <= 0 || Canvas->SizeY <= 0 || Canvas->SizeX <= 0)
    {
        return;
    }
    const FVector2D Center(Projected.X, Projected.Y);
    const double Diameter = Canvas->SizeY * 0.52;
    if (!Capture)
    {
        Target = NewObject<UTextureRenderTarget2D>(this);
        // RGB-only linear target keeps the feather independent of scene alpha.
        Target->InitCustomFormat(640, 640, PF_FloatR11G11B10, true);
        Capture = NewObject<USceneCaptureComponent2D>(this);
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        Capture->CaptureSource = ESceneCaptureSource::SCS_FinalToneCurveHDR;
        Capture->TextureTarget = Target;
        Capture->bUseCustomProjectionMatrix = true;
        Capture->RegisterComponent();
    }

    const FMinimalViewInfo& POV = PlayerOwner->PlayerCameraManager->GetCameraCacheView();
    Capture->SetCameraView(POV);
    const FSceneView& View = *Canvas->SceneView;
    // Inherit the resolved lighting and color grade, including post-process volumes.
    // UE 5.6 uses the first view in the family for this feature.
    const bool bInherit = View.Family && !View.Family->Views.IsEmpty() && View.Family->Views[0] == &View;
    Capture->bInheritMainViewCameraPostProcessSettings = bInherit;
    FPostProcessSettings& Settings = Capture->PostProcessSettings;
    Settings = bInherit ? FPostProcessSettings() : POV.PostProcessSettings;
    Capture->PostProcessBlendWeight = 1.f;
    // The smaller image would otherwise meter its own brightness. With the
    // project's default lens attenuation, manual EV0 has unit exposure.
    const float Exposure = View.GetLastEyeAdaptationExposure();
    if (Exposure > 0.f && FMath::IsFinite(Exposure))
    {
        Settings.bOverride_AutoExposureMethod = true;
        Settings.AutoExposureMethod = AEM_Manual;
        Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
        Settings.AutoExposureApplyPhysicalCameraExposure = false;
        Settings.bOverride_AutoExposureBiasCurve = true;
        Settings.AutoExposureBiasCurve = nullptr;
        Settings.bOverride_AutoExposureBias = true;
        Settings.AutoExposureBias = FMath::Log2(Exposure);
    }
    // The crop covers the center of the viewport, not its darkened corners.
    Settings.bOverride_VignetteIntensity = true;
    Settings.VignetteIntensity = 0.f;
    Capture->HiddenComponents = Modifier->Occluders;

    // Crop the actual player projection to a square centered on the pawn.
    FMatrix Crop = FMatrix::Identity;
    Crop.M[0][0] = Canvas->SizeX / Diameter;
    Crop.M[1][1] = Canvas->SizeY / Diameter;
    Crop.M[3][0] = (Canvas->SizeX - 2.0 * Center.X) / Diameter;
    Crop.M[3][1] = (2.0 * Center.Y - Canvas->SizeY) / Diameter;
    // The renderer saves GetProjectionNoAAMatrix() on its own view copy.
    // On the HUD's game-thread view that cache can still be the identity.
    const FMatrix Projection = Canvas->SceneView->ViewMatrices.ComputeProjectionNoAAMatrix();
    if (!ensureMsgf(Projection.M[3][3] == 0.0 && Projection.M[2][3] > 0.0,
        TEXT("Camera cutaway requires a perspective projection")))
    {
        return;
    }
    Capture->CustomProjectionMatrix = Projection * Crop;
    {
        TGuardValue<const FSceneViewFamily*> FamilyGuard(Capture->MainViewFamily, View.Family);
        Capture->CaptureScene();
    }

    constexpr int32 Segments = 96;
    const double Radius = 0.5 * Modifier->RadiusScale;
    const double Feather = FMath::Clamp(Canvas->SizeY * 0.018, 8.0, 32.0) / Diameter;
    const FVector2D UVCenter(0.5, 0.5);
    FCanvasTriangleItem Disc(FCanvasUVTri{}, Target->GetResource());
    Disc.BlendMode = SE_BLEND_Translucent;
    Disc.TriangleList.Reset(13 * Segments);

    auto AddTriangle = [&](FVector2D A, FVector2D B, FVector2D C, float AlphaA, float AlphaB,
        float AlphaC, FVector2D Offset)
    {
        FCanvasUVTri& Tri = Disc.TriangleList.AddDefaulted_GetRef();
        Tri.V0_Pos = Center + A * Diameter;
        Tri.V1_Pos = Center + B * Diameter;
        Tri.V2_Pos = Center + C * Diameter;
        Tri.V0_UV = UVCenter + A + Offset;
        Tri.V1_UV = UVCenter + B + Offset;
        Tri.V2_UV = UVCenter + C + Offset;
        Tri.V0_Color = FLinearColor(1, 1, 1, AlphaA);
        Tri.V1_Color = FLinearColor(1, 1, 1, AlphaB);
        Tri.V2_Color = FLinearColor(1, 1, 1, AlphaC);
    };

    FVector2D Prev(1, 0);
    for (int32 Index = 1; Index <= Segments; ++Index)
    {
        const double Angle = UE_TWO_PI * Index / Segments;
        const FVector2D Next(FMath::Cos(Angle), FMath::Sin(Angle));
        const FVector2D A = Prev * (Radius - Feather);
        const FVector2D B = Next * (Radius - Feather);
        const FVector2D C = Prev * Radius;
        const FVector2D D = Next * Radius;
        AddTriangle(FVector2D::ZeroVector, A, B, 1, 1, 1, FVector2D::ZeroVector);
        AddTriangle(A, C, B, 1, 0, 1, FVector2D::ZeroVector);
        AddTriangle(B, C, D, 1, 0, 0, FVector2D::ZeroVector);

        // Sample two neighboring texels only in the rim. Both contributions
        // vanish at either end so the center stays sharp and the outside clear.
        const FVector2D MidA = (A + C) * 0.5;
        const FVector2D MidB = (B + D) * 0.5;
        for (double Sign : {-1.0, 1.0})
        {
            const FVector2D Offset = (Prev + Next) * (Sign / Diameter);
            AddTriangle(A, MidA, B, 0, 0.14f, 0, Offset);
            AddTriangle(B, MidA, MidB, 0, 0.14f, 0.14f, Offset);
            AddTriangle(MidA, C, MidB, 0.14f, 0, 0.14f, Offset);
            AddTriangle(MidB, C, D, 0.14f, 0, 0, Offset);
        }
        Prev = Next;
    }
    Canvas->DrawItem(Disc);
}
