// DDKeyHintWidget.h
// 키캡 + 행동 안내 ("[F] 준비하기"). WBP_DDKeyHint의 부모.
// 키 입력은 받지 않는다. 입력은 PlayerController가 받고, 위젯은 보여주기만 한다.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDKeyHintWidget.generated.h"

class UBorder;
class UImage;
class USizeBox;
class UTextBlock;
class UDDUIStyle;

UCLASS(Abstract)
class DONTDROP_API UDDKeyHintWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "DD|KeyHint")
	void SetKeyText(const FText& InText);

	/** 예: 준비 상태가 바뀌면 "준비하기" ↔ "준비 취소" */
	UFUNCTION(BlueprintCallable, Category = "DD|KeyHint")
	void SetActionText(const FText& InText);

	/** 지금 해야 할 행동이면 노랑, 아니면 흰색 */
	UFUNCTION(BlueprintCallable, Category = "DD|KeyHint")
	void SetHighlighted(bool bInHighlighted);

	/** 키를 눌렀을 때 키캡이 잠깐 눌리는 연출. 키 입력을 받은 쪽이 부른다 */
	UFUNCTION(BlueprintCallable, Category = "DD|KeyHint")
	void PlayPressFeedback();

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeDestruct() override;

	/** 키캡 글자. F, E, ESC, Tab */
	UPROPERTY(EditAnywhere, Category = "DD|KeyHint")
	FText KeyText = FText::FromString(TEXT("F"));

	UPROPERTY(EditAnywhere, Category = "DD|KeyHint")
	FText ActionText = FText::FromString(TEXT("Action"));

	/** 끄면 키캡만 표시 (장비 팝업의 "[E] [ESC] 닫기"처럼 키캡 여러 개 + 글자 하나) */
	UPROPERTY(EditAnywhere, Category = "DD|KeyHint")
	bool bShowAction = true;

	UPROPERTY(EditAnywhere, Category = "DD|KeyHint")
	bool bHighlighted = false;

	/** 키캡 한 변 (최소 너비 겸 높이). HUD 38, 팝업 하단 32 */
	UPROPERTY(EditAnywhere, Category = "DD|KeyHint", meta = (ClampMin = "20", ClampMax = "80"))
	float KeySize = 38.f;

	UPROPERTY(EditAnywhere, Category = "DD|KeyHint", meta = (ClampMin = "10", ClampMax = "48"))
	int32 ActionFontSize = 17;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox_Key;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_KeyShadow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Border_Key;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Key;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Action;

private:
	void ApplyStyle();
	void ApplyActionColor();
	void ReleasePress();

	UPROPERTY(Transient)
	TObjectPtr<const UDDUIStyle> CachedStyle;

	FTimerHandle PressTimerHandle;
};