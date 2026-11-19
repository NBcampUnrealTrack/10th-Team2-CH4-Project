#include "UI/DDPlayerListWidget.h"
#include "UI/DDPlayerListRowWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBoxSlot.h"

void UDDPlayerListWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    RowPanel->ClearChildren();   // 디자이너 미리보기 줄 제거

    if (!RowClass)
    {
        UE_LOG(LogTemp, Error, TEXT("[%s] RowClass is not set. Check WBP Class Defaults."), *GetClass()->GetName());
    }
}

void UDDPlayerListWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (Border_List)
    {
        // 게임 화면 위 HUD 판: 배경색을 살짝 비치게
        const UDDUIStyle* Style = UDDUIStyle::Get();
        FLinearColor HudFill = Style->Background;
        HudFill.A = 0.9f;
        Border_List->SetBrush(Style->MakeRoundedBrush(HudFill, 20.f));
        Border_List->SetPadding(FMargin(16.f));
    }
}

void UDDPlayerListWidget::SetEntries(const TArray<FDDPlayerListEntry>& Entries)
{
    // 사람 줄 + 빈 자리 줄
    const int32 NeededRows = FMath::Max(Entries.Num(), EmptySlotCount);

    // 부족한 줄만 새로 만들고, 남는 줄은 숨김 (자주 갱신해도 매번 다시 만들지 않음)
    while (Rows.Num() < NeededRows)
    {
        UDDPlayerListRowWidget* Row = CreateWidget<UDDPlayerListRowWidget>(this, RowClass);
        if (!Row)
        {
            return;
        }

        UPanelSlot* RowSlot = RowPanel->AddChild(Row);
        const FMargin RowPadding(0.f, Rows.Num() > 0 ? RowSpacing : 0.f, 0.f, 0.f);
        if (UVerticalBoxSlot* VerticalSlot = Cast<UVerticalBoxSlot>(RowSlot))
        {
            VerticalSlot->SetPadding(RowPadding);
        }
        else if (UScrollBoxSlot* ScrollSlot = Cast<UScrollBoxSlot>(RowSlot))
        {
            ScrollSlot->SetPadding(RowPadding);
        }
        Rows.Add(Row);
    }

    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        if (Index < Entries.Num())
        {
            Rows[Index]->SetEntry(Entries[Index]);
            Rows[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else if (Index < EmptySlotCount)
        {
            Rows[Index]->SetEmpty();
            Rows[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            Rows[Index]->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}