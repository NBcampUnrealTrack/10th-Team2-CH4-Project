#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDNoticePopupWidget.generated.h"

class UTextBlock;
class UButton;

UCLASS()
class DONTDROP_API UDDNoticePopupWidget : public UDDBaseWidget
{
	GENERATED_BODY()
	
public:
	void SetMessage(const FText& Message);	// 문구 설정

protected:
	virtual void NativeOnInitialized() override;	// 버튼 이벤트 연결

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ConfirmButton;

private:
	UFUNCTION()
	void HandleConfirmClicked();	// 팝업 대기
};
