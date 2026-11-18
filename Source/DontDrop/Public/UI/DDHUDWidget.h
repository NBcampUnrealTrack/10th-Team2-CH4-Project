#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDHUDWidget.generated.h"

class UTextBlock;
class UDDPlayerListWidget;
class ADDGameState;
struct FMatchStateData;

UCLASS(Abstract)
class DONTDROP_API UDDHUDWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UDDPlayerListWidget> PlayerList;

    //UPROPERTY(meta = (BindWidgetOptional))
    //TObjectPtr<UTextBlock> AliveCountText;

private:
    void HandleMatchStateChanged(const FMatchStateData& MatchData);
    void RefreshPlayers(const FMatchStateData& MatchData);

    TWeakObjectPtr<ADDGameState> CachedGameState;
    FDelegateHandle MatchStateHandle;
};
