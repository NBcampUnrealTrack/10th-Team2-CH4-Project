#include "UI/DDKillFeedEntryWidget.h"
#include "UI/DDUITypes.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDKillFeed"

void UDDKillFeedEntryWidget::SetEntry(const FDDKillLogEntry& Entry)
{
    const FText Victim = FText::FromString(Entry.VictimName);

    FText Message;
    if (Entry.bDisconnected)
    {
        Message = FText::Format(LOCTEXT("Disconnected", "{0} 연결 끊김"), Victim);
    }
    else if (Entry.KillerName.IsEmpty())
    {
        Message = FText::Format(LOCTEXT("SelfFall", "{0} 낙사"), Victim);
    }
    else
    {
        Message = FText::Format(LOCTEXT("Kill", "{0}  →  {1}"), FText::FromString(Entry.KillerName), Victim);
    }

    MessageText->SetText(Message);
}

#undef LOCTEXT_NAMESPACE