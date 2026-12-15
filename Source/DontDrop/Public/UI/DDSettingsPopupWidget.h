#pragma once

#include "CoreMinimal.h"
#include "UI/DDPopupWidget.h"
#include "DDSettingsPopupWidget.generated.h"

class UBorder;
class UDDButtonWidget;
class UDDSliderRowWidget;

// 설정 팝업.
//   사운드 (전체 / 배경음 / 효과음), 조작·화면 (마우스 감도, 화면 모드)
//   로비·게임에서 열면 나가기 버튼, 어디서든 게임 종료 버튼
UCLASS(Abstract)
class DONTDROP_API UDDSettingsPopupWidget : public UDDPopupWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 버튼 연결
    virtual void NativePreConstruct() override;    // 칸 모양
    virtual void BindData() override;              // 지금 화면에 맞게 나가기 버튼 구성

    // 칸 (사운드 / 조작·화면)
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Sound;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Control;

    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDSliderRowWidget> MasterVolumeRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDSliderRowWidget> MusicVolumeRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDSliderRowWidget> SfxVolumeRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDSliderRowWidget> SensitivityRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> FullscreenButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> WindowedButton;

    // 아래 버튼
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> LeaveButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> QuitButton;

private:
    UFUNCTION() void HandleVolumeChanged(float NewValue);
    UFUNCTION() void HandleSensitivityChanged(float NewValue);
    UFUNCTION() void HandleFullscreenClicked();
    UFUNCTION() void HandleWindowedClicked();
    UFUNCTION() void HandleLeaveClicked();
    UFUNCTION() void HandleQuitClicked();

    void SaveSliders();
    void ApplyWindowMode(bool bFullscreen);
    void SetWindowModeVisual(bool bFullscreen);

    bool bSlidersDirty = false;
    bool bFullscreenSelected = true;
};
