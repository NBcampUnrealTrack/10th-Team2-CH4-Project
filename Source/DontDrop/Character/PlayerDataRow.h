// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PlayerDataRow.generated.h"

// 이동 기본 수치
USTRUCT(BlueprintType)
struct FPlayerDataRow : public FTableRowBase
{
	GENERATED_BODY()

	// 최대 속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxSpeed = 1;
	// 가속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxAcceleration = 1;
	// 감속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingDeceleration = 1;

	// 마찰력
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float GroundFriction = 1;

	// 점프 속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float JumpZVelocity = 1;

	// 공중 조작 비율
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AirControl = 1;

	// 공중 감속도
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingDecelerationFalling = 1;

	// 공중 마찰력
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float FallingLateralFriction = 0;

	// 회전 속도 (도/초)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RotationRateYaw = 500;

	// 별도 제동 마찰 사용 여부
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bUseSeparateBrakingFriction = false;

	// 별도 제동 마찰력
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingFriction = 0;

	// 제동 마찰 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingFrictionFactor = 2;

};
