#include "UI/DDUIStyle.h"
#include "UI/DDUISettings.h"
#include "Sound/SoundBase.h"

namespace
{
	// 스타일 가이드의 Hex(sRGB) 값을 UMG가 쓰는 Linear 색으로 변환
	FLinearColor HexToLinear(const TCHAR* Hex)
	{
		return FLinearColor(FColor::FromHex(Hex));
	}
}

UDDUIStyle::UDDUIStyle()
{
	// 에셋을 만들지 않아도 동작하도록 스타일 가이드 값을 기본값으로 둔다
	Background   = HexToLinear(TEXT("141833"));
	Panel        = HexToLinear(TEXT("232A55"));
	PanelRaised  = HexToLinear(TEXT("343D78"));
	Outline      = HexToLinear(TEXT("0B0D1F"));
	TextMain     = HexToLinear(TEXT("FFFFFF"));
	TextSub      = HexToLinear(TEXT("A9B0E0"));
	Accent       = HexToLinear(TEXT("FFC83D"));
	Highlight    = HexToLinear(TEXT("36D1F2"));
	DisabledFill = HexToLinear(TEXT("3A4174"));
	DisabledText = HexToLinear(TEXT("8890C4"));
	DimColor     = FLinearColor(Outline.R, Outline.G, Outline.B, 0.72f);

	const FLinearColor DarkText = HexToLinear(TEXT("141833"));
	ButtonColors.Add(EDDButtonStyle::Primary,   FDDButtonColors(HexToLinear(TEXT("FFC83D")), DarkText));
	ButtonColors.Add(EDDButtonStyle::Secondary, FDDButtonColors(HexToLinear(TEXT("36D1F2")), DarkText));
	ButtonColors.Add(EDDButtonStyle::Neutral,   FDDButtonColors(HexToLinear(TEXT("343D78")), TextMain));
	ButtonColors.Add(EDDButtonStyle::Danger,    FDDButtonColors(HexToLinear(TEXT("FF5A6E")), DarkText));
}

const UDDUIStyle* UDDUIStyle::Get()
{
	const UDDUISettings* Settings = GetDefault<UDDUISettings>();
	if (Settings && !Settings->UIStyle.IsNull())
	{
		if (const UDDUIStyle* StyleAsset = Settings->UIStyle.LoadSynchronous())
		{
			return StyleAsset;
		}
	}

	// 에셋 지정이 없으면 생성자 기본값을 가진 CDO 사용
	return GetDefault<UDDUIStyle>();
}

FSlateBrush UDDUIStyle::MakeRoundedBrush(const FLinearColor& Fill, float RadiusOverride) const
{
	const float Radius = RadiusOverride >= 0.f ? RadiusOverride : CornerRadius;

	// 이미지 없이 Slate가 직접 그리는 둥근 사각형 + 외곽선
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(Fill);
	Brush.OutlineSettings = FSlateBrushOutlineSettings(
		FVector4(Radius, Radius, Radius, Radius),
		FSlateColor(Outline),
		OutlineWidth);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	return Brush;
}

FSlateBrush UDDUIStyle::MakeOutlineBrush(const FLinearColor& OutlineColor, float Width, float RadiusOverride) const
{
	const float Radius = RadiusOverride >= 0.f ? RadiusOverride : CornerRadius;

	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(FLinearColor::Transparent);
	Brush.OutlineSettings = FSlateBrushOutlineSettings(
		FVector4(Radius, Radius, Radius, Radius),
		FSlateColor(OutlineColor),
		Width);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	return Brush;
}