// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PlayerMovementTuningRow.generated.h"

USTRUCT(BlueprintType)
struct FPlayerMovementTuningRow : public FTableRowBase
{
	GENERATED_BODY()

	// 무게 1당 최대 이동속도 감소량
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WeightSpeedReductionFactor = 1.0f;

	// 방어구 무게 1당 최대 가속도 감소량 (0 이상)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float WeightAccelerationReductionFactor = 1.0f;

	// 무게 1당 지상 감속도 감소량 (0이면 감소 없음, 0 이상)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float WeightGroundBrakingReductionFactor = 0.f;

	// 무게 1당 공중 감속도 감소량 (0이면 감소 없음, 0 이상)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float WeightFallingBrakingReductionFactor = 0.f;

	// 무게 1당 지상 마찰력 감소량 (0이면 감소 없음, 0 이상)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float WeightGroundFrictionReductionFactor = 0.f;

	// 무게 1당 공중 마찰력 감소량 (0이면 감소 없음, 0 이상)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float WeightFallingFrictionReductionFactor = 0.f;

	// 무게 1당 중력 배율 증가량 (0이면 증가 없음, 0 이상)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float WeightGravityIncreaseFactor = 0.f;

	// 가드 중 이동속도 비율 (0~1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float BlockMoveSpeedMultiplier = 0.1f;

	// 가드 중 가속도 비율 (0~1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
	float BlockAccelerationMultiplier = 0.1f;

	// 무게로 속도가 줄어도 유지할 최소 이동속도 (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinSpeed = 150;

	// 지상 정지 상태에서 입력 시작 시 바로 적용할 속도 (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float StartMoveSpeed = 150;

	// 입력 강도가 최대가 될 때까지 걸리는 시간 (초, 0이면 즉시 최대)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AccelerationTime = 2;

	// 출발 입력 강도의 최소 비율 (제곱해서 적용, 0~1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0", ClampMax = "1"))
	float MinAccelerationAlpha = 0.3f;

	/*
	// 무게 계산 상한
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxArmorWeight = 100;

	// 시점 감도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LookSensitivity = 1;

	*/
};
