#include "UI/DDNoticePopupWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDPopupFrameWidget.h"
#include "Components/TextBlock.h"


void UDDNoticePopupWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	//ConfirmButton->OnClicked.AddDynamic(this, &UDDNoticePopupWidget::HandleConfirmClicked);
	Frame->OnCloseRequested.AddDynamic(this, &ThisClass::HandleCloseRequested);
}

void UDDNoticePopupWidget::SetMessage(const FText& Message)
{
	MessageText->SetText(Message);
}

void UDDNoticePopupWidget::HandleCloseRequested()
{
	if (UDDUISubsystem* UISubsystem = GetUISubsystem())
	{
		UISubsystem->CloseTopPopup();
	}
}

void UDDNoticePopupWidget::HandleConfirmClicked()
{
	if (UDDUISubsystem* UISubsystem = GetUISubsystem())
	{
		UISubsystem->CloseTopPopup();
	}
}