#include "UI/DDHUDWidget.h"
#include "UI/DDPlayerListWidget.h"
#include "UI/DDUITypes.h"
#include "System/DDGameState.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDHUD"

void UDDHUDWidget::BindData()
{
    Super::BindData();

    ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>();
    if (!GameState)
    {
        return;
    }

    CachedGameState = GameState;
    RefreshPlayers(GameState->GetMatchData());
    MatchStateHandle = GameState->OnMatchStateChanged.AddUObject(this, &UDDHUDWidget::HandleMatchStateChanged);
}

void UDDHUDWidget::UnbindData()
{
    if (CachedGameState.IsValid())
    {
        CachedGameState->OnMatchStateChanged.Remove(MatchStateHandle);
    }
    CachedGameState.Reset();
    Super::UnbindData();
}

void UDDHUDWidget::HandleMatchStateChanged(const FMatchStateData& MatchData)
{
    RefreshPlayers(MatchData);
}

void UDDHUDWidget::RefreshPlayers(const FMatchStateData& MatchData)
{
    TArray<FPlayerMatchResult> Players = MatchData.Players;

    // 생존자 먼저 (이름순), 탈락자는 순위가 높은(늦게 떨어진) 사람부터
    Players.Sort([](const FPlayerMatchResult& Left, const FPlayerMatchResult& Right)
    {
        if (Left.bEliminated != Right.bEliminated)
        {
            return !Left.bEliminated;
        }
        if (Left.bEliminated && Left.Rank != Right.Rank)
        {
            return Left.Rank < Right.Rank;
        }
        return Left.PlayerName < Right.PlayerName;
    });

    TArray<FDDPlayerListEntry> Entries;
    for (const FPlayerMatchResult& Player : Players)
    {
        FDDPlayerListEntry& Entry = Entries.AddDefaulted_GetRef();
        Entry.PlayerName = Player.PlayerName;
        Entry.bDimmed = Player.bEliminated;

        if (Player.bDisconnected)
        {
            Entry.StatusText = LOCTEXT("Disconnected", "연결 끊김");
        }
        else if (Player.bEliminated && Player.Rank != INDEX_NONE)
        {
            Entry.StatusText = FText::Format(LOCTEXT("Rank", "{0}위"), FText::AsNumber(Player.Rank));
        }
    }
    PlayerList->SetEntries(Entries);

    //if (AliveCountText)
    //{
    //    AliveCountText->SetText(FText::Format(LOCTEXT("AliveCount", "생존 {0} / {1}"),
    //        FText::AsNumber(MatchData.AlivePlayerCount), FText::AsNumber(Players.Num())));
    //}
}

#undef LOCTEXT_NAMESPACE