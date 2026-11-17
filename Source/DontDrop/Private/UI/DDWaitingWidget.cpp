#include "UI/DDWaitingWidget.h"
#include "System/DDGameState.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDWaiting"

void UDDWaitingWidget::BindData()
{
    Super::BindData();

    ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>();
    if (!GameState)
    {
        return;
    }

    CachedGameState = GameState;
    UpdateArrival(GameState->GetMatchData());
    MatchStateHandle = GameState->OnMatchStateChanged.AddUObject(this, &UDDWaitingWidget::HandleMatchStateChanged);

    UpdateCountdown();
    GetWorld()->GetTimerManager().SetTimer(CountdownTimerHandle, this, &UDDWaitingWidget::UpdateCountdown, 0.2f, true);
}

void UDDWaitingWidget::UnbindData()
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

void UDDWaitingWidget::HandleMatchStateChanged(const FMatchStateData& MatchData)
{
    UpdateArrival(MatchData);
}

void UDDWaitingWidget::UpdateArrival(const FMatchStateData& MatchData)
{
    // 예상 인원이 없으면 (PIE 자동 시작 등) 인원 표시 생략
    if (MatchData.ExpectedPlayerCount <= 0)
    {
        ArrivalText->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    ArrivalText->SetVisibility(ESlateVisibility::Visible);
    ArrivalText->SetText(FText::Format(LOCTEXT("Arrival", "{0} / {1}명 도착"),
        FText::AsNumber(MatchData.ReadyPlayerCount),
        FText::AsNumber(MatchData.ExpectedPlayerCount)));
}

void UDDWaitingWidget::UpdateCountdown()
{
    const ADDGameState* GameState = CachedGameState.Get();
    if (!CountdownText || !GameState)
    {
        return;
    }

    const float PhaseEndServerTime = GameState->GetMatchData().PhaseEndServerTime;
    if (PhaseEndServerTime < 0.f)
    {
        CountdownText->SetVisibility(ESlateVisibility::Collapsed);   // 시작 카운트다운 없음
        return;
    }

    const int32 DisplaySeconds = FMath::Max(0, FMath::CeilToInt(PhaseEndServerTime - GameState->GetServerWorldTimeSeconds()));
    CountdownText->SetVisibility(ESlateVisibility::Visible);
    CountdownText->SetText(FText::Format(LOCTEXT("Countdown", "{0}초 후 시작"), FText::AsNumber(DisplaySeconds)));
}

#undef LOCTEXT_NAMESPACE