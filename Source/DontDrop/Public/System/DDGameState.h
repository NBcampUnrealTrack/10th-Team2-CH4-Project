#pragma once

#include "CoreMinimal.h"

#include "GameFramework/GameStateBase.h"
#include "Types/DDArenaTypes.h"
#include "Types/DDMatchTypes.h"

#include "DDGameState.generated.h"

// 로컬 C++ 구독자용 이벤트.
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMatchStateChanged, const FMatchStateData&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnShrinkStateChanged, const FShrinkStateData&);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDDMatchStateUpdated, const FMatchStateData&, Data);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDDShrinkStateUpdated, const FShrinkStateData&, Data);

// 경기 및 축소 상태를 UI와 다른 시스템에 제공한다.

UCLASS()
class DONTDROP_API ADDGameState : public AGameStateBase
{
	GENERATED_BODY()

  public:
	// 현재 상태 데이터 조회.
	UFUNCTION(BlueprintPure, Category = "Match")
	FMatchStateData GetMatchData() const;
	UFUNCTION(BlueprintPure, Category = "Arena")
	FShrinkStateData GetShrinkData() const;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// 전투 상태 갱신: 서버 전용 일반 함수
	void SetMatchData(const FMatchStateData& InMatchData);

	// 맵 상태 갱신: 서버 전용 일반 함수.
	void SetShrinkData(const FShrinkStateData& InShrinkData);

	FOnMatchStateChanged OnMatchStateChanged;
	FOnShrinkStateChanged OnShrinkStateChanged;

	// UI는 바인딩 직후 GetMatchData로 이미 수신한 상태도 읽는다.
	UPROPERTY(BlueprintAssignable, Category = "Match")
	FDDMatchStateUpdated OnMatchStateUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Arena")
	FDDShrinkStateUpdated OnShrinkStateUpdated;

private:
	UPROPERTY(ReplicatedUsing = OnRep_MatchData)
	FMatchStateData MatchData;

	UPROPERTY(ReplicatedUsing = OnRep_ShrinkData)
	FShrinkStateData ShrinkData;

	UFUNCTION()
	void OnRep_MatchData();

	UFUNCTION()
	void OnRep_ShrinkData();
};
