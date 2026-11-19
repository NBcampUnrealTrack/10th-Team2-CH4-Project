// DDKeyHintWidget.cpp

#include "UI/DDKeyHintWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"

namespace
{
	constexpr float PressFeedbackDuration = 0.1f;
}

void UDDKeyHintWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	ApplyStyle();
}

void UDDKeyHintWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PressTimerHandle);
	}
	Super::NativeDestruct();
}

void UDDKeyHintWidget::SetKeyText(const FText& InText)
{
	KeyText = InText;
	ApplyStyle(); // 글자 수에 따라 키캡 글자 크기가 바뀌므로 전체 갱신
}

void UDDKeyHintWidget::SetActionText(const FText& InText)
{
	ActionText = InText;
	if (Txt_Action)
	{
		Txt_Action->SetText(ActionText);
	}
}

void UDDKeyHintWidget::SetHighlighted(bool bInHighlighted)
{
	bHighlighted = bInHighlighted;
	ApplyActionColor();
}

void UDDKeyHintWidget::PlayPressFeedback()
{
	UWorld* World = GetWorld();
	if (!Border_Key || !CachedStyle || !World)
	{
		return;
	}

	// 그림자 두께만큼 내려갔다가 잠시 후 복귀
	Border_Key->SetRenderTranslation(FVector2D(0.f, CachedStyle->SmallShadowOffset - 1.f));
	World->GetTimerManager().SetTimer(PressTimerHandle, this, &ThisClass::ReleasePress, PressFeedbackDuration, false);
}

void UDDKeyHintWidget::ReleasePress()
{
	if (Border_Key)
	{
		Border_Key->SetRenderTranslation(FVector2D::ZeroVector);
	}
}

void UDDKeyHintWidget::ApplyStyle()
{
	if (!SizeBox_Key || !Img_KeyShadow || !Border_Key || !Txt_Key || !Txt_Action)
	{
		return;
	}

	CachedStyle = UDDUIStyle::Get();
	if (!CachedStyle)
	{
		return;
	}

	const float ShadowOffset = CachedStyle->SmallShadowOffset;

	// 1) 크기: 최소 너비 = KeySize, 높이 = KeySize + 그림자. "ESC"처럼 긴 글자는 옆으로 늘어난다
	SizeBox_Key->SetMinDesiredWidth(KeySize);
	SizeBox_Key->SetHeightOverride(KeySize + ShadowOffset);

	// 2) 그림자/몸통 위치: 슬롯 Padding을 C++에서 정해서 WBP와 값이 어긋날 일이 없게 한다
	if (UOverlaySlot* ShadowSlot = Cast<UOverlaySlot>(Img_KeyShadow->Slot))
	{
		ShadowSlot->SetPadding(FMargin(0.f, ShadowOffset, 0.f, 0.f));
		ShadowSlot->SetHorizontalAlignment(HAlign_Fill);
		ShadowSlot->SetVerticalAlignment(VAlign_Fill);
	}
	if (UOverlaySlot* KeySlot = Cast<UOverlaySlot>(Border_Key->Slot))
	{
		KeySlot->SetPadding(FMargin(0.f, 0.f, 0.f, ShadowOffset));
		KeySlot->SetHorizontalAlignment(HAlign_Fill);
		KeySlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 3) 키캡: 흰 바탕 + 작은 모서리, 그림자는 외곽선 색
	Img_KeyShadow->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Outline, CachedStyle->SmallCornerRadius));
	Border_Key->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->TextMain, CachedStyle->SmallCornerRadius));
	Border_Key->SetPadding(FMargin(8.f, 0.f));
	Border_Key->SetHorizontalAlignment(HAlign_Center);
	Border_Key->SetVerticalAlignment(VAlign_Center);
	Border_Key->SetRenderTranslation(FVector2D::ZeroVector);

	// 4) 키캡 글자: 한 글자는 크게, "ESC"/"Tab"은 조금 작게
	const bool bSingleChar = KeyText.ToString().Len() <= 1;
	FSlateFontInfo KeyFont = CachedStyle->ButtonFont.HasValidFont() ? CachedStyle->ButtonFont : Txt_Key->GetFont();
	KeyFont.Size = FMath::RoundToInt(KeySize * (bSingleChar ? 0.47f : 0.4f));
	Txt_Key->SetFont(KeyFont);
	Txt_Key->SetColorAndOpacity(FSlateColor(CachedStyle->Background));
	Txt_Key->SetText(KeyText);

	// 5) 행동 글자: 본문 글꼴 Bold
	FSlateFontInfo ActionFont = CachedStyle->BodyFont.HasValidFont() ? CachedStyle->BodyFont : Txt_Action->GetFont();
	if (CachedStyle->BodyFont.HasValidFont())
	{
		ActionFont.TypefaceFontName = FName(TEXT("Bold")); // F_DD_Body의 Typeface 이름과 같아야 한다
	}
	ActionFont.Size = ActionFontSize;
	Txt_Action->SetFont(ActionFont);
	Txt_Action->SetText(ActionText);
	Txt_Action->SetVisibility(bShowAction ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ApplyActionColor();
}

void UDDKeyHintWidget::ApplyActionColor()
{
	if (Txt_Action && CachedStyle)
	{
		Txt_Action->SetColorAndOpacity(FSlateColor(bHighlighted ? CachedStyle->Accent : CachedStyle->TextMain));
	}
}