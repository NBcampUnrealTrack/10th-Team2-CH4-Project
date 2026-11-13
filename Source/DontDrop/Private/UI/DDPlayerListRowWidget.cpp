#include "UI/DDPlayerListRowWidget.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDPlayerListRow"

void UDDPlayerListRowWidget::SetEntry(const FDDPlayerListEntry& Entry)
{
    PlayerNameText->SetText(Entry.PlayerName.IsEmpty()
        ? LOCTEXT("Connecting", "접속 중...")
        : FText::FromString(Entry.PlayerName));

    if (HostIcon)
    {
        HostIcon->SetVisibility(Entry.bIsHost ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (StatusText)
    {
        StatusText->SetText(Entry.StatusText);
        StatusText->SetVisibility(Entry.StatusText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }

    SetRenderOpacity(Entry.bDimmed ? 0.5f : 1.f);
}

#undef LOCTEXT_NAMESPACE