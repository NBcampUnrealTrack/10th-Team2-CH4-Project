#include "UI/DDLobbyWidget.h"
#include "UI/DDLobbyPlayerSlotWidget.h"
#include "UI/DDUISubsystem.h"
#include "System/DDGameInstance.h"
#include "System/DDLobbyGameMode.h"
#include "Components/Button.h"
#include "Components/UniformGridPanel.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDLobby"

namespace
{
    void SetVisibleIfValid(UWidget* Widget, bool bVisible)
    {
        if (Widget)
        {
            Widget->SetVisibility(bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        }
    }

    void DisableIfValid(UWidget* Widget)
    {
        if (Widget)
        {
            Widget->SetIsEnabled(false);
        }
    }
}

void UDDLobbyWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    CreatePlayerSlots();
    SetupButtonsForRole();
    StartButton->OnClicked.AddDynamic(this, &UDDLobbyWidget::HandleStartClicked);
    LeaveButton->OnClicked.AddDynamic(this, &UDDLobbyWidget::HandleLeaveClicked);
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

void UDDLobbyWidget::SetupButtonsForRole()
{
    // GameMode는 서버(호스트)에만 존재 → 있으면 호스트
    const bool bIsHost = GetWorld()->GetAuthGameMode<ADDLobbyGameMode>() != nullptr;

    SetVisibleIfValid(StartButton, bIsHost);
    SetVisibleIfValid(WaitingText, !bIsHost);

    // 최소 로비: 준비 / 장비는 아직 없음
    SetVisibleIfValid(ReadyButton, false);
    SetVisibleIfValid(ReadyCountText, false);
    DisableIfValid(ChangeEquipmentButton);
    //DisableIfValid(LeaveButton);
}

void UDDLobbyWidget::HandleStartClicked()
{
    ADDLobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ADDLobbyGameMode>();
    if (!LobbyGameMode)
    {
        return;
    }

    StartButton->SetIsEnabled(false);
    if (!LobbyGameMode->StartGame())
    {
        StartButton->SetIsEnabled(true);
        if (UDDUISubsystem* UISubsystem = GetUISubsystem())
        {
            UISubsystem->ShowNotice(LOCTEXT("StartFailed", "게임을 시작할 수 없어요. 참가자가 2명 이상인지 확인해 주세요"));
        }
    }
}

void UDDLobbyWidget::HandleLeaveClicked()
{
    LeaveButton->SetIsEnabled(false);   // 중복 클릭 방지
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->LeaveSession();
    }
}

#undef LOCTEXT_NAMESPACE