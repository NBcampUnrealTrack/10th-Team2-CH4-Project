#include "UI/DDLobbyPlayerSlotWidget.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDLobbyPlayerSlot"

namespace
{
    void CollapseIfValid(UWidget* Widget)
    {
        if (Widget)
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UDDLobbyPlayerSlotWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    // 최소 로비: 호스트 / 준비 / 장비 정보는 아직 없음
    CollapseIfValid(HostIcon);
    CollapseIfValid(ReadyStateText);
    CollapseIfValid(EquipmentText);
}

void UDDLobbyPlayerSlotWidget::SetPlayer(const FString& PlayerName)
{
    PlayerInfo->SetVisibility(ESlateVisibility::Visible);
    EmptyText->SetVisibility(ESlateVisibility::Collapsed);
    SetRenderOpacity(1.f);

    // 이름은 PlayerState보다 조금 늦게 복제될 수 있음
    PlayerNameText->SetText(PlayerName.IsEmpty()
        ? LOCTEXT("Connecting", "접속 중...")
        : FText::FromString(PlayerName));
}

void UDDLobbyPlayerSlotWidget::SetEmpty()
{
    PlayerInfo->SetVisibility(ESlateVisibility::Collapsed);
    EmptyText->SetVisibility(ESlateVisibility::Visible);
    SetRenderOpacity(0.5f);   // UX 5번: 빈 칸은 흐리게
}

#undef LOCTEXT_NAMESPACE