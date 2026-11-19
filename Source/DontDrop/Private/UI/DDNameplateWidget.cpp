// DDNameplateWidget.cpp

#include "UI/DDNameplateWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UDDNameplateWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (!Border_Plate || !Txt_Name)
	{
		return;
	}

	const UDDUIStyle* Style = UDDUIStyle::Get();

	// 판: 게임 화면 위라 조금 더 비치게
	FLinearColor PlateFill = Style->Background;
	PlateFill.A = 0.75f;
	Border_Plate->SetBrush(Style->MakeRoundedBrush(PlateFill, 10.f));
	Border_Plate->SetPadding(FMargin(10.f, 2.f));

	FSlateFontInfo Font = Style->BodyFont.HasValidFont() ? Style->BodyFont : Txt_Name->GetFont();
	if (Style->BodyFont.HasValidFont())
	{
		Font.TypefaceFontName = FName(TEXT("Bold"));
	}
	Font.Size = 16;
	Txt_Name->SetFont(Font);
	Txt_Name->SetColorAndOpacity(FSlateColor(Style->TextMain));

	if (Img_LocalMarker)
	{
		Img_LocalMarker->SetColorAndOpacity(Style->Accent);
		Img_LocalMarker->SetDesiredSizeOverride(FVector2D(24.f, 18.f));
	}

	if (IsDesignTime())
	{
		Txt_Name->SetText(FText::FromString(TEXT("Player")));
	}
	SetLocalMode(bLocalMode);
}

void UDDNameplateWidget::SetPlayerName(const FString& InName)
{
	if (Txt_Name)
	{
		Txt_Name->SetText(FText::FromString(InName));
	}
}

void UDDNameplateWidget::SetLocalMode(bool bInLocal)
{
	bLocalMode = bInLocal;

	if (Border_Plate)
	{
		Border_Plate->SetVisibility(bLocalMode ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (Img_LocalMarker)
	{
		Img_LocalMarker->SetVisibility(bLocalMode ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}