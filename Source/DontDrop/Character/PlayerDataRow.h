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

	// 최대 이동속도 (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxSpeed = 500.f;

	// 이동 가속도 (높을수록 빠르게 가속)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxAcceleration = 1;

	// 지상 감속도 (입력을 놓았을 때 감속)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingDeceleration = 2000.f;

	// 지상 마찰력 (낮을수록 미끄러짐)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float GroundFriction = 1;

	// 기본 중력 가속도 (높을수록 빠르게 낙하, cm/s², 0 이상)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	float GravityAcceleration = 980.f;

	// 점프 속도 (높을수록 높게 점프)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float JumpZVelocity = 500.f;

	// 공중 조작 비율 (높을수록 공중에서 방향 전환이 쉬움)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AirControl = 0.35f;

	// 공중 감속도 (입력을 놓았을 때 수평 속도 감소)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingDecelerationFalling = 1500.f;

	// 공중 마찰력 (낮을수록 수평 속도가 오래 유지)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float FallingLateralFriction = 0;

	// 회전 속도 (높을수록 이동 방향으로 빠르게 회전, 도/초)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RotationRateYaw = 500.f;

	/*
	// 제동 마찰 배율
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float BrakingFrictionFactor = 2;
	*/

};
