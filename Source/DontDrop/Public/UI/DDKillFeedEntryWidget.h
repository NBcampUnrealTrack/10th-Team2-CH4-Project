#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDKillFeedEntryWidget.generated.h"

class UBorder;
class UTextBlock;
struct FDDKillLogEntry;

// 낙사 알림 한 줄: [떨어뜨린 사람] → [떨어진 사람]   [낙사]
//   혼자 떨어짐: [떨어진 사람]  [낙사] / 연결 끊김: [떨어진 사람]  [연결 끊김]
// 내 이름은 하늘색으로 강조한다.
UCLASS(Abstract)
class DONTDROP_API UDDKillFeedEntryWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetEntry(const FDDKillLogEntry& Entry);

protected:
    virtual void NativePreConstruct() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Entry;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> VictimText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> KillerText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> ArrowText;   // "→"
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Tag;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> TagText;

private:
    FLinearColor GetNameColor(const FString& Name) const;
};