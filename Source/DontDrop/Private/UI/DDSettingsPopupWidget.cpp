#include "UI/DDSettingsPopupWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUIStyle.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDSliderRowWidget.h"
#include "Components/Border.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "System/DDPlayerSettings.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "DDSettingsPopup"

void UDDSettingsPopupWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();   // Frame 닫기 연결 (UDDPopupWidget)

    FullscreenButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleFullscreenClicked);
    WindowedButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleWindowedClicked);
    LeaveButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleLeaveClicked);
    QuitButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleQuitClicked);

    MasterVolumeRow->OnValueChanged.AddDynamic(this, &ThisClass::HandleVolumeChanged);
    MusicVolumeRow->OnValueChanged.AddDynamic(this, &ThisClass::HandleVolumeChanged);
    SfxVolumeRow->OnValueChanged.AddDynamic(this, &ThisClass::HandleVolumeChanged);
    SensitivityRow->OnValueChanged.AddDynamic(this, &ThisClass::HandleSensitivityChanged);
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
    // Keep the section heading sizes while matching the slider labels.
    if (WidgetTree && Style->BodyFont.HasValidFont())
    {
        WidgetTree->ForEachWidget([Style](UWidget* Widget)
        {
            if (UTextBlock* Text = Cast<UTextBlock>(Widget))
            {
                FSlateFontInfo Font = Style->BodyFont;
                Font.Size = Text->GetFont().Size;
                Text->SetFont(Font);
            }
        });
    }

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

    const UDDPlayerSettings* Settings = GetDefault<UDDPlayerSettings>();
    MasterVolumeRow->SetValue(Settings->MasterVolume);
    MusicVolumeRow->SetValue(Settings->MusicVolume);
    SfxVolumeRow->SetValue(Settings->SfxVolume);
    SensitivityRow->SetValue(Settings->Sensitivity);
    if (const UGameUserSettings* Display = UGameUserSettings::GetGameUserSettings())
    {
        SetWindowModeVisual(Display->GetFullscreenMode() != EWindowMode::Windowed);
    }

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
    ApplyWindowMode(true);
}

void UDDSettingsPopupWidget::HandleWindowedClicked()
{
    ApplyWindowMode(false);
}

void UDDSettingsPopupWidget::ApplyWindowMode(bool bFullscreen)
{
    if (UGameUserSettings* Display = UGameUserSettings::GetGameUserSettings())
    {
        Display->SetFullscreenMode(bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
        Display->ApplyResolutionSettings(false);
        Display->ConfirmVideoMode();
        Display->SaveSettings();
        SetWindowModeVisual(Display->GetFullscreenMode() != EWindowMode::Windowed);
    }
}

void UDDSettingsPopupWidget::HandleVolumeChanged(float NewValue)
{
    UDDPlayerSettings* Settings = GetMutableDefault<UDDPlayerSettings>();
    Settings->MasterVolume = FMath::RoundToFloat(MasterVolumeRow->GetValue());
    Settings->MusicVolume = FMath::RoundToFloat(MusicVolumeRow->GetValue());
    Settings->SfxVolume = FMath::RoundToFloat(SfxVolumeRow->GetValue());
    Settings->ApplyAudio();
    bSlidersDirty = true;
}

void UDDSettingsPopupWidget::HandleSensitivityChanged(float NewValue)
{
    GetMutableDefault<UDDPlayerSettings>()->Sensitivity = FMath::RoundToFloat(NewValue);
    bSlidersDirty = true;
}

void UDDSettingsPopupWidget::SaveSliders()
{
    if (bSlidersDirty)
    {
        GetDefault<UDDPlayerSettings>()->SaveSliders();
        bSlidersDirty = false;
    }
}

void UDDSettingsPopupWidget::UnbindData()
{
    SaveSliders();
    Super::UnbindData();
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
    SaveSliders();
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

#undef LOCTEXT_NAMESPACE
