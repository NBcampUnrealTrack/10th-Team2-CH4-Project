#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDUITypes.h"     
#include "DDMainMenuWidget.generated.h"

class UDDButtonWidget;

UCLASS(Abstract)
class DONTDROP_API UDDMainMenuWidget : public UDDBaseWidget
{
	GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 버튼 이벤트 연결

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UDDButtonWidget> CreateRoomButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UDDButtonWidget> JoinButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UDDButtonWidget> SettingsButton;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UDDButtonWidget> QuitButton;

private:
    UFUNCTION()
    void HandleCreateRoomClicked();

    UFUNCTION()
    void HandleJoinClicked();

    UFUNCTION()
    void HandleSettingsClicked();

    UFUNCTION()
    void HandleQuitClicked();

    void OpenNameInputPopup(EDDNameInputMode Mode);
};
