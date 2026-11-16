#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDWaitingWidget.generated.h"

class UTextBlock;
class ADDGameState;
struct FMatchStateData;

UCLASS(Abstract)
class DONTDROP_API UDDWaitingWidget : public UDDBaseWidget
{
	GENERATED_BODY()
	
protected:
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ArrivalText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> CountdownText;

private:
    void HandleMatchStateChanged(const FMatchStateData& MatchData);
    void UpdateArrival(const FMatchStateData& MatchData);
    void UpdateCountdown();

    TWeakObjectPtr<ADDGameState> CachedGameState;
    FDelegateHandle MatchStateHandle;
    FTimerHandle CountdownTimerHandle;
};