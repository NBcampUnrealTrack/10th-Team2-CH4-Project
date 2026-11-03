// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PlayerDataRow.generated.h"

/**
 * 
 */
USTRUCT(BlueprintType)
struct FPlayerDataRow : public FTableRowBase
{
	GENERATED_BODY()

	// 최대 속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxSpeed;
	// 가속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxAcceleration;
	// 감속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingDeceleration;
	// 무게의 따른 속도 감소 계수
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float WeightSpeedReductionFactor;
	// 마찰력
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float GroundFriction;
	// 무게에 따른 최대 중력 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxWeightGravityScale;
	// 감도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float LookSensitivity;

};
