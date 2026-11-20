#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDWaitingWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class ADDGameState;
struct FMatchStateData;

// 도착 대기 화면 (게임 맵에 막 도착, 모두 올 때까지).
// 게임 화면을 어둡게 덮고, 가운데 패널에 "다른 플레이어를 기다리는 중" + 큰 "3 / 4" + 안내(또는 시작 카운트다운), 아래에 팁.
UCLASS(Abstract)
class DONTDROP_API UDDWaitingWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativePreConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> Img_Dim;          // 게임 화면 덮개
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_PanelShadow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Panel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;            // "다른 플레이어를 기다리는 중"
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ArrivalText;          // "3 / 4"
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CountdownText;        // "모두 도착하면 바로 시작해요" / "3초 후 시작"
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> TipRow;          // 팁 줄 전체 (팁이 없으면 숨김)
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_TipBadge; // "TIP" 배지
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> TipText;

    /** 열릴 때 하나를 골라 보여준다. 비우면 팁 줄을 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "Waiting")
    TArray<FText> Tips;

    /** 도착 인원이 늘 때 숫자가 이 크기에서 1.0으로 줄어든다 */
    UPROPERTY(EditDefaultsOnly, Category = "Waiting", meta = (ClampMin = "1.0"))
    float ArrivalPunchScale = 1.3f;

    UPROPERTY(EditDefaultsOnly, Category = "Waiting", meta = (ClampMin = "0.01"))
    float ArrivalPunchDuration = 0.25f;

private:
    void HandleMatchStateChanged(const FMatchStateData& MatchData);
    void UpdateArrival(const FMatchStateData& MatchData);
    void UpdateCountdown();
    void PickTip();

    TWeakObjectPtr<ADDGameState> CachedGameState;
    FDelegateHandle MatchStateHandle;
    FTimerHandle CountdownTimerHandle;

    int32 LastReadyCount = INDEX_NONE;
    float PunchElapsed = 0.f;
    bool bPunching = false;
};