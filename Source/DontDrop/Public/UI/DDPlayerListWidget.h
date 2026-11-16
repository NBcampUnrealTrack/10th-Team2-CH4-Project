#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDUITypes.h"
#include "DDPlayerListWidget.generated.h"

class UPanelWidget;
class UDDPlayerListRowWidget;

UCLASS(Abstract)
class DONTDROP_API UDDPlayerListWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    void SetEntries(const TArray<FDDPlayerListEntry>& Entries);

protected:
    virtual void NativeOnInitialized() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> RowPanel;

    // WBP의 Class Defaults에서 WBP_PlayerListRow 지정
    UPROPERTY(EditDefaultsOnly, Category = "PlayerList")
    TSubclassOf<UDDPlayerListRowWidget> RowClass;

private:
    UPROPERTY()
    TArray<TObjectPtr<UDDPlayerListRowWidget>> Rows;
};
