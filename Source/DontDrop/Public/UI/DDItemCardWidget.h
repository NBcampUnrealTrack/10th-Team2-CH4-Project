// DDItemCardWidget.h
// 장비 카드 (WBP_DDItemCard의 부모). 아이콘 + 이름 + 한 줄 설명.
// 선택되면 하늘색 테두리 + 위로 들림 + 체크 배지, 장착 중이면 "장착 중" 배지.
// 선택 상태는 카드가 정하지 않는다. 클릭을 알리면 장비 팝업이 정해서 SetSelected로 알려준다.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDItemCardWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class UOverlay;
class USizeBox;
class UTextBlock;
class UTexture2D;
class UDDUIStyle;

/**
* 카드에 보여줄 정보만 담은 UI용 구조체.
* 장비 데이터(무기/방어구 클래스, 데이터 테이블)를 카드가 직접 알지 않도록 장비 팝업이 이 형태로 바꿔서 넘긴다.
*/
USTRUCT(BlueprintType)
struct FDDItemCardData
{
	GENERATED_BODY()

	/** 장비 구분용 ID. 클릭 결과를 장비 시스템에 돌려줄 때 쓴다 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DD|ItemCard")
	FName ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DD|ItemCard")
	FText DisplayName;

	//UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DD|ItemCard")
	//FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DD|ItemCard")
	TObjectPtr<UTexture2D> Icon;
};

class UDDItemCardWidget;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDDItemCardClicked, UDDItemCardWidget*, ClickedCard);

UCLASS(Abstract)
class DONTDROP_API UDDItemCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "DD|ItemCard")
	FOnDDItemCardClicked OnCardClicked;

	UFUNCTION(BlueprintCallable, Category = "DD|ItemCard")
	void SetCardData(const FDDItemCardData& InData);

	UFUNCTION(BlueprintPure, Category = "DD|ItemCard")
	const FDDItemCardData& GetCardData() const { return CardData; }

	UFUNCTION(BlueprintCallable, Category = "DD|ItemCard")
	void SetSelected(bool bInSelected);

	UFUNCTION(BlueprintCallable, Category = "DD|ItemCard")
	void SetEquipped(bool bInEquipped);

	UFUNCTION(BlueprintPure, Category = "DD|ItemCard")
	bool IsSelected() const { return bSelected; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;

	/** 디자이너 미리보기 겸 기본값. 런타임에는 SetCardData로 덮어쓴다 */
	UPROPERTY(EditAnywhere, Category = "DD|ItemCard")
	FDDItemCardData CardData;

	UPROPERTY(EditAnywhere, Category = "DD|ItemCard")
	bool bSelected = false;

	UPROPERTY(EditAnywhere, Category = "DD|ItemCard")
	bool bEquipped = false;

	UPROPERTY(EditAnywhere, Category = "DD|ItemCard")
	FVector2D CardSize = FVector2D(120.f, 140.f);

	UPROPERTY(EditAnywhere, Category = "DD|ItemCard", meta = (ClampMin = "16"))
	float IconSize = 34.f;

	/** 선택 시 위로 들리는 거리 (호버는 스타일의 HoverLift) */
	UPROPERTY(EditAnywhere, Category = "DD|ItemCard", meta = (ClampMin = "0"))
	float SelectedLift = 6.f;

	UPROPERTY(EditAnywhere, Category = "DD|ItemCard", meta = (ClampMin = "1"))
	float SelectedOutlineWidth = 4.f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> SizeBox_Card;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Shadow;

	/** 들어올림 대상. 그림자는 제자리에 두고 몸통만 움직인다 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UOverlay> Overlay_Body;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Btn_Card;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Border_IconBg;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Icon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Name;

	//UPROPERTY(meta = (BindWidget))
	//TObjectPtr<UTextBlock> Txt_Desc;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Border_Selected;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Badge_Check;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_CheckIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> Badge_Equipped;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Equipped;

private:
	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleHovered();

	UFUNCTION()
	void HandleUnhovered();

	void ApplyStyle();
	void ApplyCardData();
	void ApplyState();
	void UpdateLift();

	UPROPERTY(Transient)
	TObjectPtr<const UDDUIStyle> CachedStyle;

	bool bHovered = false;
};