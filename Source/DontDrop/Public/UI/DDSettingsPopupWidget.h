#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDSettingsPopupWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS(Abstract)
class DONTDROP_API UDDSettingsPopupWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 버튼 연결
    virtual void NativeConstruct() override;       // 지금 화면에 맞게 나가기 버튼 구성

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> LeaveButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeaveText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> QuitButton;

private:
    UFUNCTION() void HandleCloseClicked();
    UFUNCTION() void HandleLeaveClicked();
    UFUNCTION() void HandleQuitClicked();
};
