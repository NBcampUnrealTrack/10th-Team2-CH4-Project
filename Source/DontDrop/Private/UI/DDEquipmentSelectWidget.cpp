#include "UI/DDEquipmentSelectWidget.h"
#include "UI/DDEquipmentCardWidget.h"
#include "UI/DDUISubsystem.h"
#include "System/DDGameInstance.h"
#include "System/DDLobbyPlayerState.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Engine/DataTable.h"

void UDDEquipmentSelectWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    ConfirmButton->OnClicked.AddDynamic(this, &UDDEquipmentSelectWidget::HandleConfirmClicked);
    CloseButton->OnClicked.AddDynamic(this, &UDDEquipmentSelectWidget::HandleCloseClicked);

    if (!CardClass)
    {
        UE_LOG(LogTemp, Error, TEXT("[%s] CardClass is not set. Check WBP Class Defaults."), *GetClass()->GetName());
    }
}

void UDDEquipmentSelectWidget::BindData()
{
    Super::BindData();

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    if (!GameInstance)
    {
        return;
    }

    // 카드 만들기 (테이블의 행 개수만큼)
    BuildCards(WeaponListPanel, GameInstance->WeaponTable.LoadSynchronous(), WeaponCards);
    BuildCards(ArmorListPanel, GameInstance->ArmorTable.LoadSynchronous(), ArmorCards);

    for (UDDEquipmentCardWidget* Card : WeaponCards)
    {
        Card->OnCardClicked.AddUObject(this, &UDDEquipmentSelectWidget::HandleWeaponCardClicked);
    }
    for (UDDEquipmentCardWidget* Card : ArmorCards)
    {
        Card->OnCardClicked.AddUObject(this, &UDDEquipmentSelectWidget::HandleArmorCardClicked);
    }

    // 현재 장비가 선택된 상태로 시작
    if (const ADDLobbyPlayerState* LobbyPlayerState = GetOwningPlayerState<ADDLobbyPlayerState>())
    {
        SelectedWeaponId = LobbyPlayerState->GetWeaponId();
        SelectedArmorId = LobbyPlayerState->GetArmorId();
    }
    RefreshSelection();
}

void UDDEquipmentSelectWidget::BuildCards(UPanelWidget* Panel, const UDataTable* Table, TArray<TObjectPtr<UDDEquipmentCardWidget>>& OutCards)
{
    Panel->ClearChildren();   // 디자이너 미리보기 카드 제거
    OutCards.Empty();

    if (!Table || !CardClass)
    {
        return;
    }

    for (const FName& RowName : Table->GetRowNames())
    {
        // Keep prototype weapons console-only until the UI team adds their selection cards.
        if (Panel == WeaponListPanel && (RowName == TEXT("Unarmed")
            || RowName == TEXT("ChargeShield") || RowName == TEXT("TerrainHammer"))) { continue; }
        UDDEquipmentCardWidget* Card = CreateWidget<UDDEquipmentCardWidget>(this, CardClass);
        if (!Card)
        {
            continue;
        }

        // TODO: DisplayName 칼럼 추가 후 행의 DisplayName 사용
        Card->SetCard(RowName, FText::FromName(RowName));
        Panel->AddChild(Card);
        OutCards.Add(Card);
    }
}

void UDDEquipmentSelectWidget::RefreshSelection()
{
    for (UDDEquipmentCardWidget* Card : WeaponCards)
    {
        Card->SetSelected(Card->GetEquipmentId() == SelectedWeaponId);
    }
    for (UDDEquipmentCardWidget* Card : ArmorCards)
    {
        Card->SetSelected(Card->GetEquipmentId() == SelectedArmorId);
    }
}

void UDDEquipmentSelectWidget::HandleWeaponCardClicked(UDDEquipmentCardWidget* Card)
{
    SelectedWeaponId = Card->GetEquipmentId();
    RefreshSelection();
}

void UDDEquipmentSelectWidget::HandleArmorCardClicked(UDDEquipmentCardWidget* Card)
{
    SelectedArmorId = Card->GetEquipmentId();
    RefreshSelection();
}

void UDDEquipmentSelectWidget::HandleConfirmClicked()
{
    if (ADDLobbyPlayerState* LobbyPlayerState = GetOwningPlayerState<ADDLobbyPlayerState>())
    {
        LobbyPlayerState->ServerSelectEquipment(SelectedWeaponId, SelectedArmorId);
    }
    HandleCloseClicked();
}

void UDDEquipmentSelectWidget::HandleCloseClicked()
{
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->CloseTopPopup();
    }
}