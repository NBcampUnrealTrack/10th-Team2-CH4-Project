// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PlayerMovementTuningRow.generated.h"

USTRUCT(BlueprintType)
struct FPlayerMovementTuningRow : public FTableRowBase
{
	GENERATED_BODY()

	// 무게당 속도 감소량
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WeightSpeedReductionFactor = 1.0f;

	// 무게 적용 후 최소 속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinSpeed = 150;

	// 지상 정지 상태에서 입력 시작 시 적용할 속도 (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float StartMoveSpeed = 150;

	// 가속 시간 (초)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AccelerationTime = 2;

	// 최소 가속 (0~1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", ClampMax = "1"))
	float MinAccelerationAlpha = 0.3f;

	/*
	// 최대 무게의 중력 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxWeightGravityScale = 2;

	// 무게 계산 상한
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxArmorWeight = 100;

	// 시점 감도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LookSensitivity = 1;

	// 기본 중력 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BaseGravityScale = 1;
	*/
};
