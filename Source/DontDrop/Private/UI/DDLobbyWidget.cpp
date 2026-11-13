// DDLobbyWidget.cpp
#include "UI/DDLobbyWidget.h"
#include "UI/DDPlayerListWidget.h"
#include "System/DDLobbyGameMode.h"
#include "Components/TextBlock.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDLobby"

void UDDLobbyWidget::BindData()
{
    Super::BindData();

    RefreshLobby();
    GetWorld()->GetTimerManager().SetTimer(
        RefreshTimerHandle, this, &UDDLobbyWidget::RefreshLobby, RefreshInterval, true);
}

void UDDLobbyWidget::UnbindData()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimerHandle);
    }
    Super::UnbindData();
}

void UDDLobbyWidget::RefreshLobby()
{
    // 플레이어 목록 (Todo: 호스트, 준비 표시)
    TArray<FDDPlayerListEntry> Entries;
    if (const AGameStateBase* GameState = GetWorld()->GetGameState())
    {
        for (const APlayerState* PlayerState : GameState->PlayerArray)
        {
            if (PlayerState)
            {
                Entries.AddDefaulted_GetRef().PlayerName = PlayerState->GetPlayerName();
            }
        }
    }
    PlayerList->SetEntries(Entries);

    // 하단 안내 (임시: 호스트는 F로 시작)
    const bool bIsHost = GetWorld()->GetAuthGameMode<ADDLobbyGameMode>() != nullptr;
    ActionHintText->SetText(bIsHost
        ? LOCTEXT("HostStart", "[F] 게임 시작")
        : LOCTEXT("WaitHost", "호스트가 시작하기를 기다리는 중"));
}

#undef LOCTEXT_NAMESPACE