// DDResultPlayerRowWidget.cpp
#include "UI/DDResultPlayerRowWidget.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDResultPlayerRow"

void UDDResultPlayerRowWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    if (KillCountText)
    {
        KillCountText->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UDDResultPlayerRowWidget::SetPlayer(int32 Rank, const FString& PlayerName, bool bDisconnected)
{
    if (RankText)
    {
        RankText->SetText(Rank == INDEX_NONE
            ? LOCTEXT("NoRank", "-")
            : FText::Format(LOCTEXT("Rank", "{0}위"), FText::AsNumber(Rank)));
    }

    const FText NameText = FText::FromString(PlayerName);
    PlayerNameText->SetText(bDisconnected
        ? FText::Format(LOCTEXT("Disconnected", "{0} (연결 끊김)"), NameText)
        : NameText);
}

#undef LOCTEXT_NAMESPACE