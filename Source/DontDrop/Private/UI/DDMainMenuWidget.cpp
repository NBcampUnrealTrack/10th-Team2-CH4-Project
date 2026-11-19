#include "UI/DDMainMenuWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDNameInputPopupWidget.h"
#include "UI/DDButtonWidget.h"
#include "Kismet/KismetSystemLibrary.h"

void UDDMainMenuWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    CreateRoomButton->OnClicked.AddDynamic(this, &UDDMainMenuWidget::HandleCreateRoomClicked);
    JoinButton->OnClicked.AddDynamic(this, &UDDMainMenuWidget::HandleJoinClicked);
    SettingsButton->OnClicked.AddDynamic(this, &UDDMainMenuWidget::HandleSettingsClicked);
    QuitButton->OnClicked.AddDynamic(this, &UDDMainMenuWidget::HandleQuitClicked);
}

void UDDMainMenuWidget::HandleCreateRoomClicked()
{
    OpenNameInputPopup(EDDNameInputMode::Create);
}

void UDDMainMenuWidget::HandleJoinClicked()
{
    OpenNameInputPopup(EDDNameInputMode::Join);
}

void UDDMainMenuWidget::HandleSettingsClicked()
{
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->ShowPopup(EDDPopup::Settings);
    }
}

void UDDMainMenuWidget::HandleQuitClicked()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UDDMainMenuWidget::OpenNameInputPopup(EDDNameInputMode Mode)
{
    UDDUISubsystem* UISubsystem = GetUISubsystem();
    if (!UISubsystem)
    {
        return;
    }

    if (UDDNameInputPopupWidget* Popup = Cast<UDDNameInputPopupWidget>(UISubsystem->ShowPopup(EDDPopup::NameInput)))
    {
        Popup->SetMode(Mode);
    }
}