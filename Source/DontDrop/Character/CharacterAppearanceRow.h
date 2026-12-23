// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CharacterMeshPart.h"
#include "CharacterAppearanceRow.generated.h"

// 몸에서 따로 색을 고를 수 있는 구역. M_DD_Body의 BodyColor_* 파라미터와 짝을 이룹니다.
UENUM(BlueprintType)
enum class EDDBodyRegion : uint8
{
	Head,
	Torso,
	Arms,
	Legs,
	Count UMETA(Hidden)
};

inline constexpr int32 DDBodyRegionCount = static_cast<int32>(EDDBodyRegion::Count);

// 한 벌로 고르는 방어구 디자인
USTRUCT(BlueprintType)
struct FDDArmorDesign
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	FText DisplayName;

	// 외형 행 이름(Helmet, Chest, Legs)마다 첫 번째 메시 대신 입힐 파츠. 없는 행은 기본 메시를 그대로 씁니다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	TMap<FName, FCharacterMeshPart> Parts;
};

// 기본 캐릭터 외형
USTRUCT(BlueprintType)
struct FCharacterAppearanceRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FText DisplayName;

    // 끄면 첫 번째 메시를 고정으로 적용합니다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
    bool bCustomizable = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FCharacterMeshPart> MeshParts;

    // 갑옷 종류별 행(Armor_Light, Armor_Medium, Armor_Heavy)에서만 씁니다. 이 행은 메시를 직접 붙이지 않고 다른 행의 기본 메시를 바꿉니다.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
    TArray<FDDArmorDesign> ArmorDesigns;
};

USTRUCT(BlueprintType)
struct FCharacterAppearanceSelection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	FName RowName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Appearance")
	int32 PartIndex = 0;
};
