#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DDFallDetector.generated.h"

class APlayerState;

UCLASS()
class DONTDROP_API ADDFallDetector : public AActor
{
	GENERATED_BODY()
	
public:	
	ADDFallDetector();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 월드 좌표 기준 낙하 높이. Pawn의 중심 Z가 이 값 이하이면 탈락 요청.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Fall", meta = (Units = "cm"))
	float FallHeight = -500.0f; 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Fall")
	bool bDetectUpperHeight = true;
	// Absolute world-space Z of the pawn center, matching FallHeight's coordinate system.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Fall", meta = (Units = "cm", EditCondition = "bDetectUpperHeight"))
	float UpperHeight = 10000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Fall")
	bool bDetectPlatformDistance = true;
	// Horizontal distance from pawn center to the nearest remaining platform bounds.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Fall", meta = (ClampMin = "1", Units = "cm", EditCondition = "bDetectPlatformDistance"))
	float MaxPlatformDistance = 1000.f;

private:
	bool IsTooFarFromPlatforms(const FVector& Location, const TArray<FBox>& PlatformBounds) const;
	FTimerHandle FallCheckTimer;

	// 서버에서 플레이어의 낙하를 검사. 생존 여부의 최종 검증은 GameMode 담당.
	void CheckFallenPlayers();

	// 낙하 사유와 감지한 라운드 ID를 전달한다.
	void ReportFall(APlayerState* Target, int32 ExpectedRoundId);

	int32 ObservedRoundId = INDEX_NONE;

	// GameMode가 수락한 요청만 기록하며, 새 라운드에서 초기화한다.
	TSet<TWeakObjectPtr<APlayerState>> ReportedPlayers;

};
