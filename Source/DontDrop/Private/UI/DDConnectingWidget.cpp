#include "UI/DDConnectingWidget.h"
#include "UI/DDUISubsystem.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDConnecting"

void UDDConnectingWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    CancelButton->OnClicked.AddDynamic(this, &UDDConnectingWidget::HandleCancelClicked);
}

void UDDConnectingWidget::NativeConstruct()
{
    Super::NativeConstruct();   // BindData 호출 (부모)

    StartTime = GetWorld()->GetRealTimeSeconds();
    bCancelHighlighted = false;
    StatusText->SetText(LOCTEXT("Connecting", "접속 중..."));

    UpdateElapsedTime();
    GetWorld()->GetTimerManager().SetTimer(
        ElapsedTimerHandle, this, &UDDConnectingWidget::UpdateElapsedTime, 1.f, true);
}

void UDDConnectingWidget::NativeDestruct()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ElapsedTimerHandle);
    }
    Super::NativeDestruct();   // UnbindData 호출 (부모)
}

void UDDConnectingWidget::UpdateElapsedTime()
{
    const int32 ElapsedSeconds = FMath::FloorToInt(GetWorld()->GetRealTimeSeconds() - StartTime);
    ElapsedTimeText->SetText(FText::Format(LOCTEXT("Elapsed", "{0}초"), FText::AsNumber(ElapsedSeconds)));

    if (!bCancelHighlighted && ElapsedSeconds >= CancelHighlightSeconds)
    {
        bCancelHighlighted = true;
        StatusText->SetText(LOCTEXT("Delayed", "접속이 지연되고 있어요. 취소 후 다시 시도해 주세요"));
        CancelButton->SetBackgroundColor(CancelHighlightColor);
    }
}

void UDDConnectingWidget::HandleCancelClicked()
{
    // TODO (2번): 세션 생성 / 참가 취소 요청
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->RefreshScreen();   // 메인 레벨이면 메인 화면으로
    }
}

#undef LOCTEXT_NAMESPACE