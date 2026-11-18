#include "UI/DDSpectateInfoWidget.h"
#include "System/DDGameState.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDSpectateInfo"

void UDDSpectateInfoWidget::BindData()
{
    Super::BindData();

    if (SwitchHintText)
    {
        SwitchHintText->SetText(LOCTEXT("SwitchHint", "[Tab] 다음 플레이어"));
    }

    RefreshTarget();
    GetWorld()->GetTimerManager().SetTimer(RefreshTimerHandle, this, &UDDSpectateInfoWidget::RefreshTarget, 0.2f, true);
}

void UDDSpectateInfoWidget::UnbindData()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimerHandle);
    }
    Super::UnbindData();
}

void UDDSpectateInfoWidget::RefreshTarget()
{
    // 서준님 UpdateSpectatorView가 ClientSetViewTarget으로 보내 주는 대상
    const APlayerController* PlayerController = GetOwningPlayer();
    const APawn* Target = PlayerController ? Cast<APawn>(PlayerController->GetViewTarget()) : nullptr;
    const APlayerState* TargetState = Target ? Target->GetPlayerState() : nullptr;

    TargetNameText->SetText(TargetState
        ? FText::Format(LOCTEXT("Spectating", "관전 중: {0}"), FText::FromString(TargetState->GetPlayerName()))
        : LOCTEXT("FindingTarget", "관전 대상을 찾는 중"));

    // 바꿀 대상이 있을 때만 Tab 안내
    if (SwitchHintText)
    {
        const ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>();
        const bool bCanSwitch = GameState && GameState->GetMatchData().AlivePlayerCount >= 2;
        SwitchHintText->SetVisibility(bCanSwitch ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

#undef LOCTEXT_NAMESPACE