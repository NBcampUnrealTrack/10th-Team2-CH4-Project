// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CharacterMeshPart.h"
#include "CharacterAppearanceRow.generated.h"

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
