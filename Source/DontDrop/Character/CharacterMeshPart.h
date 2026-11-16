// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/SkeletalMesh.h"
#include "CharacterMeshPart.generated.h"

// 캐릭터에 적용될 스켈레탈 메시
USTRUCT(BlueprintType)
struct FCharacterMeshPart
{
	GENERATED_BODY()

    // 메시를 적용할 부위 식별자
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName PartId = NAME_None;

    // 해당 부위에 적용할 스켈레탈 메시
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

    // 같은 후보를 선택할 때 함께 붙이는 메시
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<TSoftObjectPtr<USkeletalMesh>> AdditionalMeshes;

};