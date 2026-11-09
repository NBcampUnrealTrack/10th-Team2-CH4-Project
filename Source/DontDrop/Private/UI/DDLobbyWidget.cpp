#include "UI/DDLobbyWidget.h"
#include "UI/DDLobbyPlayerSlotWidget.h"
#include "System/DDGameInstance.h"
#include "Components/UniformGridPanel.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

void UDDLobbyWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    CreatePlayerSlots();
}

void UDDLobbyWidget::BindData()
{
    Super::BindData();

    RefreshPlayerSlots();   // 지금 상태로 한 번
    GetWorld()->GetTimerManager().SetTimer(
        RefreshTimerHandle, this, &UDDLobbyWidget::RefreshPlayerSlots, RefreshInterval, true);
}

void UDDLobbyWidget::UnbindData()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimerHandle);
    }
    Super::UnbindData();
}

void UDDLobbyWidget::CreatePlayerSlots()
{
    PlayerListPanel->ClearChildren();   // 디자이너 미리보기 슬롯 제거
    PlayerSlots.Empty();

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    const int32 MaxSlots = GameInstance ? GameInstance->MaxPlayers : 8;

    for (int32 Index = 0; Index < MaxSlots; ++Index)
    {
        UDDLobbyPlayerSlotWidget* PlayerSlot = CreateWidget<UDDLobbyPlayerSlotWidget>(this, PlayerSlotClass);
        if (!PlayerSlot)
        {
            UE_LOG(LogTemp, Warning, TEXT("[LobbyWidget::CreatePlayerSlots] PlayerSlotClass not set"));
            return;
        }

        PlayerListPanel->AddChildToUniformGrid(PlayerSlot, Index / SlotColumns, Index % SlotColumns);
        PlayerSlot->SetEmpty();
        PlayerSlots.Add(PlayerSlot);
    }
}

void UDDLobbyWidget::RefreshPlayerSlots()
{
    const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    const int32 PlayerCount = GameState ? GameState->PlayerArray.Num() : 0;

    //UE_LOG(LogTemp, Log, TEXT("[LobbyWidget::Refresh] %s NetMode:%d Players:%d"),
    //    *GetName(), static_cast<int32>(GetWorld()->GetNetMode()), PlayerCount);

    for (int32 Index = 0; Index < PlayerSlots.Num(); ++Index)
    {
        const APlayerState* PlayerState = (Index < PlayerCount) ? GameState->PlayerArray[Index].Get() : nullptr;
        if (PlayerState)
        {
            PlayerSlots[Index]->SetPlayer(PlayerState->GetPlayerName());
        }
        else
        {
            PlayerSlots[Index]->SetEmpty();
        }
    }
}