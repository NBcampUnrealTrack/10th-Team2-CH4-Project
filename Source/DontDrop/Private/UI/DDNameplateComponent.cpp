// DDNameplateComponent.cpp

#include "UI/DDNameplateComponent.h"
#include "UI/DDNameplateWidget.h"
#include "UI/DDUISettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

namespace
{
	constexpr float RefreshInterval = 0.2f;
}

UDDNameplateComponent::UDDNameplateComponent()
{
	// 화면 공간 + 위젯 크기 그대로 + 아래 가운데가 컴포넌트 위치에 오도록
	SetWidgetSpace(EWidgetSpace::Screen);
	SetDrawAtDesiredSize(true);
	SetPivot(FVector2D(0.5f, 1.f));

	// 화면 표시 전용: 충돌, 겹침 이벤트, 복제 없음
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetIsReplicatedByDefault(false);

	// 기본 높이 (캐릭터 BP에서 조정)
	SetRelativeLocation(FVector(0.f, 0.f, 110.f));
}

void UDDNameplateComponent::BeginPlay()
{
	// 위젯 클래스를 따로 지정하지 않았으면 DD UI 설정에서 가져온다 (위젯 생성 전에 정해야 함)
	if (!GetWidgetClass())
	{
		const UDDUISettings* Settings = GetDefault<UDDUISettings>();
		if (UClass* NameplateClass = Settings->NameplateWidgetClass.LoadSynchronous())
		{
			SetWidgetClass(NameplateClass);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[DDNameplateComponent] Nameplate Widget Class not set in DD UI settings"));
		}
	}

	Super::BeginPlay();

	// 데디케이티드 서버에는 화면이 없다
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetVisibility(false);
		return;
	}

	SetVisibility(false);   // 이름을 읽을 때까지 숨김
	RefreshNameplate();
	GetWorld()->GetTimerManager().SetTimer(RefreshTimerHandle, this, &UDDNameplateComponent::RefreshNameplate, RefreshInterval, true);
}

void UDDNameplateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

UDDNameplateWidget* UDDNameplateComponent::GetNameplateWidget() const
{
	return Cast<UDDNameplateWidget>(GetUserWidgetObject());
}

void UDDNameplateComponent::RefreshNameplate()
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	UDDNameplateWidget* Nameplate = GetNameplateWidget();
	if (!OwnerPawn || !Nameplate)
	{
		SetVisibility(false);
		return;
	}

	// 참가자 화면: 캐릭터가 PlayerState보다 먼저 올 수 있음 → 다음 확인 때 다시
	const APlayerState* PlayerState = OwnerPawn->GetPlayerState();
	if (!PlayerState)
	{
		SetVisibility(false);
		return;
	}

	// 바뀐 것만 위젯에 반영
	const FString PlayerName = PlayerState->GetPlayerName();
	if (PlayerName != ShownName)
	{
		ShownName = PlayerName;
		Nameplate->SetPlayerName(PlayerName);
	}

	const bool bIsLocal = OwnerPawn->IsLocallyControlled();
	if (!bHasShownMode || bIsLocal != bShownLocalMode)
	{
		bHasShownMode = true;
		bShownLocalMode = bIsLocal;
		Nameplate->SetLocalMode(bIsLocal);
	}

	SetVisibility(ShouldBeVisible(OwnerPawn));
}

bool UDDNameplateComponent::ShouldBeVisible(const APawn* OwnerPawn) const
{
	if (OwnerPawn->IsHidden())
	{
		return false;   // 탈락 등으로 캐릭터가 숨겨짐
	}

	if (OwnerPawn->IsLocallyControlled())
	{
		return bShowLocalMarker;   // 내 캐릭터는 거리와 상관없이 (삼각형 표시)
	}

	if (MaxVisibleDistance <= 0.f)
	{
		return true;
	}

	// 지금 내 화면의 카메라 기준 (관전 중이면 관전 카메라)
	const APlayerController* LocalController = GetWorld()->GetFirstPlayerController();
	const APlayerCameraManager* CameraManager = LocalController ? LocalController->PlayerCameraManager.Get() : nullptr;
	if (!CameraManager)
	{
		return true;
	}

	const float DistanceSquared = FVector::DistSquared(CameraManager->GetCameraLocation(), GetComponentLocation());
	return DistanceSquared <= FMath::Square(MaxVisibleDistance);
}