#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDResultWidget.generated.h"

class UPanelWidget;
class UTextBlock;
class UDDButtonWidget;
class UDDPopupFrameWidget;
class UDDResultPlayerRowWidget;
class ADDGameState;
struct FMatchStateData;

// 결과 화면 = 게임 화면 위에 덮는 투명한 층.
//   0 ~ ResultPanelDelay초 : 게임 화면 그대로 + 가운데 큰 글자 "○○ 우승!"
//   그 뒤                  : 큰 글자가 사라지고 결과 창(팝업 틀)이 등장 — 우승자, 순위, 로비 이동 카운트다운
UCLASS(Abstract)
class DONTDROP_API UDDResultWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativePreConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void BindData() override;     // 결과 표시 + 갱신 구독 + 결과 창 예약 + 카운트다운 시작
    virtual void UnbindData() override;

    // 1단계: 게임 화면 위 큰 글자
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadlineText;

    // 2단계: 결과 창 (팝업 틀 재사용. 닫기 버튼 / ESC / 바깥 클릭은 WBP 인스턴스에서 끔)
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDPopupFrameWidget> Frame;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> WinnerNameText;     // 창 안 우승자 이름
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> RankingPanel;     // 순위 줄 (VerticalBox)
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CountdownText;      // "7초 후 로비로 이동"
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UDDButtonWidget> LeaveButton;   // "메인으로" (선택)

    // WBP의 Class Defaults에서 WBP_ResultPlayerRow 지정
    UPROPERTY(EditDefaultsOnly, Category = "Result")
    TSubclassOf<UDDResultPlayerRowWidget> PlayerRowClass;

    /** 경기가 끝나고 결과 창이 뜰 때까지 (그동안은 게임 화면 + 큰 글자) */
    UPROPERTY(EditDefaultsOnly, Category = "Result", meta = (ClampMin = "0.0", Units = "s"))
    float ResultPanelDelay = 3.f;

    UPROPERTY(EditDefaultsOnly, Category = "Result", meta = (ClampMin = "0.0"))
    float RowSpacing = 8.f;

    /** 큰 글자 등장: 이 크기에서 1.0으로 (0.3초) */
    UPROPERTY(EditDefaultsOnly, Category = "Result", meta = (ClampMin = "1.0"))
    float HeadlinePunchScale = 1.6f;

private:
    void ApplyResult(const FMatchStateData& MatchData);
    void HandleMatchStateChanged(const FMatchStateData& MatchData);
    void UpdateCountdown();
    void ShowResultPanel();

    UFUNCTION()
    void HandleLeaveClicked();

    TWeakObjectPtr<ADDGameState> CachedGameState;
    FDelegateHandle MatchStateHandle;
    FTimerHandle CountdownTimerHandle;
    FTimerHandle ShowPanelTimerHandle;

    float HeadlineElapsed = 0.f;
    bool bHeadlineAnimating = false;
};