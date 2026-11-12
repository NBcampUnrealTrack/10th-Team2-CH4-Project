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

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FCharacterMeshPart> MeshParts;
};