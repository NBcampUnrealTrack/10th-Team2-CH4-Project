#include "UI/DDResultWidget.h"
#include "UI/DDResultPlayerRowWidget.h"
#include "UI/DDPopupFrameWidget.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUIStyle.h"
#include "System/DDGameState.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDResult"

namespace
{
    constexpr float HeadlinePunchDuration = 0.3f;
}

// ───────── 모양 ─────────

void UDDResultWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!HeadlineText || !Frame || !WinnerNameText || !CountdownText)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();

    // 게임 화면 위 큰 글자: 노랑 + 두꺼운 외곽선 (배경 없이도 읽히도록)
    FSlateFontInfo HeadlineFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : HeadlineText->GetFont();
    HeadlineFont.Size = 80;
    HeadlineFont.OutlineSettings.OutlineSize = 7;
    HeadlineFont.OutlineSettings.OutlineColor = Style->Outline;
    HeadlineText->SetFont(HeadlineFont);
    HeadlineText->SetColorAndOpacity(FSlateColor(Style->Accent));
    HeadlineText->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

    // 결과 창 안 우승자
    FSlateFontInfo WinnerFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : WinnerNameText->GetFont();
    WinnerFont.Size = 44;
    WinnerFont.OutlineSettings.OutlineSize = 4;
    WinnerFont.OutlineSettings.OutlineColor = Style->Outline;
    WinnerNameText->SetFont(WinnerFont);
    WinnerNameText->SetColorAndOpacity(FSlateColor(Style->Accent));

    FSlateFontInfo BodyFont = Style->BodyFont.HasValidFont() ? Style->BodyFont : CountdownText->GetFont();
    BodyFont.Size = 16;
    CountdownText->SetFont(BodyFont);
    CountdownText->SetColorAndOpacity(FSlateColor(Style->TextSub));

    // 디자이너: 둘 다 보이게 / 런타임: BindData에서 단계별로
    if (IsDesignTime())
    {
        HeadlineText->SetText(LOCTEXT("PreviewHeadline", "Player 우승!"));
        WinnerNameText->SetText(LOCTEXT("PreviewWinner", "Player 우승!"));
        CountdownText->SetText(LOCTEXT("PreviewCountdown", "7초 후 로비로 이동"));
    }
}

void UDDResultWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // 큰 글자 "툭"
    if (bHeadlineAnimating && HeadlineText)
    {
        HeadlineElapsed += InDeltaTime;
        const float Alpha = FMath::Clamp(HeadlineElapsed / HeadlinePunchDuration, 0.f, 1.f);
        const float Eased = 1.f - FMath::Pow(1.f - Alpha, 3.f);
        const float Scale = FMath::Lerp(HeadlinePunchScale, 1.f, Eased);
        HeadlineText->SetRenderScale(FVector2D(Scale, Scale));
        HeadlineText->SetRenderOpacity(FMath::Min(1.f, Alpha * 3.f));
        bHeadlineAnimating = Alpha < 1.f;
    }
}

// ───────── 데이터 ─────────

void UDDResultWidget::BindData()
{
    Super::BindData();

    if (LeaveButton)
    {
        LeaveButton->OnClicked.AddUniqueDynamic(this, &UDDResultWidget::HandleLeaveClicked);
        LeaveButton->SetButtonEnabled(true);
    }

    // 1단계: 게임 화면 + 큰 글자
    Frame->SetVisibility(ESlateVisibility::Collapsed);
    HeadlineText->SetVisibility(ESlateVisibility::HitTestInvisible);
    HeadlineElapsed = 0.f;
    bHeadlineAnimating = true;
    HeadlineText->SetRenderScale(FVector2D(HeadlinePunchScale, HeadlinePunchScale));
    HeadlineText->SetRenderOpacity(0.f);

    ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>();
    if (GameState)
    {
        CachedGameState = GameState;
        ApplyResult(GameState->GetMatchData());   // ① Get: 지금 결과로 한 번
        MatchStateHandle = GameState->OnMatchStateChanged.AddUObject(
            this, &UDDResultWidget::HandleMatchStateChanged);   // ② 결과가 늦게 확정되면 다시 그림

        UpdateCountdown();
        GetWorld()->GetTimerManager().SetTimer(
            CountdownTimerHandle, this, &UDDResultWidget::UpdateCountdown, 0.2f, true);
    }

    // 2단계 예약: 잠시 뒤 결과 창
    if (ResultPanelDelay > 0.f)
    {
        GetWorld()->GetTimerManager().SetTimer(
            ShowPanelTimerHandle, this, &UDDResultWidget::ShowResultPanel, ResultPanelDelay, false);
    }
    else
    {
        ShowResultPanel();
    }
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
        World->GetTimerManager().ClearTimer(ShowPanelTimerHandle);
    }
    if (LeaveButton)
    {
        LeaveButton->OnClicked.RemoveDynamic(this, &UDDResultWidget::HandleLeaveClicked);
    }
    Super::UnbindData();
}

void UDDResultWidget::ShowResultPanel()
{
    // 큰 글자는 내리고, 결과 창을 팝업처럼 띄운다
    bHeadlineAnimating = false;
    HeadlineText->SetVisibility(ESlateVisibility::Collapsed);

    Frame->SetVisibility(ESlateVisibility::Visible);
    Frame->PlayOpenAnimation();
}

void UDDResultWidget::HandleMatchStateChanged(const FMatchStateData& MatchData)
{
    ApplyResult(MatchData);
}

void UDDResultWidget::ApplyResult(const FMatchStateData& MatchData)
{
    const FMatchResult& Result = MatchData.Result;

    // 라운드 결과: 확정 결과 목록 (비어 있으면 진행 중 목록)
    // 최종 결과: 누적 순위표(Standings, TotalScore · FinalRank)를 우선 쓴다
    TArray<FPlayerMatchResult> Players = Result.Players.IsEmpty() ? MatchData.Players : Result.Players;
    if (bFinalResult && !MatchData.Standings.IsEmpty())
    {
        Players = MatchData.Standings;
    }

    // 라운드 결과는 Rank, 최종 결과는 FinalRank 오름차순 (미확정 INDEX_NONE은 맨 뒤)
    const bool bFinal = bFinalResult;
    Players.Sort([bFinal](const FPlayerMatchResult& Left, const FPlayerMatchResult& Right)
    {
        const int32 LeftValue = bFinal ? Left.FinalRank : Left.Rank;
        const int32 RightValue = bFinal ? Right.FinalRank : Right.Rank;
        const int32 LeftRank = (LeftValue == INDEX_NONE) ? MAX_int32 : LeftValue;
        const int32 RightRank = (RightValue == INDEX_NONE) ? MAX_int32 : RightValue;
        return LeftRank < RightRank;
    });

    // 제목: 큰 글자와 결과 창 안 우승자 문구
    const FText Title = bFinalResult ? MakeFinalTitle(Players) : MakeRoundTitle(MatchData, Players);
    HeadlineText->SetText(Title);
    WinnerNameText->SetText(Title);

    // 결과 창 제목: "라운드 2 결과" / "최종 결과"
    if (bFinalResult)
    {
        Frame->SetTitle(LOCTEXT("FinalFrameTitle", "최종 결과"));
    }
    else if (MatchData.TotalRounds > 1 && MatchData.RoundNumber > 0)
    {
        Frame->SetTitle(FText::Format(LOCTEXT("RoundFrameTitle", "라운드 {0} 결과"), FText::AsNumber(MatchData.RoundNumber)));
    }
    else
    {
        Frame->SetTitle(LOCTEXT("FrameTitle", "결과"));
    }

    // 순위 목록
    const APlayerController* PlayerController = GetOwningPlayer();
    const APlayerState* MyState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
    const int32 MyPlayerId = MyState ? MyState->GetPlayerId() : INDEX_NONE;

    RankingPanel->ClearChildren();
    if (!PlayerRowClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDResultWidget::ApplyResult] PlayerRowClass not set"));
        return;
    }

    for (int32 Index = 0; Index < Players.Num(); ++Index)
    {
        const FPlayerMatchResult& Player = Players[Index];
        UDDResultPlayerRowWidget* Row = CreateWidget<UDDResultPlayerRowWidget>(this, PlayerRowClass);
        if (!Row)
        {
            continue;
        }

        const bool bIsMe = Player.PlayerId == MyPlayerId;
        if (bFinalResult)
        {
            // 최종: 순위 · 이름 · 합계 (킬 · 라운드 순위 점수 칸은 접음)
            Row->SetPlayer(Player.FinalRank, Player.PlayerName, Player.bDisconnected, bIsMe);
            Row->SetScores(INDEX_NONE, INDEX_NONE, Player.TotalScore);
        }
        else
        {
            // 라운드: 순위 · 이름 · 킬 · 순위 점수 (합계 칸은 접음)
            Row->SetPlayer(Player.Rank, Player.PlayerName, Player.bDisconnected, bIsMe);
            Row->SetScores(Player.Kills, Player.Points, INDEX_NONE);   // 킬 수 · 이번 라운드 점수
        }

        if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(RankingPanel->AddChild(Row)))
        {
            RowSlot->SetPadding(FMargin(0.f, Index > 0 ? RowSpacing : 0.f, 0.f, 0.f));
        }
    }
}

FText UDDResultWidget::MakeRoundTitle(const FMatchStateData& MatchData, const TArray<FPlayerMatchResult>& Players) const
{
    // 무승부 / 라운드 우승자 / 못 찾으면 "라운드 종료"
    const FMatchResult& Result = MatchData.Result;
    if (Result.bDraw)
    {
        return LOCTEXT("Draw", "무승부");
    }

    for (const FPlayerMatchResult& Player : Players)
    {
        if (Player.PlayerId == Result.WinnerPlayerId)
        {
            // 이름은 자르지 않는다. 길면 WBP의 ScaleBox(Down Only)가 칸 폭에 맞게 글자를 줄인다
            return FText::Format(LOCTEXT("Winner", "{0} 우승!"), FText::FromString(Player.PlayerName));
        }
    }
    return LOCTEXT("RoundEnd", "라운드 종료");
}

FText UDDResultWidget::MakeFinalTitle(const TArray<FPlayerMatchResult>& Players) const
{
    // 최종 1위가 여럿이면 공동 우승 (동점 처리는 서버가 FinalRank로 정한다)
    const FPlayerMatchResult* Winner = nullptr;
    int32 WinnerCount = 0;
    for (const FPlayerMatchResult& Player : Players)
    {
        if (Player.FinalRank == 1)
        {
            Winner = Winner ? Winner : &Player;
            ++WinnerCount;
        }
    }

    if (WinnerCount > 1)
    {
        return LOCTEXT("FinalTie", "공동 우승!");
    }
    if (Winner)
    {
        return FText::Format(LOCTEXT("FinalWinner", "최종 우승 {0}!"), FText::FromString(Winner->PlayerName));
    }
    return LOCTEXT("MatchEnd", "경기 종료");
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

    // 다음에 무엇이 오는지: 최종 결과 → 로비 / 마지막 라운드 결과 → 최종 결과 / 그 외 → 다음 라운드
    const FMatchStateData MatchData = GameState->GetMatchData();
    FText Format = LOCTEXT("CountdownNextRound", "{0}초 후 다음 라운드");
    if (bFinalResult || MatchData.TotalRounds <= 1)
    {
        Format = LOCTEXT("CountdownLobby", "{0}초 후 로비로 이동");
    }
    else if (MatchData.RoundNumber >= MatchData.TotalRounds)
    {
        Format = LOCTEXT("CountdownFinal", "{0}초 후 최종 결과");
    }

    CountdownText->SetVisibility(ESlateVisibility::HitTestInvisible);
    CountdownText->SetText(FText::Format(Format, FText::AsNumber(DisplaySeconds)));
}

void UDDResultWidget::HandleLeaveClicked()
{
    if (LeaveButton)
    {
        LeaveButton->SetButtonEnabled(false);   // 중복 클릭 방지
    }
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->LeaveSession();
    }
}

#undef LOCTEXT_NAMESPACE