// DDSliderRowWidget.h
// 설정 한 줄: 이름 | 슬라이더 | 숫자 (WBP_DDSliderRow의 부모).
// 볼륨 3개, 마우스 감도가 같이 쓴다. 슬라이더 모양은 WBP_DDSliderRow에서 한 번만 꾸민다.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDSliderRowWidget.generated.h"

class USizeBox;
class USlider;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDDSliderValueChanged, float, NewValue);

UCLASS(Abstract)
class DONTDROP_API UDDSliderRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 사용자가 슬라이더를 움직였다 (기능 구현 때 여기에 연결) */
	UPROPERTY(BlueprintAssignable, Category = "DD|SliderRow")
	FOnDDSliderValueChanged OnValueChanged;

	/** 저장된 값 불러올 때 사용. OnValueChanged는 보내지 않는다 */
	UFUNCTION(BlueprintCallable, Category = "DD|SliderRow")
	void SetValue(float InValue);

	UFUNCTION(BlueprintPure, Category = "DD|SliderRow")
	float GetValue() const { return CurrentValue; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;

	UPROPERTY(EditAnywhere, Category = "DD|SliderRow")
	FText LabelText = FText::FromString(TEXT("Label"));

	UPROPERTY(EditAnywhere, Category = "DD|SliderRow")
	float MinValue = 0.f;

	UPROPERTY(EditAnywhere, Category = "DD|SliderRow")
	float MaxValue = 100.f;

	UPROPERTY(EditAnywhere, Category = "DD|SliderRow", meta = (ClampMin = "0"))
	float StepSize = 1.f;

	UPROPERTY(EditAnywhere, Category = "DD|SliderRow")
	float DefaultValue = 80.f;

	/** 이름 칸 너비. 여러 줄의 슬라이더 시작 위치를 맞춘다 */
	UPROPERTY(EditAnywhere, Category = "DD|SliderRow", meta = (ClampMin = "0"))
	float LabelWidth = 110.f;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<USizeBox> SizeBox_Label;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_Label;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<USlider> Slider_Value;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_Value;

private:
	UFUNCTION()
	void HandleSliderChanged(float NewValue);

	void UpdateValueText();

	float CurrentValue = 0.f;
	bool bUpdatingSlider = false;
};
