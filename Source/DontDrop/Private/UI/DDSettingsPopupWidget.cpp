#include "UI/DDSettingsPopupWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUIStyle.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDSliderRowWidget.h"
#include "Components/Border.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "DDSettingsPopup"

void UDDSettingsPopupWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();   // Frame 닫기 연결 (UDDPopupWidget)

    FullscreenButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleFullscreenClicked);
    WindowedButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleWindowedClicked);
    LeaveButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleLeaveClicked);
    QuitButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleQuitClicked);

    // TODO(설정 기능): 저장된 값 불러오기 → 각 Row의 SetValue
    // TODO(설정 기능): MasterVolumeRow->OnValueChanged 등에 적용 함수 연결
}

void UDDSettingsPopupWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!Border_Sound || !Border_Control)
    {
        return;
    }

    // 칸 바탕: 패널보다 한 단계 밝게
    const UDDUIStyle* Style = UDDUIStyle::Get();
    for (UBorder* Section : { Border_Sound.Get(), Border_Control.Get() })
    {
        Section->SetBrush(Style->MakeRoundedBrush(Style->PanelRaised));
        Section->SetPadding(FMargin(18.f, 14.f));
    }

    if (FullscreenButton && WindowedButton)
    {
        SetWindowModeVisual(bFullscreenSelected);
    }
}

void UDDSettingsPopupWidget::BindData()
{
    Super::BindData();

    const UDDUISubsystem* UISubsystem = GetUISubsystem();
    const EDDScreen Screen = UISubsystem ? UISubsystem->GetCurrentScreen() : EDDScreen::None;

    // 메인에서는 나갈 곳이 없음 → 숨김
    const bool bCanLeave = (Screen != EDDScreen::Main && Screen != EDDScreen::None);
    LeaveButton->SetVisibility(bCanLeave ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    LeaveButton->SetLabel(Screen == EDDScreen::Lobby
        ? LOCTEXT("LeaveLobby", "로비 나가기")
        : LOCTEXT("LeaveGame", "게임 나가기"));
    LeaveButton->SetButtonEnabled(true);
}

void UDDSettingsPopupWidget::SetWindowModeVisual(bool bFullscreen)
{
    bFullscreenSelected = bFullscreen;
    FullscreenButton->SetButtonStyle(bFullscreen ? EDDButtonStyle::Secondary : EDDButtonStyle::Neutral);
    WindowedButton->SetButtonStyle(bFullscreen ? EDDButtonStyle::Neutral : EDDButtonStyle::Secondary);
}

void UDDSettingsPopupWidget::HandleFullscreenClicked()
{
    SetWindowModeVisual(true);
    // TODO(설정 기능): GameUserSettings에 전체 화면 적용
}

void UDDSettingsPopupWidget::HandleWindowedClicked()
{
    SetWindowModeVisual(false);
    // TODO(설정 기능): GameUserSettings에 창 모드 적용
}

void UDDSettingsPopupWidget::HandleLeaveClicked()
{
    LeaveButton->SetButtonEnabled(false);   // 중복 클릭 방지
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->LeaveSession();   // 로비 나가기에서 만든 함수 재사용
    }
}

void UDDSettingsPopupWidget::HandleQuitClicked()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

#undef LOCTEXT_NAMESPACE