#include "UI/DDHUDWidget.h"
#include "UI/DDPlayerListWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUIStyle.h"
#include "UI/DDUITypes.h"
#include "System/DDGameState.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

#define LOCTEXT_NAMESPACE "DDHUD"

// ───────── 모양 ─────────

void UDDHUDWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    const UDDUIStyle* Style = UDDUIStyle::Get();
    FLinearColor HudFill = Style->Background;
    HudFill.A = 0.9f;

    // 생존자 수: 반투명 알약 + 노란 숫자
    if (Border_Alive)
    {
        Border_Alive->SetBrush(Style->MakeRoundedBrush(HudFill, 26.f));
        Border_Alive->SetPadding(FMargin(22.f, 8.f));
    }
    if (AliveCountText)
    {
        FSlateFontInfo Font = Style->TitleFont.HasValidFont() ? Style->TitleFont : AliveCountText->GetFont();
        Font.Size = 26;
        AliveCountText->SetFont(Font);
        AliveCountText->SetColorAndOpacity(FSlateColor(Style->Accent));
        if (IsDesignTime())
        {
            AliveCountText->SetText(FText::FromString(TEXT("5 / 8")));
        }
    }

    // 라운드: 생존자 수와 같은 알약 판, 흰 글자
    if (Border_Round)
    {
        Border_Round->SetBrush(Style->MakeRoundedBrush(HudFill, 26.f));
        Border_Round->SetPadding(FMargin(22.f, 8.f));
    }
    if (RoundText)
    {
        FSlateFontInfo Font = Style->TitleFont.HasValidFont() ? Style->TitleFont : RoundText->GetFont();
        Font.Size = 26;
        RoundText->SetFont(Font);
        RoundText->SetColorAndOpacity(FSlateColor(Style->TextMain));
        if (IsDesignTime())
        {
            RoundText->SetText(FText::FromString(TEXT("2 / 3")));
        }
    }

    // 배너: 바탕색은 ShowBanner에서 종류별로 (라운드 노랑 / 탈락 코랄), 살짝 기울임
    if (Border_Banner && BannerText)
    {
        const FDDButtonColors* Danger = Style->ButtonColors.Find(EDDButtonStyle::Danger);
        Border_Banner->SetBrush(Style->MakeRoundedBrush(Danger ? Danger->Fill : Style->Accent));
        Border_Banner->SetPadding(FMargin(28.f, 8.f));
        Border_Banner->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
        Border_Banner->SetRenderTransformAngle(-2.f);

        FSlateFontInfo Font = Style->TitleFont.HasValidFont() ? Style->TitleFont : BannerText->GetFont();
        Font.Size = 32;
        BannerText->SetFont(Font);
        BannerText->SetColorAndOpacity(FSlateColor(Style->Background));

        // 디자이너에서는 보이게, 런타임에는 숨긴 채 시작
        if (IsDesignTime())
        {
            BannerText->SetText(LOCTEXT("PreviewBanner", "Player 탈락!"));
            Border_Banner->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            Border_Banner->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UDDHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!bBannerActive || !Border_Banner)
    {
        return;
    }

    BannerElapsed += InDeltaTime;

    // 등장 0.2초: 크게 → 1.0
    constexpr float PunchDuration = 0.2f;
    const float PunchAlpha = FMath::Clamp(BannerElapsed / PunchDuration, 0.f, 1.f);
    const float Scale = FMath::Lerp(BannerPunchScale, 1.f, 1.f - FMath::Pow(1.f - PunchAlpha, 3.f));
    Border_Banner->SetRenderScale(FVector2D(Scale, Scale));

    // 마지막 BannerFadeDuration: 서서히 사라짐
    const float FadeStart = BannerDuration - BannerFadeDuration;
    const float Opacity = (BannerFadeDuration > 0.f && BannerElapsed > FadeStart)
        ? 1.f - (BannerElapsed - FadeStart) / BannerFadeDuration
        : 1.f;
    Border_Banner->SetRenderOpacity(FMath::Clamp(Opacity, 0.f, 1.f));

    if (BannerElapsed >= BannerDuration)
    {
        bBannerActive = false;
        Border_Banner->SetVisibility(ESlateVisibility::Collapsed);
    }
}

// ───────── 데이터 ─────────

void UDDHUDWidget::BindData()
{
    Super::BindData();

    bBannerActive = false;

    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        // 지난 킬로그는 배너로 보여주지 않는다 (새로 생긴 것만)
        KillLogHandle = UISubsystem->OnKillLogAdded.AddUObject(this, &UDDHUDWidget::HandleKillLogAdded);
    }

    ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>();
    if (!GameState)
    {
        return;
    }

    CachedGameState = GameState;
    const FMatchStateData MatchData = GameState->GetMatchData();
    RefreshPlayers(MatchData);
    RefreshRound(MatchData);
    MatchStateHandle = GameState->OnMatchStateChanged.AddUObject(this, &UDDHUDWidget::HandleMatchStateChanged);

    // 라운드 시작 배너 (HUD는 라운드마다 새로 열리므로 여기서 한 번)
    if (MatchData.TotalRounds > 1 && MatchData.RoundNumber > 0)
    {
        ShowBanner(MatchData.RoundNumber >= MatchData.TotalRounds
            ? LOCTEXT("FinalRoundBanner", "마지막 라운드!")
            : FText::Format(LOCTEXT("RoundBanner", "라운드 {0}"), FText::AsNumber(MatchData.RoundNumber)),
            /*bRoundBanner*/ true);
    }
}

void UDDHUDWidget::UnbindData()
{
    if (CachedGameState.IsValid())
    {
        CachedGameState->OnMatchStateChanged.Remove(MatchStateHandle);
    }
    CachedGameState.Reset();

    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->OnKillLogAdded.Remove(KillLogHandle);
    }
    Super::UnbindData();
}

void UDDHUDWidget::HandleMatchStateChanged(const FMatchStateData& MatchData)
{
    RefreshPlayers(MatchData);
    RefreshRound(MatchData);
}

void UDDHUDWidget::RefreshRound(const FMatchStateData& MatchData)
{
    // 라운드가 하나뿐이거나 값이 아직 없으면 숨김
    const bool bShowRound = MatchData.TotalRounds > 1 && MatchData.RoundNumber > 0;
    UWidget* RoundWidget = Border_Round ? static_cast<UWidget*>(Border_Round.Get()) : static_cast<UWidget*>(RoundText.Get());
    if (RoundWidget)
    {
        RoundWidget->SetVisibility(bShowRound ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (RoundText && bShowRound)
    {
        RoundText->SetText(FText::Format(LOCTEXT("RoundCount", "{0} / {1}"),
            FText::AsNumber(MatchData.RoundNumber), FText::AsNumber(MatchData.TotalRounds)));
    }
}

int32 UDDHUDWidget::GetLocalPlayerId() const
{
    const APlayerController* PlayerController = GetOwningPlayer();
    const APlayerState* PlayerState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
    return PlayerState ? PlayerState->GetPlayerId() : INDEX_NONE;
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

    const int32 LocalPlayerId = GetLocalPlayerId();

    TArray<FDDPlayerListEntry> Entries;
    for (const FPlayerMatchResult& Player : Players)
    {
        FDDPlayerListEntry& Entry = Entries.AddDefaulted_GetRef();
        Entry.PlayerName = Player.PlayerName;
        Entry.bDimmed = Player.bEliminated;
        Entry.bIsLocalPlayer = (Player.PlayerId == LocalPlayerId);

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

    if (AliveCountText)
    {
        AliveCountText->SetText(FText::Format(LOCTEXT("AliveCount", "{0} / {1}"),
            FText::AsNumber(MatchData.AlivePlayerCount), FText::AsNumber(Players.Num())));
    }
}

// ───────── 탈락 배너 ─────────

void UDDHUDWidget::HandleKillLogAdded(const FDDKillLogEntry& Entry)
{
    // 내가 떨어진 경우는 곧 관전 화면으로 바뀌므로 배너 생략
    const APlayerController* PlayerController = GetOwningPlayer();
    const APlayerState* PlayerState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
    if (PlayerState && PlayerState->GetPlayerName() == Entry.VictimName)
    {
        return;
    }

    const FText Victim = FText::FromString(Entry.VictimName);
    ShowBanner(Entry.bDisconnected
        ? FText::Format(LOCTEXT("BannerDisconnected", "{0} 연결 끊김"), Victim)
        : FText::Format(LOCTEXT("BannerEliminated", "{0} 탈락!"), Victim),
        /*bRoundBanner*/ false);
}

void UDDHUDWidget::ShowBanner(const FText& Message, bool bRoundBanner)
{
    if (!Border_Banner || !BannerText)
    {
        return;
    }

    // 라운드 시작 = 노랑, 탈락 = 코랄
    const UDDUIStyle* Style = UDDUIStyle::Get();
    const FDDButtonColors* Danger = Style->ButtonColors.Find(EDDButtonStyle::Danger);
    const FLinearColor Fill = bRoundBanner ? Style->Accent : (Danger ? Danger->Fill : Style->Accent);
    Border_Banner->SetBrush(Style->MakeRoundedBrush(Fill));

    // 연달아 떨어지면 마지막 사람으로 다시 시작
    BannerText->SetText(Message);
    BannerElapsed = 0.f;
    bBannerActive = true;
    Border_Banner->SetRenderOpacity(1.f);
    Border_Banner->SetRenderScale(FVector2D(BannerPunchScale, BannerPunchScale));
    Border_Banner->SetVisibility(ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE