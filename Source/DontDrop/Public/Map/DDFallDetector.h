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

public:	
	virtual void Tick(float DeltaTime) override;

private:
	// 생존자의 낙하 기준 통과 여부를 검사
	void CheckFallenPlayers();

	// 낙하 사유와 감지한 라운드 ID를 전달한다.
	void ReportFall(APlayerState* Target, int32 ExpectedRoundId);

};
