#include "UI/DDButtonWidget.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Styling/SlateTypes.h"
#include "Sound/SoundBase.h"

void UDDButtonWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	// PreConstruct는 에디터 디자이너에서도 실행된다 → 인스턴스 값을 바꾸면 미리보기에 바로 반영
	ApplyStyle();
}

void UDDButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// 부품 연결은 한 번만 (프로젝트 규칙: 버튼 연결은 NativeOnInitialized)
	if (Btn_Main)
	{
		Btn_Main->OnClicked.AddDynamic(this, &ThisClass::HandleClicked);
		Btn_Main->OnHovered.AddDynamic(this, &ThisClass::HandleHovered);
		Btn_Main->OnUnhovered.AddDynamic(this, &ThisClass::HandleUnhovered);
		Btn_Main->OnPressed.AddDynamic(this, &ThisClass::HandlePressed);
		Btn_Main->OnReleased.AddDynamic(this, &ThisClass::HandleReleased);
	}
}

void UDDButtonWidget::SetLabel(const FText& InText)
{
	LabelText = InText;
	if (Txt_Label)
	{
		Txt_Label->SetText(LabelText);
	}
}

void UDDButtonWidget::SetButtonStyle(EDDButtonStyle InStyle)
{
	ButtonStyle = InStyle;
	ApplyStyle();
}

void UDDButtonWidget::SetButtonEnabled(bool bInEnabled)
{
	bButtonEnabled = bInEnabled;
	bHovered = false;
	ApplyStyle();
}

void UDDButtonWidget::ApplyStyle()
{
	if (!Btn_Main || !Txt_Label || !Img_Shadow)
	{
		return;
	}

	CachedStyle = UDDUIStyle::Get();
	if (!CachedStyle)
	{
		return;
	}

	const FDDButtonColors* FoundColors = CachedStyle->ButtonColors.Find(ButtonStyle);
	const FDDButtonColors Colors = FoundColors ? *FoundColors : FDDButtonColors(FLinearColor::White, FLinearColor::Black);

	// 1) 버튼 상태별 브러시: 기본 / 호버(밝게) / 누름(어둡게) / 비활성(회색)
	FButtonStyle NewStyle = Btn_Main->GetStyle();
	NewStyle.SetNormal(CachedStyle->MakeRoundedBrush(Colors.Fill));
	NewStyle.SetHovered(CachedStyle->MakeRoundedBrush(FMath::Lerp(Colors.Fill, FLinearColor::White, 0.2f)));
	NewStyle.SetPressed(CachedStyle->MakeRoundedBrush(FMath::Lerp(Colors.Fill, FLinearColor::Black, 0.12f)));
	NewStyle.SetDisabled(CachedStyle->MakeRoundedBrush(CachedStyle->DisabledFill));

	// 엔진 기본 "누르면 글자가 살짝 내려가는" 효과는 끄고, 몸통 전체를 SetLift로 움직인다
	NewStyle.SetNormalPadding(FMargin(0.f));
	NewStyle.SetPressedPadding(FMargin(0.f));

	// 2) 사운드: FButtonStyle에 넣으면 엔진이 호버/누름 때 알아서 재생
	if (CachedStyle->HoverSound)
	{
		FSlateSound HoverSlateSound;
		HoverSlateSound.SetResourceObject(CachedStyle->HoverSound);
		NewStyle.SetHoveredSound(HoverSlateSound);
	}
	if (CachedStyle->ClickSound)
	{
		FSlateSound ClickSlateSound;
		ClickSlateSound.SetResourceObject(CachedStyle->ClickSound);
		NewStyle.SetPressedSound(ClickSlateSound);
	}

	Btn_Main->SetStyle(NewStyle);
	Btn_Main->SetIsEnabled(bButtonEnabled);

	// 3) 바닥 그림자: 비활성이면 숨김 (Hidden = 자리는 유지)
	Img_Shadow->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Outline));
	Img_Shadow->SetVisibility(bButtonEnabled ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	// 4) 글자: 스타일 에셋에 글꼴이 없으면 WBP에 지정한 글꼴을 유지하고 크기만 바꾼다
	FSlateFontInfo Font = CachedStyle->ButtonFont.HasValidFont() ? CachedStyle->ButtonFont : Txt_Label->GetFont();
	Font.Size = FontSize;
	Txt_Label->SetFont(Font);
	Txt_Label->SetColorAndOpacity(FSlateColor(bButtonEnabled ? Colors.Text : CachedStyle->DisabledText));
	Txt_Label->SetText(LabelText);

	SetLift(0.f);
}

void UDDButtonWidget::SetLift(float OffsetY)
{
	if (Btn_Main)
	{
		Btn_Main->SetRenderTranslation(FVector2D(0.f, OffsetY));
	}
}

void UDDButtonWidget::HandleClicked()
{
	OnClicked.Broadcast();
}

void UDDButtonWidget::HandleHovered()
{
	bHovered = true;
	SetLift(CachedStyle ? -CachedStyle->HoverLift : 0.f);
}

void UDDButtonWidget::HandleUnhovered()
{
	bHovered = false;
	SetLift(0.f);
}

void UDDButtonWidget::HandlePressed()
{
	SetLift(CachedStyle ? CachedStyle->PressSink : 0.f);
}

void UDDButtonWidget::HandleReleased()
{
	SetLift((bHovered && CachedStyle) ? -CachedStyle->HoverLift : 0.f);
}