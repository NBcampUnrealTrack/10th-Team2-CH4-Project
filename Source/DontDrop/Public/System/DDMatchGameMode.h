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
	// 초기화된 경기장 등록. 유효하지 않거나 경기 진행 중 교체 요청이면 false.
	bool RegisterArena(ADDArenaManager* InArena);

	// 경기장과 참가자 준비를 검증한 뒤 시작 요청. true면 요청 수락.
	bool RequestStartRound();

	// 현재 라운드의 생존자에 대한 탈락 요청.
	bool RequestElimination(APlayerState* Target, EEliminationReason Reason, int32 ExpectedRoundId);

	// 서버 복귀 로직. 결과 단계에서만 수락. 중복 요청은 false. true는 복귀 요청 수락.
	bool RequestReturnToLobby();

	// 현재 경기와 요청의 유효성 확인.
	int32 GetRoundId() const;
	bool IsRoundInProgress() const;

private:
	void BeginRound();
	void ProcessPendingEliminations();
	void EvaluateSoloResult();
	void EvaluateTeamResult();
	void FinishRound(const FMatchResult& InResult);
	void ReturnToLobby();
	void PublishMatchState();
};
