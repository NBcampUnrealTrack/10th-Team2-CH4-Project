// DDPopupFrameWidget.h
// 팝업 공통 틀 (WBP_DDPopupFrame의 부모).
// 어두운 배경 + 가운데 패널 + 제목 + 닫기 버튼 + 내용 칸(Named Slot) + 등장 애니메이션 + ESC 닫기.
// 각 팝업 WBP는 이 틀을 하나 놓고, Named Slot에 자기 내용만 채운다.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDPopupFrameWidget.generated.h"

class UBorder;
class UImage;
class UOverlay;
class USizeBox;
class UTextBlock;
class UDDButtonWidget;
class UDDUIStyle;

/** 닫기 버튼, ESC, 바깥 클릭 중 하나로 "닫고 싶다"는 요청이 왔다 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDDPopupCloseRequested);

UCLASS(Abstract)
class DONTDROP_API UDDPopupFrameWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 틀은 직접 닫지 않는다. 팝업이 받아서 UI 서브시스템에 CloseTopPopup을 요청한다 */
	UPROPERTY(BlueprintAssignable, Category = "DD|Popup")
	FOnDDPopupCloseRequested OnCloseRequested;

	UFUNCTION(BlueprintCallable, Category = "DD|Popup")
	void SetTitle(const FText& InTitle);
	const FText& GetTitle() const { return TitleText; }

	/**
	* 열릴 때 키보드 포커스를 줄 위젯 (예: 정보 입력 팝업의 이름 칸).
	* 지정하지 않으면 틀 자신이 포커스를 받는다. 어느 쪽이든 ESC는 틀까지 올라온다.
	*/
	UFUNCTION(BlueprintCallable, Category = "DD|Popup")
	void SetInitialFocusTarget(UWidget* InTarget);

	/** 숨겨 두었다가 나중에 보여줄 때, 등장 애니메이션을 처음부터 다시 (예: 결과 창) */
	UFUNCTION(BlueprintCallable, Category = "DD|Popup")
	void PlayOpenAnimation();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UPROPERTY(EditAnywhere, Category = "DD|Popup")
	FText TitleText = FText::FromString(TEXT("Title"));

	/** Notice 520 · NameInput 560 · Settings 640 · SessionList 780 · Equipment 920 */
	UPROPERTY(EditAnywhere, Category = "DD|Popup", meta = (ClampMin = "200"))
	float PanelWidth = 560.f;

	/** 0이면 내용에 맞춤. 세션 목록처럼 높이를 고정할 때만 사용 */
	UPROPERTY(EditAnywhere, Category = "DD|Popup", meta = (ClampMin = "0"))
	float PanelHeight = 0.f;

	UPROPERTY(EditAnywhere, Category = "DD|Popup", meta = (ClampMin = "12", ClampMax = "64"))
	int32 TitleFontSize = 32;

	/** 알림 팝업처럼 확인 버튼으로만 닫게 할 때 끈다 */
	UPROPERTY(EditAnywhere, Category = "DD|Popup")
	bool bShowCloseButton = true;

	UPROPERTY(EditAnywhere, Category = "DD|Popup")
	bool bCloseOnEscape = true;

	/** 패널 바깥(어두운 배경) 클릭으로 닫기 */
	UPROPERTY(EditAnywhere, Category = "DD|Popup")
	bool bCloseOnDimClick = true;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Dim;

	/** 등장 애니메이션 대상 (패널 + 그림자를 같이 키운다) */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UOverlay> Overlay_Panel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_PanelShadow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox_Panel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Border_Panel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Title;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UDDButtonWidget> Btn_Close;

private:
	UFUNCTION()
	void HandleCloseClicked();

	void ApplyStyle();
	void UpdateOpenAnimation(float Alpha);

	UPROPERTY(Transient)
	TObjectPtr<const UDDUIStyle> CachedStyle;

	TWeakObjectPtr<UWidget> InitialFocusTarget;

	float OpenElapsed = 0.f;
	bool bOpening = false;
	bool bPendingFocus = false;
};
