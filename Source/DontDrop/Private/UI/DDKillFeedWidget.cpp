#include "UI/DDKillFeedWidget.h"
#include "UI/DDKillFeedEntryWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUITypes.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBoxSlot.h"
#include "TimerManager.h"

void UDDKillFeedWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    EntryPanel->ClearChildren();   // 디자이너 미리보기 줄 제거

    if (!EntryClass)
    {
        UE_LOG(LogTemp, Error, TEXT("[%s] EntryClass is not set. Check WBP Class Defaults."), *GetClass()->GetName());
    }
}

void UDDKillFeedWidget::BindData()
{
    Super::BindData();

    EntryPanel->ClearChildren();
    ActiveEntries.Reset();

    UDDUISubsystem* UISubsystem = GetUISubsystem();
    if (!UISubsystem)
    {
        return;
    }

    // HUD → 관전으로 화면이 바뀌어도 방금 뜬 킬로그를 이어서 보여줌
    for (const FDDKillLogEntry& Entry : UISubsystem->GetRecentKillLogs())
    {
        AddEntry(Entry);
    }
    UpdateEntries();   // 이미 시간이 지난 줄은 바로 정리

    KillLogHandle = UISubsystem->OnKillLogAdded.AddUObject(this, &UDDKillFeedWidget::HandleKillLogAdded);
    GetWorld()->GetTimerManager().SetTimer(UpdateTimerHandle, this, &UDDKillFeedWidget::UpdateEntries, 0.1f, true);
}

void UDDKillFeedWidget::UnbindData()
{
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->OnKillLogAdded.Remove(KillLogHandle);
    }
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(UpdateTimerHandle);
    }
    Super::UnbindData();
}

void UDDKillFeedWidget::HandleKillLogAdded(const FDDKillLogEntry& Entry)
{
    AddEntry(Entry);
}

void UDDKillFeedWidget::AddEntry(const FDDKillLogEntry& Entry)
{
    if (!EntryClass)
    {
        return;
    }

    UDDKillFeedEntryWidget* Widget = CreateWidget<UDDKillFeedEntryWidget>(this, EntryClass);
    if (!Widget)
    {
        return;
    }

    Widget->SetEntry(Entry);
    // 새 줄은 아래에 추가. 오른쪽 정렬 + 줄 간격
    if (UVerticalBoxSlot* EntrySlot = Cast<UVerticalBoxSlot>(EntryPanel->AddChild(Widget)))
    {
        EntrySlot->SetHorizontalAlignment(HAlign_Right);
        EntrySlot->SetPadding(FMargin(0.f, EntrySpacing, 0.f, 0.f));
    }
    ActiveEntries.Add({ Widget, Entry.CreatedTime });
}

void UDDKillFeedWidget::UpdateEntries()
{
    const double Now = GetWorld()->GetTimeSeconds();

    for (int32 Index = ActiveEntries.Num() - 1; Index >= 0; --Index)
    {
        UDDKillFeedEntryWidget* Widget = ActiveEntries[Index].Widget.Get();
        const double Elapsed = Now - ActiveEntries[Index].CreatedTime;

        if (!Widget || Elapsed >= EntryLifetime)
        {
            if (Widget)
            {
                Widget->RemoveFromParent();
            }
            ActiveEntries.RemoveAt(Index);
            continue;
        }

        // 마지막 FadeDuration 동안 투명해짐
        const double FadeStart = EntryLifetime - FadeDuration;
        const float Opacity = (FadeDuration > 0.f && Elapsed > FadeStart)
            ? 1.f - static_cast<float>((Elapsed - FadeStart) / FadeDuration)
            : 1.f;
        Widget->SetRenderOpacity(Opacity);
    }
}