#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDLobbyWidget.generated.h"

class UUniformGridPanel;
class UDDLobbyPlayerSlotWidget;

UCLASS(Abstract)
class DONTDROP_API UDDLobbyWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 슬롯 8개 생성 (한 번)
    virtual void BindData() override;              // 목록 갱신 타이머 시작
    virtual void UnbindData() override;            // 타이머 정리

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UUniformGridPanel> PlayerListPanel;

    // WBP의 Class Defaults에서 WBP_LobbyPlayerSlot 지정
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    TSubclassOf<UDDLobbyPlayerSlotWidget> PlayerSlotClass;

    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    int32 SlotColumns = 4;

    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    float RefreshInterval = 0.5f;

private:
    void CreatePlayerSlots();
    void RefreshPlayerSlots();   // TODO: 로비 GameState를 만들면 이벤트 방식으로 변경

    UPROPERTY()
    TArray<TObjectPtr<UDDLobbyPlayerSlotWidget>> PlayerSlots;

    FTimerHandle RefreshTimerHandle;
};
