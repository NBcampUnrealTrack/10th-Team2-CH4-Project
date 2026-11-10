#include "UI/DDNoticePopupWidget.h"
#include "UI/DDUISubsystem.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"

void UDDNoticePopupWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	ConfirmButton->OnClicked.AddDynamic(this, &UDDNoticePopupWidget::HandleConfirmClicked);
}

void UDDNoticePopupWidget::SetMessage(const FText& Message)
{
	MessageText->SetText(Message);
}

void UDDNoticePopupWidget::HandleConfirmClicked()
{
	if (UDDUISubsystem* UISubsystem = GetUISubsystem())
	{
		UISubsystem->CloseTopPopup();
	}
}