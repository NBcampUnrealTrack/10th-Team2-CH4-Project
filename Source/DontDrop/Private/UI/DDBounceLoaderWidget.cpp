// DDBounceLoaderWidget.cpp

#include "UI/DDBounceLoaderWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Image.h"

void UDDBounceLoaderWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (!Img_Dot0 || !Img_Dot1 || !Img_Dot2)
	{
		return;
	}

	const UDDUIStyle* Style = UDDUIStyle::Get();
	const FDDButtonColors* Danger = Style->ButtonColors.Find(EDDButtonStyle::Danger);

	// 노랑 / 하늘 / 코랄 캡슐 (반지름 = 가로의 절반)
	const FLinearColor Colors[3] = { Style->Accent, Style->Highlight, Danger ? Danger->Fill : Style->Accent };
	UImage* Dots[3] = { Img_Dot0, Img_Dot1, Img_Dot2 };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Dots[Index]->SetBrush(Style->MakeRoundedBrush(Colors[Index], DotSize.X * 0.5f));
		Dots[Index]->SetDesiredSizeOverride(DotSize);
		Dots[Index]->SetRenderTranslation(FVector2D::ZeroVector);
	}
}

void UDDBounceLoaderWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!Img_Dot0 || !Img_Dot1 || !Img_Dot2)
	{
		return;
	}

	Elapsed += InDeltaTime;

	UImage* Dots[3] = { Img_Dot0, Img_Dot1, Img_Dot2 };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		// 0 → 위로 BounceHeight → 0 을 부드럽게 반복 (코사인 곡선)
		const float Phase = (Elapsed - Index * StepDelay) / BouncePeriod;
		const float Offset = BounceHeight * 0.5f * (1.f - FMath::Cos(2.f * PI * Phase));
		Dots[Index]->SetRenderTranslation(FVector2D(0.f, -Offset));
	}
}