#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "Combat/ArmorComponent.h"
#include "DDArmorStatusWidget.generated.h"

class UImage;
class UTextBlock;
class APawn;

UCLASS(Abstract)
class DONTDROP_API UDDArmorStatusWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> ArmorNameText;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> HelmetImage;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> ChestImage;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> LegsImage;

    UPROPERTY(EditDefaultsOnly, Category = "DD|Armor")
    FLinearColor IntactColor = FLinearColor::White;

    UPROPERTY(EditDefaultsOnly, Category = "DD|Armor")
    FLinearColor BrokenColor = FLinearColor(0.9f, 0.1f, 0.1f, 1.f);

private:
    UFUNCTION()
    void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

    UFUNCTION()
    void HandleArmorStateChanged(const FArmorSnapshot& State);

    void BindToPawn(APawn* Pawn);
    void UnbindFromArmor();
    void RefreshFromArmor();
    void SetPartColor(UImage* PartImage, bool bBroken) const;

    TWeakObjectPtr<APlayerController> BoundPlayerController;
    TWeakObjectPtr<UArmorComponent> BoundArmor;
    FTimerHandle WaitArmorTimerHandle;
};