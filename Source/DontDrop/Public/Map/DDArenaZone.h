#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Types/DDArenaTypes.h"
#include "DDArenaZone.generated.h"

UCLASS()
class DONTDROP_API ADDArenaZone : public AActor
{
	GENERATED_BODY()
	
public:	
	ADDArenaZone();

	// 배치 시 지정하는 구역 순서. 가장 바깥 구역은 0이며 안쪽으로 증가
	int32 GetRingIndex() const;

	// 현재 구역 상태와 붕괴 예정 서버 시각을 값으로 반환
	FZoneStateData GetZoneData() const;

	// 서버 전용. 서버 시각을 받아 경고 상태로 전환
	void BeginWarning(float CollapseServerTime);

	// 서버 전용. 구역 전체를 붕괴 상태로 전환=
	void CollapseZone();

	// 서버 전용. 구역을 초기 상태로 복구=
	void ResetZone();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

private:
	// 상태에 맞게 이 구역의 메시/충돌/경고 연출 적용.
	void ApplyZoneState();

};
