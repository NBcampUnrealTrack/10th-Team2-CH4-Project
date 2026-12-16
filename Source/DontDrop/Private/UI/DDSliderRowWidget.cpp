// DDSliderRowWidget.cpp

#include "UI/DDSliderRowWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"

void UDDSliderRowWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CurrentValue = DefaultValue;

	if (Slider_Value)
	{
		Slider_Value->OnValueChanged.AddDynamic(this, &ThisClass::HandleSliderChanged);
	}
}

void UDDSliderRowWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (!SizeBox_Label || !Txt_Label || !Slider_Value || !Txt_Value)
	{
		return;
	}

	const UDDUIStyle* Style = UDDUIStyle::Get();

	SizeBox_Label->SetWidthOverride(LabelWidth);

	// Use the typeface defined by the shared font asset for both label and value.
	FSlateFontInfo Font = Style->BodyFont.HasValidFont() ? Style->BodyFont : Txt_Label->GetFont();
	Font.Size = 16;
	Txt_Label->SetFont(Font);
	Txt_Label->SetColorAndOpacity(FSlateColor(Style->TextMain));
	Txt_Label->SetText(LabelText);

	Txt_Value->SetFont(Font);
	Txt_Value->SetColorAndOpacity(FSlateColor(Style->TextMain));
	Txt_Value->SetJustification(ETextJustify::Right);

	// 범위와 기본값 (인스턴스마다 디테일 패널에서 다르게)
	Slider_Value->SetMinValue(MinValue);
	Slider_Value->SetMaxValue(MaxValue);
	Slider_Value->SetStepSize(StepSize);
	SetValue(IsDesignTime() ? DefaultValue : CurrentValue);
}

void UDDSliderRowWidget::SetValue(float InValue)
{
	CurrentValue = FMath::Clamp(InValue, MinValue, MaxValue);
	if (Slider_Value)
	{
		// UE 5.6 broadcasts OnValueChanged synchronously from USlider::SetValue.
		// Initializing or restoring the row must never write back to player settings.
		TGuardValue<bool> Guard(bUpdatingSlider, true);
		Slider_Value->SetValue(CurrentValue);
	}
	UpdateValueText();
}

void UDDSliderRowWidget::HandleSliderChanged(float NewValue)
{
	if (bUpdatingSlider)
	{
		return;
	}

	CurrentValue = NewValue;
	UpdateValueText();
	OnValueChanged.Broadcast(CurrentValue);
}

void UDDSliderRowWidget::UpdateValueText()
{
	if (Txt_Value)
	{
		Txt_Value->SetText(FText::AsNumber(FMath::RoundToInt(CurrentValue)));
	}
}
