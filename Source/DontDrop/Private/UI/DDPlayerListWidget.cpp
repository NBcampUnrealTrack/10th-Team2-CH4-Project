#include "UI/DDPlayerListWidget.h"
#include "UI/DDPlayerListRowWidget.h"
#include "Components/PanelWidget.h"

void UDDPlayerListWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    RowPanel->ClearChildren();   // 디자이너 미리보기 줄 제거

    if (!RowClass)
    {
        UE_LOG(LogTemp, Error, TEXT("[%s] RowClass is not set. Check WBP Class Defaults."), *GetClass()->GetName());
    }
}

void UDDPlayerListWidget::SetEntries(const TArray<FDDPlayerListEntry>& Entries)
{
    // 부족한 줄만 새로 만들고, 남는 줄은 숨김 (자주 갱신해도 매번 다시 만들지 않음)
    while (Rows.Num() < Entries.Num())
    {
        UDDPlayerListRowWidget* Row = CreateWidget<UDDPlayerListRowWidget>(this, RowClass);
        if (!Row)
        {
            return;
        }
        RowPanel->AddChild(Row);
        Rows.Add(Row);
    }

    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        if (Index < Entries.Num())
        {
            Rows[Index]->SetEntry(Entries[Index]);
            Rows[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            Rows[Index]->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}