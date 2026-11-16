#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDLobbyWidget.generated.h"

class UTextBlock;
class UDDPlayerListWidget;

UCLASS(Abstract)
class DONTDROP_API UDDLobbyWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDPlayerListWidget> PlayerList;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ActionHintText;   // 하단 안내

    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    float RefreshInterval = 0.2f;

private:
    void RefreshLobby();   // TODO: 로비 GameState 알림 방식으로 변경

    FTimerHandle RefreshTimerHandle;
};