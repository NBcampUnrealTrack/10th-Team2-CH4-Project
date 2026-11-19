#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDUIStyle.h"
#include "DDButtonWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDDButtonClicked);

UCLASS(Abstract)
class DONTDROP_API UDDButtonWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "DD|Button")
	FOnDDButtonClicked OnClicked;

	UFUNCTION(BlueprintCallable, Category = "DD|Button")
	void SetLabel(const FText& InText);

	UFUNCTION(BlueprintCallable, Category = "DD|Button")
	void SetButtonStyle(EDDButtonStyle InStyle);

	UFUNCTION(BlueprintCallable, Category = "DD|Button")
	void SetButtonEnabled(bool bInEnabled);

	UFUNCTION(BlueprintPure, Category = "DD|Button")
	bool IsButtonEnabled() const { return bButtonEnabled; }

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeOnInitialized() override;

	UPROPERTY(EditAnywhere, Category = "DD|Button")
	FText LabelText = FText::FromString(TEXT("Button"));

	UPROPERTY(EditAnywhere, Category = "DD|Button")
	EDDButtonStyle ButtonStyle = EDDButtonStyle::Primary;

	/** 메인 메뉴 28, 팝업 22~24, 목록 줄 18 */
	UPROPERTY(EditAnywhere, Category = "DD|Button", meta = (ClampMin = "10", ClampMax = "72"))
	int32 FontSize = 28;

	UPROPERTY(EditAnywhere, Category = "DD|Button")
	bool bButtonEnabled = true;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Shadow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Btn_Main;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Label;

private:
	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleHovered();

	UFUNCTION()
	void HandleUnhovered();

	UFUNCTION()
	void HandlePressed();

	UFUNCTION()
	void HandleReleased();

	/** 스타일 에셋 값을 버튼, 그림자, 글자에 반영 */
	void ApplyStyle();

	/** 버튼 몸통만 위아래로 움직인다. 그림자는 제자리 → 떠오름 / 눌림 표현 */
	void SetLift(float OffsetY);

	UPROPERTY(Transient)
	TObjectPtr<const UDDUIStyle> CachedStyle;

	bool bHovered = false;
};