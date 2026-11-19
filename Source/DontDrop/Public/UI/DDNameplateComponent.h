// DDNameplateComponent.h
// 캐릭터 머리 위 이름표 컴포넌트. 캐릭터 BP에 추가하고 높이(Z)만 맞추면 된다.
//
// - 화면 공간(Screen Space): 항상 카메라를 보고, 거리와 상관없이 같은 크기
// - 이름: 캐릭터의 PlayerState에서 읽음 (로비 / 게임 맵 공통). 복제 전이면 다시 시도
// - 내 캐릭터: 이름 대신 노란 삼각형
// - 숨김: 캐릭터가 숨겨졌을 때, 너무 멀 때
// - 복제하지 않음: 각 PC가 자기 화면에서만 만든다
// - 이름표 WBP는 Project Settings > DD UI > Nameplate Widget Class에서 가져온다 (캐릭터 쪽 설정 불필요)

#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "DDNameplateComponent.generated.h"

class UDDNameplateWidget;

UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent, DisplayName = "DD Nameplate"))
class DONTDROP_API UDDNameplateComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UDDNameplateComponent();

	/** 이 거리(cm)보다 멀면 숨김. 0이면 항상 표시 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DD|Nameplate", meta = (ClampMin = "0", Units = "cm"))
	float MaxVisibleDistance = 3000.f;

	/** 내 캐릭터 위에 노란 삼각형 표시 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DD|Nameplate")
	bool bShowLocalMarker = true;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** 이름, 내 캐릭터 여부, 숨김을 확인 (0.2초마다) */
	void RefreshNameplate();

	UDDNameplateWidget* GetNameplateWidget() const;
	bool ShouldBeVisible(const APawn* OwnerPawn) const;

	FTimerHandle RefreshTimerHandle;
	FString ShownName;
	bool bShownLocalMode = false;
	bool bHasShownMode = false;
};