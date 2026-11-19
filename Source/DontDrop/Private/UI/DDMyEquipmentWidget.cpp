#include "UI/DDMyEquipmentWidget.h"
#include "UI/DDUIStyle.h"
#include "Combat/CombatComponent.h"
#include "Combat/DDCombatTypes.h"
#include "System/DDGameState.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDMyEquipment"

namespace
{
    constexpr float ReadRetryInterval = 0.1f;     // 복제 대기
    constexpr float PartsRecheckDelay = 0.3f;     // 라운드 변경과 방어구 복제의 도착 순서가 엇갈릴 때 대비
}

// ───────── 모양 ─────────

void UDDMyEquipmentWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!Border_WeaponIcon || !Img_Weapon || !Txt_Weapon || !Border_ArmorIcon || !Img_Armor || !Txt_Armor)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();

    if (Border_Panel)
    {
        FLinearColor HudFill = Style->Background;
        HudFill.A = 0.9f;
        Border_Panel->SetBrush(Style->MakeRoundedBrush(HudFill, 18.f));
        Border_Panel->SetPadding(FMargin(12.f));
    }

    for (UBorder* IconBorder : { Border_WeaponIcon.Get(), Border_ArmorIcon.Get() })
    {
        IconBorder->SetBrush(Style->MakeRoundedBrush(Style->PanelRaised, 12.f));
        IconBorder->SetPadding(FMargin(10.f));
        IconBorder->SetHorizontalAlignment(HAlign_Center);
        IconBorder->SetVerticalAlignment(VAlign_Center);
    }
    for (UImage* Icon : { Img_Weapon.Get(), Img_Armor.Get() })
    {
        Icon->SetDesiredSizeOverride(FVector2D(28.f, 28.f));
        Icon->SetColorAndOpacity(Style->TextMain);
    }

    FSlateFontInfo Font = Style->BodyFont.HasValidFont() ? Style->BodyFont : Txt_Weapon->GetFont();
    if (Style->BodyFont.HasValidFont())
    {
        Font.TypefaceFontName = FName(TEXT("Bold"));
    }
    Font.Size = 15;
    for (UTextBlock* Text : { Txt_Weapon.Get(), Txt_Armor.Get() })
    {
        Text->SetFont(Font);
        Text->SetColorAndOpacity(FSlateColor(Style->TextMain));
    }

    if (IsDesignTime())
    {
        Txt_Weapon->SetText(FText::FromString(TEXT("Weapon")));
        Txt_Armor->SetText(FText::FromString(TEXT("Armor")));
        SetPartColor(HelmetImage, false);
        SetPartColor(ChestImage, false);
        SetPartColor(LegsImage, true);   // 미리보기: 다리 부서짐
    }
}

// ───────── 연결 ─────────

void UDDMyEquipmentWidget::BindData()
{
    Super::BindData();

    // 라운드 변경 (부위 복구) 알림
    if (ADDGameState* GameState = GetWorld()->GetGameState<ADDGameState>())
    {
        BoundGameState = GameState;
        LastRoundId = GameState->GetMatchData().RoundId;
        MatchStateHandle = GameState->OnMatchStateChanged.AddUObject(this, &UDDMyEquipmentWidget::HandleMatchStateChanged);
    }

    APlayerController* PlayerController = GetOwningPlayer();
    if (!PlayerController)
    {
        return;
    }

    BoundPlayerController = PlayerController;
    PlayerController->OnPossessedPawnChanged.AddUniqueDynamic(this, &UDDMyEquipmentWidget::HandlePossessedPawnChanged);
    BindToPawn(PlayerController->GetPawn());
}

void UDDMyEquipmentWidget::UnbindData()
{
    if (ADDGameState* GameState = BoundGameState.Get())
    {
        GameState->OnMatchStateChanged.Remove(MatchStateHandle);
    }
    BoundGameState.Reset();

    if (BoundPlayerController.IsValid())
    {
        BoundPlayerController->OnPossessedPawnChanged.RemoveDynamic(this, &UDDMyEquipmentWidget::HandlePossessedPawnChanged);
    }
    BoundPlayerController.Reset();

    UnbindFromPawn();
    Super::UnbindData();
}

void UDDMyEquipmentWidget::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
    BindToPawn(NewPawn);
}

void UDDMyEquipmentWidget::BindToPawn(APawn* Pawn)
{
    UnbindFromPawn();

    if (!Pawn)
    {
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    BoundPawn = Pawn;
    if (UArmorComponent* Armor = Pawn->FindComponentByClass<UArmorComponent>())
    {
        BoundArmor = Armor;
        Armor->OnArmorStateChanged.AddUniqueDynamic(this, &UDDMyEquipmentWidget::HandleArmorStateChanged);
    }

    TryReadEquipment();
}

void UDDMyEquipmentWidget::UnbindFromPawn()
{
    if (UArmorComponent* Armor = BoundArmor.Get())
    {
        Armor->OnArmorStateChanged.RemoveDynamic(this, &UDDMyEquipmentWidget::HandleArmorStateChanged);
    }
    BoundArmor.Reset();
    BoundPawn.Reset();

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ReadRetryTimerHandle);
        World->GetTimerManager().ClearTimer(PartsRecheckTimerHandle);
    }
}

// ───────── 장비 (한 번) ─────────

void UDDMyEquipmentWidget::TryReadEquipment()
{
    const APawn* Pawn = BoundPawn.Get();
    const UCombatComponent* Combat = Pawn ? Pawn->FindComponentByClass<UCombatComponent>() : nullptr;
    const UArmorComponent* Armor = BoundArmor.Get();
    if (!Combat || !Armor)
    {
        SetVisibility(ESlateVisibility::Collapsed);   // 장비가 없는 Pawn (관전 등)
        return;
    }

    // 참가자 화면: 복제값이 아직 안 왔으면 올 때까지 짧게 다시 확인
    if (Combat->WeaponID.IsNone() || Armor->ArmorID.IsNone())
    {
        SetVisibility(ESlateVisibility::Collapsed);
        GetWorld()->GetTimerManager().SetTimer(ReadRetryTimerHandle, this, &UDDMyEquipmentWidget::TryReadEquipment, ReadRetryInterval, false);
        return;
    }

    SetVisibility(ESlateVisibility::HitTestInvisible);

    // 이름·아이콘은 게임에서 실제로 쓰는 컴포넌트 데이터에서 (클라이언트도 OnRep에서 채워짐)
    const FDDWeaponRow WeaponData = Combat->GetWeaponData();
    Txt_Weapon->SetText(WeaponData.DisplayName.IsEmpty() ? FText::FromName(Combat->WeaponID) : WeaponData.DisplayName);
    if (UTexture2D* WeaponIcon = WeaponData.Icon ? WeaponData.Icon.Get() : FallbackWeaponIcon.Get())
    {
        Img_Weapon->SetBrushFromTexture(WeaponIcon);
    }

    const FDDArmorRow ArmorData = Armor->GetArmorData();
    const bool bUnarmored = ArmorData.ArmorType == EDDArmorType::Unarmored;
    if (bUnarmored)
    {
        Txt_Armor->SetText(LOCTEXT("Unarmored", "방어구 없음"));
    }
    else
    {
        Txt_Armor->SetText(ArmorData.DisplayName.IsEmpty() ? FText::FromName(Armor->ArmorID) : ArmorData.DisplayName);
    }
    if (UTexture2D* ArmorIcon = ArmorData.Icon ? ArmorData.Icon.Get() : FallbackArmorIcon.Get())
    {
        Img_Armor->SetBrushFromTexture(ArmorIcon);
    }

    RefreshParts();
}

// ───────── 부위 ─────────

void UDDMyEquipmentWidget::HandleArmorStateChanged(const FArmorSnapshot& State)
{
    // 알림 시점에는 컴포넌트 값이 이미 갱신되어 있음 (서버, 클라이언트 모두)
    RefreshParts();
}

void UDDMyEquipmentWidget::HandleMatchStateChanged(const FMatchStateData& MatchData)
{
    if (MatchData.RoundId == LastRoundId)
    {
        return;
    }
    LastRoundId = MatchData.RoundId;

    // 새 라운드: 부위가 복구됨 (이건 OnArmorStateChanged가 오지 않음)
    RefreshParts();
    GetWorld()->GetTimerManager().SetTimer(PartsRecheckTimerHandle, this, &UDDMyEquipmentWidget::RefreshParts, PartsRecheckDelay, false);
}

void UDDMyEquipmentWidget::RefreshParts()
{
    const UArmorComponent* Armor = BoundArmor.Get();
    if (!Armor || Armor->ArmorID.IsNone())
    {
        return;
    }

    // 맨몸은 세 부위 모두 부서짐 표시, 그 외에는 남아 있지 않은 부위만
    const bool bUnarmored = Armor->GetArmorData().ArmorType == EDDArmorType::Unarmored;
    SetPartColor(HelmetImage, bUnarmored || !Armor->RemainingParts.Contains(EDDArmorPart::Helmet));
    SetPartColor(ChestImage, bUnarmored || !Armor->RemainingParts.Contains(EDDArmorPart::Chest));
    SetPartColor(LegsImage, bUnarmored || !Armor->RemainingParts.Contains(EDDArmorPart::Legs));
}

void UDDMyEquipmentWidget::SetPartColor(UImage* PartImage, bool bBroken) const
{
    if (!PartImage)
    {
        return;
    }

    // 정상 = 흰색, 부서짐 = 코랄 (스타일 에셋 색)
    const UDDUIStyle* Style = UDDUIStyle::Get();
    const FDDButtonColors* Danger = Style->ButtonColors.Find(EDDButtonStyle::Danger);
    PartImage->SetColorAndOpacity(bBroken ? (Danger ? Danger->Fill : FLinearColor::Red) : Style->TextMain);
}

#undef LOCTEXT_NAMESPACE