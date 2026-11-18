#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDUITypes.h"
#include "DDConnectingWidget.generated.h"

class UImage;
class UTextBlock;
class UDDButtonWidget;

// 접속 대기 화면: 로딩 캡슐 + 제목(방 만들기 / 참가) + 경과 시간 + 안내 + 취소.
// 일정 시간이 지나면 안내 문구가 노랑, 취소 버튼이 코랄로 바뀐다.
UCLASS(Abstract)
class DONTDROP_API UDDConnectingWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    /** 방 만들기 / 참가 중 무엇인지. UI 서브시스템이 화면을 띄운 직후 알려준다 */
    void SetMode(EDDNameInputMode InMode);

protected:
    virtual void NativeOnInitialized() override;   // 버튼 연결
    virtual void NativePreConstruct() override;    // 글꼴, 배경
    virtual void BindData() override;              // 시간 측정 시작
    virtual void UnbindData() override;            // 타이머 정리

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> Img_Background;   // 화면 전체 바탕
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ElapsedTimeText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> CancelButton;

    // 이 시간이 지나면 취소 버튼 강조
    UPROPERTY(EditDefaultsOnly, Category = "Connecting")
    float CancelHighlightSeconds = 10.f;

private:
    void UpdateElapsedTime();   // 1초마다 호출
    void UpdateTitle();
    void ApplyDelayedLook(bool bDelayed);

    UFUNCTION()
    void HandleCancelClicked();

    FTimerHandle ElapsedTimerHandle;
    double StartTime = 0.0;
    bool bCancelHighlighted = false;

    bool bHasMode = false;   // 모드를 모르면 "접속 중" (디버그 명령으로 띄운 경우 등)
    EDDNameInputMode Mode = EDDNameInputMode::Create;
};