#include "UI/DDConnectingWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUIStyle.h"
#include "UI/DDButtonWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDConnecting"

void UDDConnectingWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    CancelButton->OnClicked.AddDynamic(this, &UDDConnectingWidget::HandleCancelClicked);
}

void UDDConnectingWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!TitleText || !ElapsedTimeText || !StatusText)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();

    if (Img_Background)
    {
        FSlateBrush Brush;
        Brush.TintColor = FSlateColor(Style->Background);
        Img_Background->SetBrush(Brush);
    }

    FSlateFontInfo TitleFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : TitleText->GetFont();
    TitleFont.Size = 48;
    TitleText->SetFont(TitleFont);
    TitleText->SetColorAndOpacity(FSlateColor(Style->TextMain));

    FSlateFontInfo TimeFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : ElapsedTimeText->GetFont();
    TimeFont.Size = 28;
    ElapsedTimeText->SetFont(TimeFont);
    ElapsedTimeText->SetColorAndOpacity(FSlateColor(Style->Accent));

    FSlateFontInfo BodyFont = Style->BodyFont.HasValidFont() ? Style->BodyFont : StatusText->GetFont();
    BodyFont.Size = 18;
    StatusText->SetFont(BodyFont);

    // 디자이너 미리보기
    if (IsDesignTime())
    {
        UpdateTitle();
        ElapsedTimeText->SetText(FText::FromString(TEXT("00:07")));
        ApplyDelayedLook(false);
    }
}

void UDDConnectingWidget::BindData()
{
    Super::BindData();

    StartTime = GetWorld()->GetRealTimeSeconds();
    bCancelHighlighted = false;
    UpdateTitle();
    ApplyDelayedLook(false);
    CancelButton->SetButtonEnabled(true);

    UpdateElapsedTime();
    GetWorld()->GetTimerManager().SetTimer(
        ElapsedTimerHandle, this, &UDDConnectingWidget::UpdateElapsedTime, 1.f, true);
}

void UDDConnectingWidget::UnbindData()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ElapsedTimerHandle);
    }
    Super::UnbindData();
}

void UDDConnectingWidget::SetMode(EDDNameInputMode InMode)
{
    Mode = InMode;
    bHasMode = true;
    UpdateTitle();
}

void UDDConnectingWidget::UpdateTitle()
{
    if (!bHasMode)
    {
        TitleText->SetText(LOCTEXT("Connecting", "접속 중"));
        return;
    }
    TitleText->SetText(Mode == EDDNameInputMode::Create
        ? LOCTEXT("Creating", "방을 만드는 중")
        : LOCTEXT("Joining", "방에 참가하는 중"));
}

void UDDConnectingWidget::UpdateElapsedTime()
{
    const int32 ElapsedSeconds = FMath::FloorToInt(GetWorld()->GetRealTimeSeconds() - StartTime);

    // 00:07 형식
    ElapsedTimeText->SetText(FText::FromString(FString::Printf(TEXT("%02d:%02d"), ElapsedSeconds / 60, ElapsedSeconds % 60)));

    if (!bCancelHighlighted && ElapsedSeconds >= CancelHighlightSeconds)
    {
        bCancelHighlighted = true;
        ApplyDelayedLook(true);
    }
}

void UDDConnectingWidget::ApplyDelayedLook(bool bDelayed)
{
    const UDDUIStyle* Style = UDDUIStyle::Get();

    // 평소: 흐린 안내 + 남색 취소 / 지연: 노랑 안내 + 코랄 취소 (다음 행동을 눈에 띄게)
    StatusText->SetText(bDelayed
        ? LOCTEXT("Delayed", "연결이 오래 걸리고 있어요. 취소하고 다시 시도해 보세요")
        : LOCTEXT("Checking", "Steam에서 방 정보를 확인하고 있어요"));
    StatusText->SetColorAndOpacity(FSlateColor(bDelayed ? Style->Accent : Style->TextSub));

    if (CancelButton)
    {
        CancelButton->SetButtonStyle(bDelayed ? EDDButtonStyle::Danger : EDDButtonStyle::Neutral);
    }
}

void UDDConnectingWidget::HandleCancelClicked()
{
    CancelButton->SetButtonEnabled(false);   // 중복 클릭 방지
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->CancelConnecting();
    }
}

#undef LOCTEXT_NAMESPACE