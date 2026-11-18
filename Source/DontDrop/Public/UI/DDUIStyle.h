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

	/**
	* 둥근 모서리 + 외곽선 브러시. 버튼, 패널, 카드, 키캡이 같이 쓴다.
	* RadiusOverride가 0 이상이면 CornerRadius 대신 그 값을 쓴다 (키캡, 배지처럼 작은 부품)
	*/
	FSlateBrush MakeRoundedBrush(const FLinearColor& Fill, float RadiusOverride = -1.f) const;

	/** 바탕은 투명하고 외곽선만 있는 브러시. 장비 카드의 선택 테두리처럼 위에 겹쳐 그릴 때 쓴다 */
	FSlateBrush MakeOutlineBrush(const FLinearColor& OutlineColor, float Width, float RadiusOverride = -1.f) const;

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

	/** 팝업 뒤를 덮는 어두운 배경 (알파 포함) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Color")
	FLinearColor DimColor;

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

	/** 키캡, 배지 같은 작은 부품의 모서리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float SmallCornerRadius = 9.f;

	/** 키캡 바닥 그림자 두께 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float SmallShadowOffset = 4.f;

	/** 팝업 패널처럼 큰 판의 모서리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float PanelCornerRadius = 24.f;

	/** 팝업 패널 바닥 그림자 두께 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float PanelShadowOffset = 10.f;

	/** 호버 시 위로 뜨는 거리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float HoverLift = 3.f;

	/** 누를 때 아래로 눌리는 거리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float PressSink = 4.f;

	// ───────── 모션 ─────────
	/** 팝업 등장 시간 (스타일 가이드: 0.15초) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = "0.01"))
	float PopupOpenDuration = 0.15f;

	/** 팝업 등장 시작 크기 (0.9 → 1.0) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float PopupOpenStartScale = 0.9f;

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