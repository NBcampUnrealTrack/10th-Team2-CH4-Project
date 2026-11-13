#include "UI/DDLobbyWidget.h"
#include "UI/DDPlayerListWidget.h"
#include "System/DDLobbyGameState.h"
#include "System/DDLobbyPlayerState.h"
#include "Components/TextBlock.h"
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
    TArray<FDDPlayerListEntry> Entries;
    int32 ReadyCount = 0;

    if (const ADDLobbyGameState* LobbyGameState = GetWorld()->GetGameState<ADDLobbyGameState>())
    {
        const APlayerState* HostPlayerState = LobbyGameState->GetHostPlayerState();
        for (const APlayerState* PlayerState : LobbyGameState->PlayerArray)
        {
            const ADDLobbyPlayerState* LobbyPlayerState = Cast<ADDLobbyPlayerState>(PlayerState);
            if (!LobbyPlayerState)
            {
                continue;
            }

            FDDPlayerListEntry& Entry = Entries.AddDefaulted_GetRef();
            Entry.PlayerName = LobbyPlayerState->GetPlayerName();
            Entry.bIsHost = (LobbyPlayerState == HostPlayerState);

            if (LobbyPlayerState->IsLobbyReady())
            {
                Entry.StatusText = LOCTEXT("Ready", "준비 완료");
                ++ReadyCount;
            }
        }
    }
    PlayerList->SetEntries(Entries);

    // 하단 안내: 내 준비 상태 + 전체 준비 인원
    const APlayerController* PlayerController = GetOwningPlayer();
    const ADDLobbyPlayerState* MyPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDLobbyPlayerState>() : nullptr;
    const bool bMyReady = MyPlayerState && MyPlayerState->IsLobbyReady();
    const ADDLobbyGameState* LobbyGameState = GetWorld()->GetGameState<ADDLobbyGameState>();
    const float CountdownEndTime = LobbyGameState ? LobbyGameState->GetStartCountdownEndTime() : -1.f;

    if (CountdownEndTime >= 0.f)
    {
        // 카운트다운 중
        const int32 RemainingSeconds = FMath::Max(0,
            FMath::CeilToInt(CountdownEndTime - LobbyGameState->GetServerWorldTimeSeconds()));
        ActionHintText->SetText(FText::Format(
            LOCTEXT("Countdown", "{0}초 후 시작 · [F] 준비 취소"), FText::AsNumber(RemainingSeconds)));
    }
    else
    {
        // 기존: "[F] 준비 (n / m)" / "[F] 준비 취소 (n / m)"
        ActionHintText->SetText(FText::Format(
            bMyReady ? LOCTEXT("CancelReady", "[F] 준비 취소 ({0} / {1})") : LOCTEXT("SetReady", "[F] 준비 ({0} / {1})"),
            FText::AsNumber(ReadyCount),
            FText::AsNumber(Entries.Num())));
    }
}

#undef LOCTEXT_NAMESPACE