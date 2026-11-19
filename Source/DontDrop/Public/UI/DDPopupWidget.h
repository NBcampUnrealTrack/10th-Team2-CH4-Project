#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDPopupWidget.generated.h"

class UDDPopupFrameWidget;

UCLASS(Abstract)
class DONTDROP_API UDDPopupWidget : public UDDBaseWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

	/**
	* 틀의 닫기 버튼, ESC, 바깥 클릭이 여기로 온다.
	* 기본은 RequestClose. 닫기 전에 할 일이 있는 팝업(예: 장비 선택 되돌리기)만 오버라이드한다.
	*/
	UFUNCTION()
	virtual void HandleCloseRequested();

	/** 취소 / 확인 버튼처럼 팝업 안에서 닫을 때도 이 함수를 쓴다 → 닫는 경로가 하나로 모인다 */
	void RequestClose();

	/** 모든 팝업 WBP의 루트에 WBP_DDPopupFrame을 놓고 이름을 Frame으로 한다 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UDDPopupFrameWidget> Frame;
};