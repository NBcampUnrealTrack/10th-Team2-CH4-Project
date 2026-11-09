#include "Map/DDFallDetector.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "System/DDMatchGameMode.h"

ADDFallDetector::ADDFallDetector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
}

// Called when the game starts or when spawned
void ADDFallDetector::BeginPlay()
{
	Super::BeginPlay();

	// 맵 배치 액터는 클라이언트에도 존재하므로 명시적으로 검사를 중단한다.
	if (!HasAuthority())
	{
		SetActorTickEnabled(false);
	}
}

// Called every frame
void ADDFallDetector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	CheckFallenPlayers();
}

void ADDFallDetector::CheckFallenPlayers()
{
	if (!HasAuthority())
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

		if (Pawn->GetActorLocation().Z <= FallHeight)
		{
			FallenPlayers.Add(TWeakObjectPtr<APlayerState>(PlayerState));
		}
	}

	for (const TWeakObjectPtr<APlayerState>& PlayerState : FallenPlayers)
	{
		ReportFall(PlayerState.Get(), RoundId);
	}
}

void ADDFallDetector::ReportFall(APlayerState* Target, int32 ExpectedRoundId)
{
	if (!HasAuthority() || !IsValid(Target))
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

