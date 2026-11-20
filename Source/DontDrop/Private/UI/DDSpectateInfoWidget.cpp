#include "UI/DDSpectateInfoWidget.h"
#include "UI/DDKeyHintWidget.h"
#include "UI/DDUIStyle.h"
#include "System/DDGameState.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDSpectateInfo"

void UDDSpectateInfoWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!TargetNameText)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();
    FLinearColor HudFill = Style->Background;
    HudFill.A = 0.9f;

    // 화면 테두리: "지금은 내가 조작하는 화면이 아니다"
    if (Img_Frame)
    {
        Img_Frame->SetBrush(Style->MakeOutlineBrush(Style->Highlight, 6.f, 0.f));
        Img_Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
    }

    // "관전 중" 배지
    if (Border_SpectatingBadge)
    {
        Border_SpectatingBadge->SetBrush(Style->MakeRoundedBrush(Style->Highlight, 14.f));
        Border_SpectatingBadge->SetPadding(FMargin(16.f, 2.f));
    }
    if (SpectatingText)
    {
        FSlateFontInfo Font = Style->TitleFont.HasValidFont() ? Style->TitleFont : SpectatingText->GetFont();
        Font.Size = 16;
        SpectatingText->SetFont(Font);
        SpectatingText->SetColorAndOpacity(FSlateColor(Style->Background));
    }

    // 대상 이름
    if (Border_Target)
    {
        Border_Target->SetBrush(Style->MakeRoundedBrush(HudFill, 18.f));
        Border_Target->SetPadding(FMargin(24.f, 8.f));
    }
    FSlateFontInfo TargetFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : TargetNameText->GetFont();
    TargetFont.Size = 28;
    TargetNameText->SetFont(TargetFont);
    TargetNameText->SetColorAndOpacity(FSlateColor(Style->TextMain));

    // 생존자 수 / 내 순위 판
    for (UBorder* Panel : { Border_Alive.Get(), Border_MyResult.Get() })
    {
        if (Panel)
        {
            Panel->SetBrush(Style->MakeRoundedBrush(HudFill, 18.f));
            Panel->SetPadding(FMargin(18.f, 8.f));
        }
    }
    if (AliveCountText)
    {
        FSlateFontInfo Font = Style->TitleFont.HasValidFont() ? Style->TitleFont : AliveCountText->GetFont();
        Font.Size = 20;
        AliveCountText->SetFont(Font);
        AliveCountText->SetColorAndOpacity(FSlateColor(Style->Accent));
    }
    if (MyRankText)
    {
        const FDDButtonColors* Danger = Style->ButtonColors.Find(EDDButtonStyle::Danger);
        FSlateFontInfo Font = Style->TitleFont.HasValidFont() ? Style->TitleFont : MyRankText->GetFont();
        Font.Size = 34;
        Font.OutlineSettings.OutlineSize = 3;
        Font.OutlineSettings.OutlineColor = Style->Outline;
        MyRankText->SetFont(Font);
        MyRankText->SetColorAndOpacity(FSlateColor(Danger ? Danger->Fill : Style->Accent));
    }

    if (IsDesignTime())
    {
        TargetNameText->SetText(FText::FromString(TEXT("Player")));
    }
}

void UDDSpectateInfoWidget::BindData()
{
    Super::BindData();

    RefreshTarget();
    GetWorld()->GetTimerManager().SetTimer(RefreshTimerHandle, this, &UDDSpectateInfoWidget::RefreshTarget, 0.2f, true);
}

void UDDSpectateInfoWidget::UnbindData()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimerHandle);
    }
    Super::UnbindData();
}

void UDDSpectateInfoWidget::RefreshTarget()
{
    // 서준님 UpdateSpectatorView가 ClientSetViewTarget으로 보내 주는 대상
    const APlayerController* PlayerController = GetOwningPlayer();
    const APawn* Target = PlayerController ? Cast<APawn>(PlayerController->GetViewTarget()) : nullptr;
    const APlayerState* TargetState = Target ? Target->GetPlayerState() : nullptr;

    // "관전 중"은 배지가 말해 주므로 이름 칸에는 이름만
    TargetNameText->SetText(TargetState
        ? FText::FromString(TargetState->GetPlayerName())
        : LOCTEXT("FindingTarget", "관전 대상을 찾는 중"));

    const ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>();
    if (!GameState)
    {
        return;
    }
    const FMatchStateData MatchData = GameState->GetMatchData();

    // 바꿀 대상이 있을 때만 Tab 안내
    if (KeyHint_Switch)
    {
        const bool bCanSwitch = MatchData.AlivePlayerCount >= 2;
        KeyHint_Switch->SetVisibility(bCanSwitch ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (AliveCountText)
    {
        AliveCountText->SetText(FText::Format(LOCTEXT("AliveCount", "{0} / {1}"),
            FText::AsNumber(MatchData.AlivePlayerCount), FText::AsNumber(MatchData.Players.Num())));
    }

    // 내 순위: 탈락하면서 정해진 값
    if (MyRankText)
    {
        const APlayerState* MyState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
        const int32 MyPlayerId = MyState ? MyState->GetPlayerId() : INDEX_NONE;
        const FPlayerMatchResult* Me = MatchData.Players.FindByPredicate(
            [MyPlayerId](const FPlayerMatchResult& Player) { return Player.PlayerId == MyPlayerId; });

        const bool bHasRank = Me && Me->Rank != INDEX_NONE;
        if (bHasRank)
        {
            MyRankText->SetText(FText::Format(LOCTEXT("MyRank", "{0}위"), FText::AsNumber(Me->Rank)));
        }
        UWidget* RankPanel = Border_MyResult ? static_cast<UWidget*>(Border_MyResult.Get()) : static_cast<UWidget*>(MyRankText.Get());
        RankPanel->SetVisibility(bHasRank ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

#undef LOCTEXT_NAMESPACE