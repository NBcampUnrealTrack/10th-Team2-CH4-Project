#include "Map/DDFallDetector.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "System/DDMatchGameMode.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Map/DDArenaZone.h"
#include "Components/StaticMeshComponent.h"

ADDFallDetector::ADDFallDetector()
{
	PrimaryActorTick.bCanEverTick = false;
}

// Called when the game starts or when spawned
void ADDFallDetector::BeginPlay()
{
	Super::BeginPlay();

	// 비복제 맵 액터도 클라이언트에 존재하므로 NetMode로 서버 실행을 구분한다.
	if (GetNetMode() == NM_Client)
	{
		return;
	}

	GetWorldTimerManager().SetTimer(
		FallCheckTimer, this, &ThisClass::CheckFallenPlayers, 0.1f, true);
}

void ADDFallDetector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(FallCheckTimer);
	Super::EndPlay(EndPlayReason);
}

void ADDFallDetector::CheckFallenPlayers()
{
	if (GetNetMode() == NM_Client)
	{
		return;
	}

	UWorld* World = GetWorld();
	ADDMatchGameMode* MatchGameMode = World ? World->GetAuthGameMode<ADDMatchGameMode>() : nullptr;
	if (!IsValid(MatchGameMode) || !MatchGameMode->IsRoundInProgress())
	{
		return;
	}

	const int32 RoundId = MatchGameMode->GetRoundId();
	// RounIdId가 바뀌면 이전 라운드에서 탈락한 플레이어 기록을 초기화한다.
	if (ObservedRoundId != RoundId)
	{
		ObservedRoundId = RoundId;
		ReportedPlayers.Reset();
	}

	// 같은 검사에서 떨어진 플레이어를 먼저 모은 뒤 요청한다.
	TArray<FBox> PlatformBounds;
	if (bDetectPlatformDistance)
	{
		for (TActorIterator<ADDArenaZone> It(World); It; ++It)
		{
			if (It->GetZoneData().State == EZoneState::Collapsed) continue;
			if (const UStaticMeshComponent* Mesh = It->FindComponentByClass<UStaticMeshComponent>())
			{
				if (Mesh->GetStaticMesh() && Mesh->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
					PlatformBounds.Add(Mesh->Bounds.GetBox());
			}
		}
	}
	TArray<TWeakObjectPtr<APlayerState>> FallenPlayers;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		if (!IsValid(Controller))
		{
			continue;
		}

		APlayerState* PlayerState = Controller->GetPlayerState<APlayerState>();
		APawn* Pawn = Controller->GetPawn();
		if (!IsValid(PlayerState) || PlayerState->IsSpectator() || !IsValid(Pawn)
			|| ReportedPlayers.Contains(TWeakObjectPtr<APlayerState>(PlayerState)))
		{
			continue;
		}

		const FVector Location = Pawn->GetActorLocation();
		if (Location.Z <= FallHeight
			|| (bDetectUpperHeight && FMath::IsFinite(UpperHeight) && Location.Z >= UpperHeight)
			|| IsTooFarFromPlatforms(Location, PlatformBounds))
		{
			FallenPlayers.Add(TWeakObjectPtr<APlayerState>(PlayerState));
		}
	}

	for (const TWeakObjectPtr<APlayerState>& PlayerState : FallenPlayers)
	{
		ReportFall(PlayerState.Get(), RoundId);
	}
}

bool ADDFallDetector::IsTooFarFromPlatforms(const FVector& Location, const TArray<FBox>& PlatformBounds) const
{
	// Without remaining platforms, retain the height-based fall rule.
	if (!bDetectPlatformDistance || PlatformBounds.IsEmpty()
		|| !FMath::IsFinite(MaxPlatformDistance) || MaxPlatformDistance <= 0.f) return false;
	const double LimitSquared = FMath::Square(static_cast<double>(MaxPlatformDistance));
	for (const FBox& Bounds : PlatformBounds)
	{
		const double DX = FMath::Max3(Bounds.Min.X - Location.X, 0.0, Location.X - Bounds.Max.X);
		const double DY = FMath::Max3(Bounds.Min.Y - Location.Y, 0.0, Location.Y - Bounds.Max.Y);
		if (DX * DX + DY * DY < LimitSquared) return false;
	}
	return true;
}

void ADDFallDetector::ReportFall(APlayerState* Target, int32 ExpectedRoundId)
{
	if (GetNetMode() == NM_Client || !IsValid(Target))
	{
		return;
	}

	UWorld* World = GetWorld();
	ADDMatchGameMode* MatchGameMode = World ? World->GetAuthGameMode<ADDMatchGameMode>() : nullptr;
	//이전 라운드 요청이면 무시
	if (!IsValid(MatchGameMode) || !MatchGameMode->IsRoundInProgress()
		|| MatchGameMode->GetRoundId() != ExpectedRoundId)
	{
		return;
	}

	if (MatchGameMode->RequestElimination(Target, EEliminationReason::Fall, ExpectedRoundId))
	{
		ReportedPlayers.Add(TWeakObjectPtr<APlayerState>(Target));
	}
}

