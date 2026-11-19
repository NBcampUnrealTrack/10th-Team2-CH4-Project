// DDItemCardWidget.cpp

#include "UI/DDItemCardWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateTypes.h"

void UDDItemCardWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Btn_Card)
	{
		Btn_Card->OnClicked.AddDynamic(this, &ThisClass::HandleClicked);
		Btn_Card->OnHovered.AddDynamic(this, &ThisClass::HandleHovered);
		Btn_Card->OnUnhovered.AddDynamic(this, &ThisClass::HandleUnhovered);
	}
}

void UDDItemCardWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	ApplyStyle();
	ApplyCardData();
	ApplyState();
}

void UDDItemCardWidget::SetCardData(const FDDItemCardData& InData)
{
	CardData = InData;
	ApplyCardData();
}

void UDDItemCardWidget::SetSelected(bool bInSelected)
{
	bSelected = bInSelected;
	ApplyState();
}

void UDDItemCardWidget::SetEquipped(bool bInEquipped)
{
	bEquipped = bInEquipped;
	ApplyState();
}

void UDDItemCardWidget::HandleClicked()
{
	// 선택은 팝업이 정한다. 카드는 "내가 눌렸다"만 알린다
	OnCardClicked.Broadcast(this);
}

void UDDItemCardWidget::HandleHovered()
{
	bHovered = true;
	UpdateLift();
}

void UDDItemCardWidget::HandleUnhovered()
{
	bHovered = false;
	UpdateLift();
}

void UDDItemCardWidget::ApplyStyle()
{
	if (!SizeBox_Card || !Img_Shadow || !Overlay_Body || !Btn_Card || !Border_IconBg || !Img_Icon
		|| !Txt_Name || !Border_Selected || !Badge_Check || !Img_CheckIcon || !Badge_Equipped || !Txt_Equipped)
	{
		return;
	}

	CachedStyle = UDDUIStyle::Get();
	if (!CachedStyle)
	{
		return;
	}

	const float ShadowOffset = CachedStyle->ShadowOffset;

	// 1) 크기
	SizeBox_Card->SetWidthOverride(CardSize.X);
	SizeBox_Card->SetHeightOverride(CardSize.Y + ShadowOffset);

	// 2) 그림자 / 몸통 위치
	if (UOverlaySlot* ShadowSlot = Cast<UOverlaySlot>(Img_Shadow->Slot))
	{
		ShadowSlot->SetPadding(FMargin(0.f, ShadowOffset, 0.f, 0.f));
		ShadowSlot->SetHorizontalAlignment(HAlign_Fill);
		ShadowSlot->SetVerticalAlignment(VAlign_Fill);
	}
	if (UOverlaySlot* BodySlot = Cast<UOverlaySlot>(Overlay_Body->Slot))
	{
		BodySlot->SetPadding(FMargin(0.f, 0.f, 0.f, ShadowOffset));
		BodySlot->SetHorizontalAlignment(HAlign_Fill);
		BodySlot->SetVerticalAlignment(VAlign_Fill);
	}
	Img_Shadow->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Outline));

	// 3) 카드 바탕 = 버튼 (호버 밝게, 누름 어둡게, 사운드는 버튼과 같은 방식)
	const FLinearColor Fill = CachedStyle->PanelRaised;
	FButtonStyle CardStyle = Btn_Card->GetStyle();
	CardStyle.SetNormal(CachedStyle->MakeRoundedBrush(Fill));
	CardStyle.SetHovered(CachedStyle->MakeRoundedBrush(FMath::Lerp(Fill, FLinearColor::White, 0.08f)));
	CardStyle.SetPressed(CachedStyle->MakeRoundedBrush(FMath::Lerp(Fill, FLinearColor::Black, 0.12f)));
	CardStyle.SetDisabled(CachedStyle->MakeRoundedBrush(CachedStyle->DisabledFill));
	CardStyle.SetNormalPadding(FMargin(10.f));
	CardStyle.SetPressedPadding(FMargin(10.f));
	if (CachedStyle->HoverSound)
	{
		FSlateSound HoverSlateSound;
		HoverSlateSound.SetResourceObject(CachedStyle->HoverSound);
		CardStyle.SetHoveredSound(HoverSlateSound);
	}
	if (CachedStyle->ClickSound)
	{
		FSlateSound ClickSlateSound;
		ClickSlateSound.SetResourceObject(CachedStyle->ClickSound);
		CardStyle.SetPressedSound(ClickSlateSound);
	}
	Btn_Card->SetStyle(CardStyle);
	if (UOverlaySlot* ButtonSlot = Cast<UOverlaySlot>(Btn_Card->Slot))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		ButtonSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 4) 아이콘 칸
	Border_IconBg->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Panel, CachedStyle->SmallCornerRadius + 4.f));
	Border_IconBg->SetPadding(FMargin(14.f));
	Border_IconBg->SetHorizontalAlignment(HAlign_Center);
	Border_IconBg->SetVerticalAlignment(VAlign_Center);
	Img_Icon->SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
	Img_Icon->SetColorAndOpacity(CachedStyle->TextMain);

	// 5) 글자: 이름 Bold 16, 설명 Regular 12
	FSlateFontInfo NameFont = CachedStyle->BodyFont.HasValidFont() ? CachedStyle->BodyFont : Txt_Name->GetFont();
	if (CachedStyle->BodyFont.HasValidFont())
	{
		NameFont.TypefaceFontName = FName(TEXT("Bold"));
	}
	NameFont.Size = 16;
	Txt_Name->SetFont(NameFont);
	Txt_Name->SetColorAndOpacity(FSlateColor(CachedStyle->TextMain));
	Txt_Name->SetJustification(ETextJustify::Center);

	// 6) 선택 테두리: 카드 위에 겹치는 외곽선. 클릭은 아래 버튼으로 통과시킨다
	Border_Selected->SetBrush(CachedStyle->MakeOutlineBrush(CachedStyle->Highlight, SelectedOutlineWidth));
	if (UOverlaySlot* SelectedSlot = Cast<UOverlaySlot>(Border_Selected->Slot))
	{
		SelectedSlot->SetHorizontalAlignment(HAlign_Fill);
		SelectedSlot->SetVerticalAlignment(VAlign_Fill);
	}

	// 7) 체크 배지: 오른쪽 위 모서리에 반쯤 걸치게 (음수 Padding으로 바깥으로 밀어냄)
	Badge_Check->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Highlight, 15.f));
	Badge_Check->SetPadding(FMargin(6.f));
	Img_CheckIcon->SetDesiredSizeOverride(FVector2D(16.f, 16.f));
	Img_CheckIcon->SetColorAndOpacity(CachedStyle->Background);
	if (UOverlaySlot* CheckSlot = Cast<UOverlaySlot>(Badge_Check->Slot))
	{
		CheckSlot->SetHorizontalAlignment(HAlign_Right);
		CheckSlot->SetVerticalAlignment(VAlign_Top);
		CheckSlot->SetPadding(FMargin(0.f, -12.f, -12.f, 0.f));
	}

	// 8) 장착 중 배지: 아래 가운데에 반쯤 걸치게. 글자("장착 중")는 WBP에서 정한다
	Badge_Equipped->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->Accent, 12.f));
	Badge_Equipped->SetPadding(FMargin(10.f, 1.f));
	FSlateFontInfo BadgeFont = CachedStyle->BodyFont.HasValidFont() ? CachedStyle->BodyFont : Txt_Equipped->GetFont();
	if (CachedStyle->BodyFont.HasValidFont())
	{
		BadgeFont.TypefaceFontName = FName(TEXT("Bold"));
	}
	BadgeFont.Size = 11;
	Txt_Equipped->SetFont(BadgeFont);
	Txt_Equipped->SetColorAndOpacity(FSlateColor(CachedStyle->Background));
	if (UOverlaySlot* EquippedSlot = Cast<UOverlaySlot>(Badge_Equipped->Slot))
	{
		EquippedSlot->SetHorizontalAlignment(HAlign_Center);
		EquippedSlot->SetVerticalAlignment(VAlign_Bottom);
		EquippedSlot->SetPadding(FMargin(0.f, 0.f, 0.f, -11.f));
	}
	// 테두리와 배지의 표시 여부는 ApplyState에서 (보이기만 하고 클릭은 막지 않는 HitTestInvisible)
}

void UDDItemCardWidget::ApplyCardData()
{
	if (!Txt_Name || !Img_Icon)
	{
		return;
	}

	Txt_Name->SetText(CardData.DisplayName);

	// 아이콘이 없으면 WBP에 넣어 둔 기본 아이콘 유지
	if (CardData.Icon)
	{
		Img_Icon->SetBrushFromTexture(CardData.Icon);
		if (CachedStyle)
		{
			Img_Icon->SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
		}
	}
}

void UDDItemCardWidget::ApplyState()
{
	if (!Border_Selected || !Badge_Check || !Badge_Equipped)
	{
		return;
	}

	const ESlateVisibility SelectedVisibility = bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	Border_Selected->SetVisibility(SelectedVisibility);
	Badge_Check->SetVisibility(SelectedVisibility);
	Badge_Equipped->SetVisibility(bEquipped ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	UpdateLift();
}

void UDDItemCardWidget::UpdateLift()
{
	if (!Overlay_Body)
	{
		return;
	}

	// 선택 > 호버 > 기본 순으로 높이 결정
	float Lift = 0.f;
	if (bSelected)
	{
		Lift = SelectedLift;
	}
	else if (bHovered && CachedStyle)
	{
		Lift = CachedStyle->HoverLift;
	}
	Overlay_Body->SetRenderTranslation(FVector2D(0.f, -Lift));
}