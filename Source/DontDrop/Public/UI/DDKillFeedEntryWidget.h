#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDKillFeedEntryWidget.generated.h"

class UTextBlock;
struct FDDKillLogEntry;

UCLASS(Abstract)
class DONTDROP_API UDDKillFeedEntryWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetEntry(const FDDKillLogEntry& Entry);

protected:
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> MessageText;
};