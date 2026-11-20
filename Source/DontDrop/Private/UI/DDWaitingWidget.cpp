#include "UI/DDWaitingWidget.h"
#include "UI/DDUIStyle.h"
#include "System/DDGameState.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDWaiting"

// ───────── 모양 ─────────

void UDDWaitingWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!Img_PanelShadow || !Border_Panel || !TitleText || !ArrivalText || !CountdownText)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();

    // 게임 화면 덮개: 배경색을 78% 정도로
    if (Img_Dim)
    {
        FLinearColor DimColor = Style->Background;
        DimColor.A = 0.78f;
        FSlateBrush DimBrush;
        DimBrush.TintColor = FSlateColor(DimColor);
        Img_Dim->SetBrush(DimBrush);
    }

    // 가운데 패널 + 바닥 그림자 (팝업 틀과 같은 방식)
    const float ShadowOffset = Style->PanelShadowOffset;
    if (UOverlaySlot* ShadowSlot = Cast<UOverlaySlot>(Img_PanelShadow->Slot))
    {
        ShadowSlot->SetPadding(FMargin(0.f, ShadowOffset, 0.f, 0.f));
        ShadowSlot->SetHorizontalAlignment(HAlign_Fill);
        ShadowSlot->SetVerticalAlignment(VAlign_Fill);
    }
    if (UOverlaySlot* PanelSlot = Cast<UOverlaySlot>(Border_Panel->Slot))
    {
        PanelSlot->SetPadding(FMargin(0.f, 0.f, 0.f, ShadowOffset));
        PanelSlot->SetHorizontalAlignment(HAlign_Fill);
        PanelSlot->SetVerticalAlignment(VAlign_Fill);
    }
    Img_PanelShadow->SetBrush(Style->MakeRoundedBrush(Style->Outline, Style->PanelCornerRadius));
    Border_Panel->SetBrush(Style->MakeRoundedBrush(Style->Panel, Style->PanelCornerRadius));
    Border_Panel->SetPadding(FMargin(34.f, 30.f));

    // 글자
    FSlateFontInfo TitleFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : TitleText->GetFont();
    TitleFont.Size = 32;
    TitleText->SetFont(TitleFont);
    TitleText->SetColorAndOpacity(FSlateColor(Style->TextMain));

    FSlateFontInfo ArrivalFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : ArrivalText->GetFont();
    ArrivalFont.Size = 72;
    ArrivalFont.OutlineSettings.OutlineSize = 4;
    ArrivalFont.OutlineSettings.OutlineColor = Style->Outline;
    ArrivalText->SetFont(ArrivalFont);
    ArrivalText->SetColorAndOpacity(FSlateColor(Style->Accent));
    ArrivalText->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

    FSlateFontInfo BodyFont = Style->BodyFont.HasValidFont() ? Style->BodyFont : CountdownText->GetFont();
    BodyFont.Size = 16;
    CountdownText->SetFont(BodyFont);
    CountdownText->SetColorAndOpacity(FSlateColor(Style->TextSub));

    // 팁: 노랑 "TIP" 배지 + 흰 글자
    if (Border_TipBadge)
    {
        Border_TipBadge->SetBrush(Style->MakeRoundedBrush(Style->Accent, 14.f));
        Border_TipBadge->SetPadding(FMargin(14.f, 2.f));
    }
    if (TipText)
    {
        FSlateFontInfo TipFont = Style->BodyFont.HasValidFont() ? Style->BodyFont : TipText->GetFont();
        TipFont.Size = 17;
        TipText->SetFont(TipFont);
        TipText->SetColorAndOpacity(FSlateColor(Style->TextMain));
    }

    if (IsDesignTime())
    {
        ArrivalText->SetText(FText::FromString(TEXT("3 / 4")));
        CountdownText->SetText(LOCTEXT("WaitAll", "모두 도착하면 바로 시작해요"));
        PickTip();
    }
}

void UDDWaitingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // 도착 인원이 늘면 숫자가 "툭"
    if (bPunching && ArrivalText)
    {
        PunchElapsed += InDeltaTime;
        const float Alpha = FMath::Clamp(PunchElapsed / ArrivalPunchDuration, 0.f, 1.f);
        const float Eased = 1.f - FMath::Pow(1.f - Alpha, 3.f);
        const float Scale = FMath::Lerp(ArrivalPunchScale, 1.f, Eased);
        ArrivalText->SetRenderScale(FVector2D(Scale, Scale));
        bPunching = Alpha < 1.f;
    }
}

// ───────── 데이터 ─────────

void UDDWaitingWidget::BindData()
{
    Super::BindData();

    LastReadyCount = INDEX_NONE;
    bPunching = false;
    PickTip();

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

    ArrivalText->SetVisibility(ESlateVisibility::HitTestInvisible);
    ArrivalText->SetText(FText::Format(LOCTEXT("Arrival", "{0} / {1}"),
        FText::AsNumber(MatchData.ReadyPlayerCount),
        FText::AsNumber(MatchData.ExpectedPlayerCount)));

    // 처음 표시 때는 연출 없이, 그 뒤로 늘어날 때만
    if (LastReadyCount != INDEX_NONE && MatchData.ReadyPlayerCount > LastReadyCount)
    {
        PunchElapsed = 0.f;
        bPunching = true;
        ArrivalText->SetRenderScale(FVector2D(ArrivalPunchScale, ArrivalPunchScale));
    }
    LastReadyCount = MatchData.ReadyPlayerCount;
}

void UDDWaitingWidget::UpdateCountdown()
{
    const ADDGameState* GameState = CachedGameState.Get();
    if (!GameState)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();
    const float PhaseEndServerTime = GameState->GetMatchData().PhaseEndServerTime;

    if (PhaseEndServerTime < 0.f)
    {
        // 시작 카운트다운 없음 → 기다리는 중 안내
        CountdownText->SetText(LOCTEXT("WaitAll", "모두 도착하면 바로 시작해요"));
        CountdownText->SetColorAndOpacity(FSlateColor(Style->TextSub));
        return;
    }

    const int32 DisplaySeconds = FMath::Max(0, FMath::CeilToInt(PhaseEndServerTime - GameState->GetServerWorldTimeSeconds()));
    CountdownText->SetText(FText::Format(LOCTEXT("Countdown", "{0}초 후 시작"), FText::AsNumber(DisplaySeconds)));
    CountdownText->SetColorAndOpacity(FSlateColor(Style->Highlight));
}

void UDDWaitingWidget::PickTip()
{
    const bool bHasTip = Tips.Num() > 0 && TipText;
    if (TipRow)
    {
        TipRow->SetVisibility(bHasTip ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (bHasTip)
    {
        TipText->SetText(Tips[FMath::RandRange(0, Tips.Num() - 1)]);
    }
}

#undef LOCTEXT_NAMESPACE