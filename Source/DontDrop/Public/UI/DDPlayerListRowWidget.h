#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDUITypes.h"
#include "DDPlayerListRowWidget.generated.h"

class UTextBlock;

UCLASS(Abstract)
class DONTDROP_API UDDPlayerListRowWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    void SetEntry(const FDDPlayerListEntry& Entry);

protected:
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerNameText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> HostIcon;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> StatusText;
};
