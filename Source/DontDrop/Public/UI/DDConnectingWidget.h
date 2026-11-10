#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDConnectingWidget.generated.h"

class UTextBlock;
class UButton;

UCLASS(Abstract)
class DONTDROP_API UDDConnectingWidget : public UDDBaseWidget
{
	GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 버튼 연결
    virtual void NativeConstruct() override;       // 시간 측정 시작
    virtual void NativeDestruct() override;        // 타이머 정리

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ElapsedTimeText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CancelButton;

    // 이 시간이 지나면 취소 버튼 강조
    UPROPERTY(EditDefaultsOnly, Category = "Connecting")
    float CancelHighlightSeconds = 10.f;

    UPROPERTY(EditDefaultsOnly, Category = "Connecting")
    FLinearColor CancelHighlightColor = FLinearColor(1.f, 0.4f, 0.2f);

private:
    void UpdateElapsedTime();   // 1초마다 호출

    UFUNCTION()
    void HandleCancelClicked();

    FTimerHandle ElapsedTimerHandle;
    double StartTime = 0.0;
    bool bCancelHighlighted = false;
};