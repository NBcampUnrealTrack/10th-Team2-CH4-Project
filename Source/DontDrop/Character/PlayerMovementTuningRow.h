// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PlayerMovementTuningRow.generated.h"

// 이동 계산·보정 수치
USTRUCT(BlueprintType)
struct FPlayerMovementTuningRow : public FTableRowBase
{
	GENERATED_BODY()

	// 무게당 속도 감소량
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WeightSpeedReductionFactor = 1;

	// 최대 무게의 중력 배율 (미연결)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxWeightGravityScale = 2;

	// 무게 적용 후 최소 속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinSpeed = 150;

	// 무게 계산 상한 (미연결)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxArmorWeight = 100;

	// 시점 감도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LookSensitivity = 1;

	// 기본 중력 배율 (미연결)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BaseGravityScale = 1;

	// 출발 목표 속도 (미연결)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float StartMoveSpeed = 150;

	// 가속 시간 (초)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AccelerationTime = 2;

	// 최소 가속 (0~1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", ClampMax = "1"))
	float MinAccelerationAlpha = 0.3f;
};
