#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDNoticePopupWidget.generated.h"

class UTextBlock;
class UDDButtonWidget;
class UDDPopupFrameWidget;

UCLASS()
class DONTDROP_API UDDNoticePopupWidget : public UDDBaseWidget
{
	GENERATED_BODY()
	
public:
	void SetMessage(const FText& Message);	// 문구 설정

protected:
	virtual void NativeOnInitialized() override;	// 버튼 이벤트 연결

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UDDPopupFrameWidget> Frame;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UDDButtonWidget> ConfirmButton;

	UFUNCTION()
	void HandleCloseRequested();

private:
	UFUNCTION()
	void HandleConfirmClicked();	// 팝업 대기
};
