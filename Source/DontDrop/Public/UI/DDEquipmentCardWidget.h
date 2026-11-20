#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDEquipmentCardWidget.generated.h"

class UButton;
class UTextBlock;
class UImage;
class UBorder;
class UDDEquipmentCardWidget;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnEquipmentCardClicked, UDDEquipmentCardWidget* /*Card*/);

UCLASS(Abstract)
class DONTDROP_API UDDEquipmentCardWidget : public UDDBaseWidget
{
	GENERATED_BODY()
	
public:
    void SetCard(FName InEquipmentId, const FText& DisplayName);
    void SetSelected(bool bSelected);
    FName GetEquipmentId() const { return EquipmentId; }

    FOnEquipmentCardClicked OnCardClicked;

protected:
    virtual void NativeOnInitialized() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CardButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> SelectedBorder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EquipmentNameText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> EquipmentImage;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> StatText;   // 기획 변경: 이름 + 이미지만

    UPROPERTY(EditDefaultsOnly, Category = "Card")
    FLinearColor SelectedColor = FLinearColor(1.f, 0.8f, 0.2f);

    UPROPERTY(EditDefaultsOnly, Category = "Card")
    FLinearColor NormalColor = FLinearColor(1.f, 1.f, 1.f, 0.f);

private:
    UFUNCTION()
    void HandleCardClicked();

    FName EquipmentId;
};
