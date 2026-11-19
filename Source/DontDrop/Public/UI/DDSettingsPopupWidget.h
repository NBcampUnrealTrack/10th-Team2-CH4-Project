#pragma once

#include "CoreMinimal.h"
#include "UI/DDPopupWidget.h"
#include "DDSettingsPopupWidget.generated.h"

class UBorder;
class UDDButtonWidget;
class UDDSliderRowWidget;

// 설정 팝업.
//   사운드 (전체 / 배경음 / 효과음), 조작·화면 (마우스 감도, 화면 모드) → 지금은 배치만 (기능은 나중에)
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

    // [껍데기] 값만 움직이고 아직 적용하지 않음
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
    UFUNCTION() void HandleFullscreenClicked();
    UFUNCTION() void HandleWindowedClicked();
    UFUNCTION() void HandleLeaveClicked();
    UFUNCTION() void HandleQuitClicked();

    /** 화면 모드 두 버튼 중 고른 쪽만 하늘색 (지금은 보이기만) */
    void SetWindowModeVisual(bool bFullscreen);

    bool bFullscreenSelected = true;
};