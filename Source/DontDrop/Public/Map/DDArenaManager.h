#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DDArenaManager.generated.h"

UCLASS()
class DONTDROP_API ADDArenaManager : public AActor
{
	GENERATED_BODY()
	
public:	
	ADDArenaManager();

	// 서버 전용. 구역 목록 수집 및 RingIndex 검증 후 초기화 완료 시 true.
	bool InitializeArena();

	// 서버 전용. 타이머 취소 및 구역 복구 후 true.
	bool ResetArena();

	// 서버 초기화 상태 조회. 클라이언트 UI는 GameState의 축소 상태를 사용
	bool IsArenaReady() const;

	//  경기 시작 서버 시각을 기준으로 축소 시
	void StartShrink(float MatchStartServerTime);

	// 서버 전용. 축소 타이머를 취소하며 이미 무너진 구역은 복구하지 않는다.
	void StopShrink();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

private:
	// RingIndex는 가장 바깥 구역이 0이며 안쪽으로 증가한다.
	void BeginRingWarning(int32 RingIndex, float CollapseServerTime);
	void CollapseRing(int32 RingIndex);
	void PublishShrinkState();

};
