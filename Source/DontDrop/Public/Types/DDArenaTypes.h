#pragma once

#include "CoreMinimal.h"
#include "DDArenaTypes.generated.h"

UENUM(BlueprintType)
enum class EZoneState : uint8
{
	Active,
	Warning,
	Collapsed
};

UENUM(BlueprintType)
enum class EShrinkPhase : uint8
{
	Idle,
	Waiting,
	Warning,
	Finished
};

// 구역 하나의 상태. 시간은 서버 시각(초), -1은 예정 없음.
USTRUCT(BlueprintType)
struct DONTDROP_API FZoneStateData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Arena")
	EZoneState State = EZoneState::Active;

	UPROPERTY(BlueprintReadOnly, Category = "Arena")
	float CollapseServerTime = -1.0f;
};

// 경기장 전체의 축소 진행 상태. 대상 구역이 없으면 INDEX_NONE.
USTRUCT(BlueprintType)
struct DONTDROP_API FShrinkStateData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Arena")
	int32 RoundId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Arena")
	EShrinkPhase Phase = EShrinkPhase::Idle;

	UPROPERTY(BlueprintReadOnly, Category = "Arena")
	int32 TargetRingIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Arena")
	float CollapseServerTime = -1.0f;
};
