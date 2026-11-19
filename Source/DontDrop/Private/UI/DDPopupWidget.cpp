#include "UI/DDPopupWidget.h"
#include "UI/DDPopupFrameWidget.h"
#include "UI/DDUISubsystem.h"

void UDDPopupWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Frame)
	{
		Frame->OnCloseRequested.AddDynamic(this, &ThisClass::HandleCloseRequested);
	}
}

void UDDPopupWidget::HandleCloseRequested()
{
	RequestClose();
}

void UDDPopupWidget::RequestClose()
{
	// 위젯은 직접 자신을 지우지 않고 무대감독(UI 서브시스템)에게 요청한다
	if (UDDUISubsystem* UISubsystem = GetUISubsystem())
	{
		UISubsystem->CloseTopPopup();
	}
}