#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDEquipmentSelectWidget.generated.h"

class UButton;
class UPanelWidget;
class UDataTable;
class UDDEquipmentCardWidget;

UCLASS(Abstract)
class DONTDROP_API UDDEquipmentSelectWidget : public UDDBaseWidget
{
	GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 버튼 연결
    virtual void BindData() override;              // 카드 생성 + 현재 장비 선택

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> WeaponListPanel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> ArmorListPanel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ConfirmButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;

    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    TSubclassOf<UDDEquipmentCardWidget> CardClass;

private:
    void BuildCards(UPanelWidget* Panel, const UDataTable* Table, TArray<TObjectPtr<UDDEquipmentCardWidget>>& OutCards);
    void RefreshSelection();

    void HandleWeaponCardClicked(UDDEquipmentCardWidget* Card);
    void HandleArmorCardClicked(UDDEquipmentCardWidget* Card);

    UFUNCTION() void HandleConfirmClicked();
    UFUNCTION() void HandleCloseClicked();

    UPROPERTY() TArray<TObjectPtr<UDDEquipmentCardWidget>> WeaponCards;
    UPROPERTY() TArray<TObjectPtr<UDDEquipmentCardWidget>> ArmorCards;

    FName SelectedWeaponId;
    FName SelectedArmorId;
};