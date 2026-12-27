#pragma once

#include "CoreMinimal.h"
#include "Character/CharacterAppearanceRow.h"
#include "Character/DDBodyPaint.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DDAppearanceSubsystem.generated.h"

class APlayerState;

/** 플레이어 한 명이 고른 외형 전체. */
USTRUCT()
struct FDDSavedAppearance
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FCharacterAppearanceSelection> Selections;

	UPROPERTY()
	TArray<FColor> BodyColors;

	UPROPERTY()
	FDDBodyPaintData BodyPaint;
};

/**
 * 맵을 옮기면 캐릭터가 새로 만들어지므로 플레이어별 외형을 서버의 GameInstance에 보관합니다.
 * 플레이어 구분은 매치와 같은 UDDMatchTravelSubsystem::GetParticipantKey를 씁니다.
 */
UCLASS()
class UDDAppearanceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	void Save(const APlayerState* PlayerState, FDDSavedAppearance&& Appearance);
	/** 저장한 적이 없으면 nullptr입니다. */
	const FDDSavedAppearance* Find(const APlayerState* PlayerState) const;

private:
	UPROPERTY(Transient)
	TMap<FString, FDDSavedAppearance> SavedAppearances;
};
