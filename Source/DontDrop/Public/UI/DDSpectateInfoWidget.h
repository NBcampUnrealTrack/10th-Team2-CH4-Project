#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDSpectateInfoWidget.generated.h"

class UTextBlock;

UCLASS(Abstract)
class DONTDROP_API UDDSpectateInfoWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> TargetNameText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> SwitchHintText;

private:
    void RefreshTarget();

    FTimerHandle RefreshTimerHandle;
};