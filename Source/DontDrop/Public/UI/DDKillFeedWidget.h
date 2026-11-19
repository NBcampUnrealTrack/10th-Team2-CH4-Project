#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDKillFeedWidget.generated.h"

class UPanelWidget;
class UDDKillFeedEntryWidget;
struct FDDKillLogEntry;

UCLASS(Abstract)
class DONTDROP_API UDDKillFeedWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UPanelWidget> EntryPanel;

    UPROPERTY(EditDefaultsOnly, Category = "DD|KillFeed")
    TSubclassOf<UDDKillFeedEntryWidget> EntryClass;

    // 한 줄이 보이는 시간 (마지막 FadeDuration 동안 서서히 사라짐)
    UPROPERTY(EditDefaultsOnly, Category = "DD|KillFeed", meta = (ClampMin = "1.0", Units = "s"))
    float EntryLifetime = 5.f;

    UPROPERTY(EditDefaultsOnly, Category = "DD|KillFeed", meta = (ClampMin = "0.0", Units = "s"))
    float FadeDuration = 0.5f;

    // 줄 사이 간격
    UPROPERTY(EditDefaultsOnly, Category = "DD|KillFeed", meta = (ClampMin = "0.0"))
    float EntrySpacing = 8.f;

private:
    void HandleKillLogAdded(const FDDKillLogEntry& Entry);
    void AddEntry(const FDDKillLogEntry& Entry);
    void UpdateEntries();

    struct FActiveEntry
    {
        TWeakObjectPtr<UDDKillFeedEntryWidget> Widget;
        double CreatedTime = 0.0;
    };
    TArray<FActiveEntry> ActiveEntries;

    FDelegateHandle KillLogHandle;
    FTimerHandle UpdateTimerHandle;
};