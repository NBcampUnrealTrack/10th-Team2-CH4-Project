// DDPopupFrameWidget.cpp

#include "UI/DDPopupFrameWidget.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"

namespace
{
	// 살짝 넘쳤다가 돌아오는 곡선 (파티 톤의 "통" 하는 느낌)
	float EaseOutBack(float T)
	{
		constexpr float C1 = 1.70158f;
		constexpr float C3 = C1 + 1.f;
		const float X = T - 1.f;
		return 1.f + C3 * X * X * X + C1 * X * X;
	}
}

void UDDPopupFrameWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// ESC를 받으려면 키보드 포커스를 가질 수 있어야 한다
	SetIsFocusable(true);

	if (Btn_Close)
	{
		Btn_Close->OnClicked.AddDynamic(this, &ThisClass::HandleCloseClicked);
	}
}

void UDDPopupFrameWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	ApplyStyle();
}

void UDDPopupFrameWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (IsDesignTime())
	{
		return;
	}

	OpenElapsed = 0.f;
	bOpening = true;
	UpdateOpenAnimation(0.f);

	// 포커스는 다음 Tick에 준다.
	// ShowPopup은 위젯을 붙인 "뒤에" 입력 모드를 바꾸는데, 그때 포커스가 다른 곳으로 옮겨질 수 있어서다.
	bPendingFocus = true;
}

void UDDPopupFrameWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (bPendingFocus)
	{
		bPendingFocus = false;
		if (UWidget* Target = InitialFocusTarget.Get())
		{
			Target->SetKeyboardFocus();
		}
		else
		{
			SetKeyboardFocus();
		}
	}

	if (bOpening)
	{
		const float Duration = CachedStyle ? CachedStyle->PopupOpenDuration : 0.15f;
		OpenElapsed += InDeltaTime;
		const float Alpha = FMath::Clamp(OpenElapsed / Duration, 0.f, 1.f);
		UpdateOpenAnimation(Alpha);
		bOpening = Alpha < 1.f;
	}
}

FReply UDDPopupFrameWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bCloseOnEscape && InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}

	// 처리하지 않은 키(E 등)는 부모 팝업으로 올라간다
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UDDPopupFrameWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// 패널 안의 빈 곳을 누른 것도 여기로 올라오므로, 패널 바깥일 때만 닫는다
	const bool bInsidePanel = Overlay_Panel
		&& Overlay_Panel->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition());

	if (bCloseOnDimClick && !bInsidePanel)
	{
		OnCloseRequested.Broadcast();
	}

	// 닫든 안 닫든 뒤 화면으로 클릭이 새지 않게 막는다
	return FReply::Handled();
}

void UDDPopupFrameWidget::SetTitle(const FText& InTitle)
{
	TitleText = InTitle;
	if (Txt_Title)
	{
		Txt_Title->SetText(TitleText);
	}
}

void UDDPopupFrameWidget::SetInitialFocusTarget(UWidget* InTarget)
{
	InitialFocusTarget = InTarget;
}

void UDDPopupFrameWidget::PlayOpenAnimation()
{
	OpenElapsed = 0.f;
	bOpening = true;
	UpdateOpenAnimation(0.f);
	bPendingFocus = true;
}

void UDDPopupFrameWidget::HandleCloseClicked()
{
	OnCloseRequested.Broadcast();
}

void UDDPopupFrameWidget::ApplyStyle()
{
	if (!Img_Dim || !Overlay_Panel || !Img_PanelShadow || !SizeBox_Panel || !Border_Panel || !Txt_Title || !Btn_Close)
	{
		return;
	}

	CachedStyle = UDDUIStyle::Get();
	if (!CachedStyle)
	{
		return;
	}

	// 1) 어두운 배경: 화면 전체, 클릭을 막는다
	FSlateBrush DimBrush;
	DimBrush.TintColor = FSlateColor(CachedStyle->DimColor);
	Img_Dim->SetBrush(DimBrush);
	Img_Dim->SetVisibility(ESlateVisibility::Visible);
	if (UOverlaySlot* DimSlot = Cast<UOverlaySlot>(Img_Dim->Slot))
	{
		DimSlot->SetHorizontalAlignment(HAlign_Fill);
		DimSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 2) 패널 묶음은 화면 가운데
	if (UOverlaySlot* PanelSlot = Cast<UOverlaySlot>(Overlay_Panel->Slot))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Center);
		PanelSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 3) 그림자 / 패널 위치 (키캡과 같은 방식)
	const float ShadowOffset = CachedStyle->PanelShadowOffset;
	if (UOverlaySlot* ShadowSlot = Cast<UOverlaySlot>(Img_PanelShadow->Slot))
	{
		ShadowSlot->SetPadding(FMargin(0.f, ShadowOffset, 0.f, 0.f));
		ShadowSlot->SetHorizontalAlignment(HAlign_Fill);
		ShadowSlot->SetVerticalAlignment(VAlign_Fill);
	}
	if (UOverlaySlot* SizeSlot = Cast<UOverlaySlot>(SizeBox_Panel->Slot))
	{
		SizeSlot->SetPadding(FMargin(0.f, 0.f, 0.f, ShadowOffset));
		SizeSlot->SetHorizontalAlignment(HAlign_Fill);
		SizeSlot->SetVerticalAlignment(VAlign_Fill);
	}
	Img_PanelShadow->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Outline, CachedStyle->PanelCornerRadius));

	// 4) 패널 크기와 모양
	SizeBox_Panel->SetWidthOverride(PanelWidth);
	if (PanelHeight > 0.f)
	{
		SizeBox_Panel->SetHeightOverride(PanelHeight);
	}
	else
	{
		SizeBox_Panel->ClearHeightOverride();
	}
	Border_Panel->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Panel, CachedStyle->PanelCornerRadius));
	Border_Panel->SetPadding(FMargin(30.f, 24.f, 30.f, 30.f));

	// 5) 제목
	FSlateFontInfo TitleFont = CachedStyle->TitleFont.HasValidFont() ? CachedStyle->TitleFont : Txt_Title->GetFont();
	TitleFont.Size = TitleFontSize;
	Txt_Title->SetFont(TitleFont);
	Txt_Title->SetColorAndOpacity(FSlateColor(CachedStyle->TextMain));
	Txt_Title->SetText(TitleText);

	// 6) 닫기 버튼: SizeBox로 감싸 두었다면 SizeBox째 접어서 자리도 없앤다
	UWidget* CloseContainer = Btn_Close;
	if (USizeBox* CloseSizeBox = Cast<USizeBox>(Btn_Close->GetParent()))
	{
		CloseContainer = CloseSizeBox;
	}
	CloseContainer->SetVisibility(bShowCloseButton ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// 디자이너에서는 애니메이션 없이 완성된 모습
	UpdateOpenAnimation(1.f);
}

void UDDPopupFrameWidget::UpdateOpenAnimation(float Alpha)
{
	if (!Overlay_Panel || !Img_Dim)
	{
		return;
	}

	const float StartScale = CachedStyle ? CachedStyle->PopupOpenStartScale : 0.9f;
	const float Scale = FMath::Lerp(StartScale, 1.f, EaseOutBack(Alpha));

	Overlay_Panel->SetRenderScale(FVector2D(Scale, Scale));
	Overlay_Panel->SetRenderOpacity(Alpha);
	Img_Dim->SetRenderOpacity(Alpha);
}