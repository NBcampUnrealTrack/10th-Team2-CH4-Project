#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "DDUIStyle.generated.h"

class USoundBase;

/** 버튼 색 종류 (스타일 가이드: 노랑 / 하늘 / 남색 / 코랄) */
UENUM(BlueprintType)
enum class EDDButtonStyle : uint8
{
	Primary		UMETA(DisplayName = "Primary (Yellow)"),
	Secondary	UMETA(DisplayName = "Secondary (Cyan)"),
	Neutral		UMETA(DisplayName = "Neutral (Navy)"),
	Danger		UMETA(DisplayName = "Danger (Coral)")
};

/** 버튼 한 종류의 바탕색과 글자색. 호버/누름 색은 바탕색에서 자동 계산한다 */
USTRUCT(BlueprintType)
struct FDDButtonColors
{
	GENERATED_BODY()

	FDDButtonColors() = default;
	FDDButtonColors(const FLinearColor& InFill, const FLinearColor& InText)
		: Fill(InFill), Text(InText)
	{
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DD|Style")
	FLinearColor Fill = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "DD|Style")
	FLinearColor Text = FLinearColor::Black;
};

UCLASS(BlueprintType)
class DONTDROP_API UDDUIStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UDDUIStyle();

	/** UISettings에 지정된 스타일 에셋을 돌려준다. 지정이 없으면 C++ 기본값(CDO) */
	static const UDDUIStyle* Get();

	/** 둥근 모서리 + 외곽선 브러시. 버튼, 패널, 카드가 같이 쓴다 */
	FSlateBrush MakeRoundedBrush(const FLinearColor& Fill) const;

	// ───────── 색 ─────────
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor Background;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor Panel;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor PanelRaised;

	/** 외곽선과 바닥 그림자 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor Outline;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor TextMain;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor TextSub;

	/** 제목 강조, 호스트 (노랑) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor Accent;

	/** 준비 완료, 선택 테두리 (하늘) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor Highlight;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor DisabledFill;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor DisabledText;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	TMap<EDDButtonStyle, FDDButtonColors> ButtonColors;

	// ───────── 모양 ─────────
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float CornerRadius = 16.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float OutlineWidth = 3.f;

	/** 버튼 바닥 그림자 두께. WBP의 Img_Shadow / Btn_Main 슬롯 Padding과 같은 값으로 맞춘다 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float ShadowOffset = 6.f;

	/** 호버 시 위로 뜨는 거리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float HoverLift = 3.f;

	/** 누를 때 아래로 눌리는 거리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float PressSink = 4.f;

	// ───────── 글꼴 ─────────
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Font")
	FSlateFontInfo TitleFont;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Font")
	FSlateFontInfo ButtonFont;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Font")
	FSlateFontInfo BodyFont;

	// ───────── 사운드 ─────────
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> HoverSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> ClickSound;
};