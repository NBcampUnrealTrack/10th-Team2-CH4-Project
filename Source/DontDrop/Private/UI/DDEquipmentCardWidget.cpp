#include "UI/DDEquipmentCardWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Components/Border.h"

void UDDEquipmentCardWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    CardButton->OnClicked.AddDynamic(this, &UDDEquipmentCardWidget::HandleCardClicked);

    if (StatText)
    {
        StatText->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UDDEquipmentCardWidget::SetCard(FName InEquipmentId, const FText& DisplayName)
{
    EquipmentId = InEquipmentId;
    EquipmentNameText->SetText(DisplayName);

    // TODO: 데이터 테이블 Icon 칼럼 추가 후 이미지 표시
    if (EquipmentImage)
    {
        EquipmentImage->SetVisibility(ESlateVisibility::Collapsed);
    }

    SetSelected(false);
}

void UDDEquipmentCardWidget::SetSelected(bool bSelected)
{
    SelectedBorder->SetBrushColor(bSelected ? SelectedColor : NormalColor);
}

void UDDEquipmentCardWidget::HandleCardClicked()
{
    OnCardClicked.Broadcast(this);
}