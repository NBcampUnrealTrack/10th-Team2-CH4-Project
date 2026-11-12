#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDLobbyWidget.generated.h"

class UUniformGridPanel;
class UDDLobbyPlayerSlotWidget;
class UButton;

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

protected:
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> StartButton;

    // 최소 로비에서 숨기거나 막을 부분
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ReadyButton;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ReadyCountText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ChangeEquipmentButton;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> LeaveButton;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> WaitingText;   // 참가자용 안내


private:
    void CreatePlayerSlots();
    void RefreshPlayerSlots();   // TODO: 로비 GameState를 만들면 이벤트 방식으로 변경

    UPROPERTY()
    TArray<TObjectPtr<UDDLobbyPlayerSlotWidget>> PlayerSlots;

    FTimerHandle RefreshTimerHandle;

    void SetupButtonsForRole();   // 호스트 / 참가자에 맞게 버튼 구성

    UFUNCTION()
    void HandleStartClicked();

    UFUNCTION()
    void HandleLeaveClicked();
};
