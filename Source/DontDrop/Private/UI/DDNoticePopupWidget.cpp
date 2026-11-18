#include "UI/DDNoticePopupWidget.h"
#include "UI/DDButtonWidget.h"
#include "Components/TextBlock.h"


void UDDNoticePopupWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (ConfirmButton)
	{
		ConfirmButton->OnClicked.AddDynamic(this, &ThisClass::HandleConfirmClicked);
	}
}

void UDDNoticePopupWidget::SetMessage(const FText& Message)
{
	MessageText->SetText(Message);
}

void UDDNoticePopupWidget::HandleConfirmClicked()
{
	RequestClose();  
}