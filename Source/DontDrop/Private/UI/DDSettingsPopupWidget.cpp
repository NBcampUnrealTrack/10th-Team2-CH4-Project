#include "UI/DDSettingsPopupWidget.h"
#include "UI/DDUISubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "DDSettingsPopup"

void UDDSettingsPopupWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    CloseButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleCloseClicked);
    LeaveButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleLeaveClicked);
    QuitButton->OnClicked.AddDynamic(this, &UDDSettingsPopupWidget::HandleQuitClicked);
}

void UDDSettingsPopupWidget::NativeConstruct()
{
    Super::NativeConstruct();

    const UDDUISubsystem* UISubsystem = GetUISubsystem();
    const EDDScreen Screen = UISubsystem ? UISubsystem->GetCurrentScreen() : EDDScreen::None;

    // 메인에서는 나갈 곳이 없음 → 숨김
    const bool bCanLeave = (Screen != EDDScreen::Main && Screen != EDDScreen::None);
    LeaveButton->SetVisibility(bCanLeave ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    LeaveText->SetText(Screen == EDDScreen::Lobby
        ? LOCTEXT("LeaveLobby", "로비 나가기")
        : LOCTEXT("LeaveGame", "게임 나가기"));
}

void UDDSettingsPopupWidget::HandleCloseClicked()
{
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->CloseTopPopup();
    }
}

void UDDSettingsPopupWidget::HandleLeaveClicked()
{
    LeaveButton->SetIsEnabled(false);   // 중복 클릭 방지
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