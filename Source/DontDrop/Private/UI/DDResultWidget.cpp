#include "UI/DDResultWidget.h"
#include "UI/DDResultTeamPanelWidget.h"
#include "System/DDGameState.h"   // 실제 경로에 맞게
#include "Components/TextBlock.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDResult"

void UDDResultWidget::BindData()
{
    Super::BindData();

    ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>();
    if (!GameState)
    {
        return;
    }

    CachedGameState = GameState;
    ApplyResult(GameState->GetMatchData());   // ① Get: 지금 결과로 한 번
    MatchStateHandle = GameState->OnMatchStateChanged.AddUObject(
        this, &UDDResultWidget::HandleMatchStateChanged);   // ② 결과가 늦게 확정되면 다시 그림

    UpdateCountdown();
    GetWorld()->GetTimerManager().SetTimer(
        CountdownTimerHandle, this, &UDDResultWidget::UpdateCountdown, 0.2f, true);
}

void UDDResultWidget::UnbindData()
{
    if (CachedGameState.IsValid())
    {
        CachedGameState->OnMatchStateChanged.Remove(MatchStateHandle);
    }
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(CountdownTimerHandle);
    }
    Super::UnbindData();
}

void UDDResultWidget::HandleMatchStateChanged(const FMatchStateData& MatchData)
{
    ApplyResult(MatchData);
}

void UDDResultWidget::ApplyResult(const FMatchStateData& MatchData)
{
    const FMatchResult& Result = MatchData.Result;

    // 확정 결과의 목록을 쓰고, 비어 있으면 진행 중 목록으로 대체
    TArray<FPlayerMatchResult> Players = Result.Players.IsEmpty() ? MatchData.Players : Result.Players;

    // Rank 오름차순 (미확정 INDEX_NONE은 맨 뒤)
    Players.Sort([](const FPlayerMatchResult& Left, const FPlayerMatchResult& Right)
    {
        const int32 LeftRank = (Left.Rank == INDEX_NONE) ? MAX_int32 : Left.Rank;
        const int32 RightRank = (Right.Rank == INDEX_NONE) ? MAX_int32 : Right.Rank;
        return LeftRank < RightRank;
    });

    // 제목: 무승부 / 승자 이름 / 승자를 못 찾으면 "경기 종료"
    FText Title = LOCTEXT("MatchEnd", "경기 종료");
    if (Result.bDraw)
    {
        Title = LOCTEXT("Draw", "무승부");
    }
    else
    {
        for (const FPlayerMatchResult& Player : Players)
        {
            if (Player.PlayerId == Result.WinnerPlayerId)
            {
                Title = FText::Format(LOCTEXT("Winner", "{0} 승리!"), FText::FromString(Player.PlayerName));
                break;
            }
        }
    }

    // 개인전 MVP: 순위 패널 하나만 사용
    Team2Panel->SetVisibility(ESlateVisibility::Collapsed);

    Team1Panel->SetTeamResult(Title);
    Team1Panel->ClearPlayers();
    for (const FPlayerMatchResult& Player : Players)
    {
        Team1Panel->AddPlayer(Player.Rank, Player.PlayerName, Player.bDisconnected);
    }
}

void UDDResultWidget::UpdateCountdown()
{
    const ADDGameState* GameState = CachedGameState.Get();
    if (!GameState)
    {
        return;
    }

    const float PhaseEndServerTime = GameState->GetMatchData().PhaseEndServerTime;
    if (PhaseEndServerTime < 0.f)
    {
        CountdownText->SetVisibility(ESlateVisibility::Collapsed);   // 복귀 시각 없음
        return;
    }

    const double RemainingSeconds = PhaseEndServerTime - GameState->GetServerWorldTimeSeconds();
    const int32 DisplaySeconds = FMath::Max(0, FMath::CeilToInt(RemainingSeconds));

    CountdownText->SetVisibility(ESlateVisibility::Visible);
    CountdownText->SetText(FText::Format(LOCTEXT("Countdown", "{0}초 후 로비로 이동"), FText::AsNumber(DisplaySeconds)));
}

#undef LOCTEXT_NAMESPACE