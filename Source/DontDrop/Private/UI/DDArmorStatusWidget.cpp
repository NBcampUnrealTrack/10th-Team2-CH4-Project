#include "UI/DDArmorStatusWidget.h"
#include "Combat/DDCombatTypes.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDArmorStatus"

void UDDArmorStatusWidget::BindData()
{
    Super::BindData();

    APlayerController* PlayerController = GetOwningPlayer();
    if (!PlayerController)
    {
        return;
    }

    BoundPlayerController = PlayerController;
    PlayerController->OnPossessedPawnChanged.AddUniqueDynamic(this, &UDDArmorStatusWidget::HandlePossessedPawnChanged);
    BindToPawn(PlayerController->GetPawn());
}

void UDDArmorStatusWidget::UnbindData()
{
    if (BoundPlayerController.IsValid())
    {
        BoundPlayerController->OnPossessedPawnChanged.RemoveDynamic(this, &UDDArmorStatusWidget::HandlePossessedPawnChanged);
    }
    BoundPlayerController.Reset();
    UnbindFromArmor();

    Super::UnbindData();
}

void UDDArmorStatusWidget::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
    BindToPawn(NewPawn);
}

void UDDArmorStatusWidget::HandleArmorStateChanged(const FArmorSnapshot& State)
{
    // 알림 시점에는 컴포넌트 값이 이미 갱신되어 있음 (서버, 클라이언트 모두)
    RefreshFromArmor();
}

void UDDArmorStatusWidget::BindToPawn(APawn* Pawn)
{
    UnbindFromArmor();

    UArmorComponent* Armor = Pawn ? Pawn->FindComponentByClass<UArmorComponent>() : nullptr;
    if (!Armor)
    {
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    BoundArmor = Armor;
    Armor->OnArmorStateChanged.AddUniqueDynamic(this, &UDDArmorStatusWidget::HandleArmorStateChanged);

    // 처음 상태는 알림이 없으니 직접 읽음
    RefreshFromArmor();
}

void UDDArmorStatusWidget::UnbindFromArmor()
{
    if (UArmorComponent* Armor = BoundArmor.Get())
    {
        Armor->OnArmorStateChanged.RemoveDynamic(this, &UDDArmorStatusWidget::HandleArmorStateChanged);
    }
    BoundArmor.Reset();

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(WaitArmorTimerHandle);
    }
}

void UDDArmorStatusWidget::RefreshFromArmor()
{
    const UArmorComponent* Armor = BoundArmor.Get();
    if (!Armor)
    {
        return;
    }

    // 참가자 화면: 방어구 복제값이 아직 안 왔으면 올 때까지 짧게 다시 확인 (②)
    if (Armor->ArmorID.IsNone())
    {
        SetVisibility(ESlateVisibility::Collapsed);
        GetWorld()->GetTimerManager().SetTimer(WaitArmorTimerHandle, this, &UDDArmorStatusWidget::RefreshFromArmor, 0.1f, false);
        return;
    }

    SetVisibility(ESlateVisibility::HitTestInvisible);

    const bool bUnarmored = Armor->GetArmorData().ArmorType == EDDArmorType::Unarmored;

    // TODO: 테이블에 표시 이름 컬럼이 생기면 그걸 사용
    ArmorNameText->SetText(bUnarmored ? LOCTEXT("Unarmored", "방어구 없음") : FText::FromName(Armor->ArmorID));

    // 맨몸은 세 부위 모두 빨강, 그 외에는 남아 있지 않은 부위만 빨강
    SetPartColor(HelmetImage, bUnarmored || !Armor->RemainingParts.Contains(EDDArmorPart::Helmet));
    SetPartColor(ChestImage, bUnarmored || !Armor->RemainingParts.Contains(EDDArmorPart::Chest));
    SetPartColor(LegsImage, bUnarmored || !Armor->RemainingParts.Contains(EDDArmorPart::Legs));
}

void UDDArmorStatusWidget::SetPartColor(UImage* PartImage, bool bBroken) const
{
    PartImage->SetColorAndOpacity(bBroken ? BrokenColor : IntactColor);
}

#undef LOCTEXT_NAMESPACE