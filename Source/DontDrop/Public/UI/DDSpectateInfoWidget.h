#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDSpectateInfoWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UDDKeyHintWidget;

// 관전 정보 (관전 화면에 얹는 층).
//   화면 테두리(하늘) · 위 가운데 "관전 중" 배지 + 대상 이름 · Tab 안내 · 생존자 수 · 내 순위
// 이름 칸 외에는 모두 선택 — 필요한 것만 WBP에 놓는다.
UCLASS(Abstract)
class DONTDROP_API UDDSpectateInfoWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativePreConstruct() override;
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TargetNameText;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> Img_Frame;                  // 화면 가장자리 하늘 테두리
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_SpectatingBadge;    // "관전 중"
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> SpectatingText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Target;             // 대상 이름 판
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UDDKeyHintWidget> KeyHint_Switch;   // [Tab] 다음 플레이어
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Alive;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> AliveCountText;         // "3 / 8"
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_MyResult;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> MyRankText;             // "5위"

private:
    void RefreshTarget();

    FTimerHandle RefreshTimerHandle;
};