#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Types/DDMatchTypes.h"
#include "DDMatchGameMode.generated.h"

class ADDArenaManager;
class APlayerState;

// 경기 맵의 서버 규칙 담당. 아래 일반 함수는 RPC가 아니며 서버에서 호출한다.

UCLASS()
class DONTDROP_API ADDMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADDMatchGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual TSubclassOf<APlayerController> GetPlayerControllerClassToSpawnForSeamlessTravel(APlayerController* PreviousPlayerController) override;
	virtual void Logout(AController* Exiting) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual bool CanSpectate_Implementation(APlayerController* Viewer, APlayerState* ViewTarget) override;
	void ReportPlayerReady(APlayerController* Player, APawn* ReadyPawn);
	void UpdateSpectatorView(APlayerController* Viewer, bool bNext = false);
	bool IsParticipantAlive(const APlayerState* Player) const;
	void OnArenaShrinkCompleted(const ADDArenaManager* CompletedArena, int32 RoundId);

	// 초기화된 경기장 등록. 유효하지 않거나 경기 진행 중 교체 요청이면 false.
	bool RegisterArena(ADDArenaManager* InArena);

	// 서버에서 참가자 스폰 완료 후 호출. 준비 경기장 필수 옵션이 꺼져 있으면 고정 맵 허용.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Match")
	bool RequestStartRound();

	// 현재 라운드의 생존자에 대한 탈락 요청.
	bool RequestElimination(APlayerState* Target, EEliminationReason Reason, int32 ExpectedRoundId);

	// 서버 복귀 로직. 결과 단계에서만 수락. 중복 요청은 false. true는 복귀 요청 수락.
	bool RequestReturnToLobby();
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Match|Series")
    bool RequestAdvanceResult();

	// 현재 경기와 요청의 유효성 확인.
	int32 GetRoundId() const;
	bool IsRoundInProgress() const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Match|Intro")
	bool bPlayIntro = true;
	UPROPERTY(EditDefaultsOnly, Category = "Match|Intro", meta = (ClampMin = "0.1", Units = "s"))
	float IntroTransitionDuration = 3.f;
	UPROPERTY(EditDefaultsOnly, Category = "Match|Intro", meta = (ClampMin = "0.1", Units = "s"))
	float MapIntroDuration = 5.f;
	UPROPERTY(EditDefaultsOnly, Category = "Match|Intro", meta = (ClampMin = "0.5", Units = "s"))
	float PlayerIntroDuration = 2.f;
	UPROPERTY(EditDefaultsOnly, Category = "Match|Intro")
	TSoftObjectPtr<ULevelSequence> ArenaIntroSequence;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Result", meta = (ClampMin = "0.1", Units = "s"))
	float ResultDisplayDuration = 10.f;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Result")
    float FinalResultDisplayDuration = 10.f;
    UPROPERTY(EditDefaultsOnly, Category = "Match|Scoring")
    TArray<int32> PlacementPoints = {10, 6, 3};
    UPROPERTY(EditDefaultsOnly, Category = "Match|Scoring", meta = (ClampMin = "0"))
    int32 PointsPerKill = 2;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// PIE 인원 설정 사용 여부. 임시로 일반 실행도 명단 없이 MinimumPlayers 기준 자동 시작한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Editor Test")
	bool bAutoStartInPIE = true;

	// Set to the intended PIE player count; 1 supports solo platform testing.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Editor Test", meta = (ClampMin = "1", EditCondition = "bAutoStartInPIE"))
	int32 PIETestPlayerCount = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match", meta = (ClampMin = "2"))
	int32 MinimumPlayers = 2;

	// 축소 시스템 연결 전에는 고정 플랫폼에서 경기를 시작할 수 있다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match")
	bool bRequireReadyArena = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Kill Credit", meta = (ClampMin = "0", Units = "s"))
	float KillCreditWindowSeconds = 5.f;

private:
	int32 ResolveKillCredit(APlayerState* VictimState) const;
	UPROPERTY(Transient)
	TObjectPtr<ADDArenaManager> Arena;

	FMatchStateData MatchData;
	TArray<FPlayerMatchResult> PlayerResults;
	TMap<TWeakObjectPtr<APlayerState>, int32> ParticipantIndices;
	TSet<int32> AliveParticipants;
	TMap<int32, EEliminationReason> PendingEliminations;
	FTimerHandle EliminationTimer;
	FTimerHandle ShrinkDrawTimer;
	FTimerHandle PIEStartTimer;
	FTimerHandle IntroTimer;
	void BeginIntro();
	void FinishIntro();
	FTimerHandle ReturnLobbyTimer;
	bool bReturningToLobby = false;
	TArray<FString> ExpectedParticipantKeys;
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<APawn>> ReadyPawns;
	TMap<TWeakObjectPtr<APawn>, uint8> SavedMovementModes;
	int32 GetRequiredPlayerCount() const;
	bool IsExpectedParticipant(const APlayerState* Player) const;
	bool IsPlayerReady(APlayerController* Player) const;
	void SetPawnCombatActive(APawn* Pawn, bool bActive, bool bEliminated = false);
	void EnterSpectating(APlayerController* Player);
	void UpdateAllSpectators();
	bool IsPIEAutoStartEnabled() const;
	void SetupPIEAutoStart();
	void TryPIEAutoStart();

	void BeginRound();
	void ProcessPendingEliminations();
	void EvaluateSoloResult();
	void HandleShrinkDrawTimeout();
	void FinishSoloRound(bool bDraw);
	void EvaluateTeamResult();
	void FinishRound(const FMatchResult& InResult);
	void ReturnToLobby();
	void PublishMatchState();
};
