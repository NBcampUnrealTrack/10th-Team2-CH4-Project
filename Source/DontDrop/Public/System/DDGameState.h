#pragma once

#include "CoreMinimal.h"

#include "GameFramework/GameStateBase.h"
#include "Types/DDArenaTypes.h"
#include "Types/DDMatchTypes.h"

#include "DDGameState.generated.h"

// 로컬 C++ 구독자용 이벤트.
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMatchStateChanged, const FMatchStateData&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnShrinkStateChanged, const FShrinkStateData&);

// 경기 및 축소 상태를 UI와 다른 시스템에 제공한다.

UCLASS()
class DONTDROP_API ADDGameState : public AGameStateBase
{
	GENERATED_BODY()

  public:
	// 현재 상태 데이터 조회.
	FMatchStateData GetMatchData() const;
	FShrinkStateData GetShrinkData() const;

	// 전투 상태 갱신: 서버 전용 일반 함수
	void SetMatchData(const FMatchStateData& InMatchData);

	// 맵 상태 갱신: 서버 전용 일반 함수.
	void SetShrinkData(const FShrinkStateData& InShrinkData);

	FOnMatchStateChanged OnMatchStateChanged;
	FOnShrinkStateChanged OnShrinkStateChanged;
};
