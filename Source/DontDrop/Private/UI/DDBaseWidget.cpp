#include "UI/DDBaseWidget.h"
//#include "UI/DDUISubsystem.h"
#include "Engine/LocalPlayer.h"

void UDDBaseWidget::NativeConstruct()
{
    Super::NativeConstruct();
    BindData();
}

void UDDBaseWidget::NativeDestruct()
{
    UnbindData();
    Super::NativeDestruct();
}

void UDDBaseWidget::BindData()
{
}

void UDDBaseWidget::UnbindData()
{
}

//UDDUISubsystem* UDDBaseWidget::GetUISubsystem() const
//{
//    const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
//    return LocalPlayer ? LocalPlayer->GetSubsystem<UDDUISubsystem>() : nullptr;
//}