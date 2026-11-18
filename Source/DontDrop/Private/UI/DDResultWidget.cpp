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
                // 이름은 자르지 않는다. 길면 WBP의 ScaleBox(Down Only)가 칸 폭에 맞게 글자를 줄인다
                Title = FText::Format(LOCTEXT("Winner", "{0} 우승!"), FText::FromString(Player.PlayerName));
                break;
            }
        }
    }
    HeadlineText->SetText(Title);
    WinnerNameText->SetText(Title);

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

        Row->SetPlayer(Player.Rank, Player.PlayerName, Player.bDisconnected, Player.PlayerId == MyPlayerId);
        if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(RankingPanel->AddChild(Row)))
        {
            RowSlot->SetPadding(FMargin(0.f, Index > 0 ? RowSpacing : 0.f, 0.f, 0.f));
        }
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

    CountdownText->SetVisibility(ESlateVisibility::HitTestInvisible);
    CountdownText->SetText(FText::Format(LOCTEXT("Countdown", "{0}초 후 로비로 이동"), FText::AsNumber(DisplaySeconds)));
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