#include "UI/DDEquipmentPopupWidget.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDPopupFrameWidget.h"
#include "UI/DDUISubsystem.h"
#include "Character/DDHelmetPreviewWidget.h"
#include "System/DDGameInstance.h"
#include "System/DDLobbyPlayerState.h"
#include "System/DDUnlockSubsystem.h"
#include "Combat/DDCombatTypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/DataTable.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "DDEquipmentPopup"

void UDDEquipmentPopupWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();   // Frame 닫기 연결 (UDDPopupWidget)

	if (Btn_Cancel)
	{
		Btn_Cancel->OnClicked.AddDynamic(this, &ThisClass::HandleCancelClicked);
	}
	if (Btn_Confirm)
	{
		Btn_Confirm->OnClicked.AddDynamic(this, &ThisClass::HandleConfirmClicked);
	}

	// 장비 목록은 게임 중에 바뀌지 않으므로 카드는 한 번만 만든다
	BuildCards(MakeWeaponCardData(), HBox_Weapons, WeaponCards);
	BuildCards(MakeArmorCardData(), HBox_Armors, ArmorCards);
	CreateProgressText();
	CreateCustomizationPage();
}

void UDDEquipmentPopupWidget::CreateCustomizationPage()
{
	static const FName ContentSlot(TEXT("Slot_Content"));
	UWidget* EquipmentPage = Frame ? Frame->GetContentForSlot(ContentSlot) : nullptr;
	if (!WidgetTree || !EquipmentPage || !Btn_Confirm) return;

	UWidget* ArmorSection = HBox_Armors;
	while (ArmorSection && !Cast<UVerticalBox>(ArmorSection->GetParent()))
	{
		ArmorSection = ArmorSection->GetParent();
	}
	if (!ArmorSection) return;
	UVerticalBox* ArmorColumn = CastChecked<UVerticalBox>(ArmorSection->GetParent());

	CustomizationPage = WidgetTree->FindWidget<UDDHelmetPreviewWidget>(TEXT("CharacterAppearance"));
	if (!CustomizationPage)
	{
		CustomizationPage = CreateWidget<UDDHelmetPreviewWidget>(GetOwningPlayer());
	}
	UDDButtonWidget* CustomizeButton = CreateWidget<UDDButtonWidget>(GetOwningPlayer(), Btn_Confirm->GetClass());
	if (!CustomizationPage || !CustomizeButton) return;

	CustomizeButton->SetButtonStyle(EDDButtonStyle::Neutral);
	CustomizeButton->SetLabel(LOCTEXT("Customization", "커스터마이징"));
	CustomizeButton->OnClicked.AddDynamic(this, &ThisClass::OpenCustomization);
	if (UVerticalBoxSlot* ButtonSlot = Cast<UVerticalBoxSlot>(ArmorColumn->InsertChildAt(
		ArmorColumn->GetChildIndex(ArmorSection) + 1, CustomizeButton)))
	{
		ButtonSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		ButtonSlot->SetHorizontalAlignment(HAlign_Left);
	}

	CustomizationPage->RemoveFromParent();
	CustomizationPage->SetOwningPlayer(GetOwningPlayer());
	CustomizationPage->OnBackRequested.BindUObject(this, &ThisClass::CloseCustomization);
	EquipmentTitle = Frame->GetTitle();
	EquipmentPages = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass());
	Frame->SetContentForSlot(ContentSlot, EquipmentPages);
	EquipmentPages->AddChild(EquipmentPage);
	EquipmentPages->AddChild(CustomizationPage);
	EquipmentPages->SetActiveWidget(EquipmentPage);
}

void UDDEquipmentPopupWidget::OpenCustomization()
{
	if (!EquipmentPages || !CustomizationPage || bWaitingForServer) return;
	CustomizationPage->ReadAppearanceSelection();
	EquipmentPages->SetActiveWidget(CustomizationPage);
	Frame->SetTitle(LOCTEXT("Customization", "커스터마이징"));
	Frame->SetKeyboardFocus();
}

void UDDEquipmentPopupWidget::CloseCustomization()
{
	EquipmentPages->SetActiveWidgetIndex(0);
	Frame->SetTitle(EquipmentTitle);
	Frame->SetKeyboardFocus();
}

void UDDEquipmentPopupWidget::HandleCloseRequested()
{
	if (EquipmentPages && EquipmentPages->GetActiveWidget() == CustomizationPage)
	{
		CloseCustomization();
		return;
	}
	Super::HandleCloseRequested();
}

void UDDEquipmentPopupWidget::CreateProgressText()
{
	// Place the summary above the equipment columns in the existing popup layout.
	TSet<const UWidget*> ArmorAncestors;
	for (const UWidget* Armor = HBox_Armors; Armor; Armor = Armor->GetParent())
	{
		ArmorAncestors.Add(Armor);
	}
	UVerticalBox* ProgressContainer = nullptr;
	UWidget* EquipmentSection = nullptr;
	for (UWidget* Child = HBox_Weapons; Child && Child->GetParent(); Child = Child->GetParent())
	{
		UVerticalBox* Column = Cast<UVerticalBox>(Child->GetParent());
		if (!Column) continue;
		const bool bContainsBothColumns = ArmorAncestors.Contains(Column);
		if (!ProgressContainer || bContainsBothColumns)
		{
			ProgressContainer = Column;
			EquipmentSection = Child;
		}
		if (bContainsBothColumns) break;
	}
	if (!WidgetTree || !ProgressContainer) return;

	ProgressText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("EquipmentProgressText"));
	const UDDUIStyle* Style = UDDUIStyle::Get();
	FSlateFontInfo Font = Style->BodyFont.HasValidFont() ? Style->BodyFont : ProgressText->GetFont();
	Font.Size = 16;
	ProgressText->SetFont(Font);
	ProgressText->SetColorAndOpacity(FSlateColor(Style->TextSub));
	ProgressText->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UVerticalBoxSlot* ProgressSlot = Cast<UVerticalBoxSlot>(ProgressContainer->InsertChildAt(
		ProgressContainer->GetChildIndex(EquipmentSection), ProgressText)))
	{
		ProgressSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}
}

void UDDEquipmentPopupWidget::RefreshProgressText()
{
	if (!ProgressText) return;
	UDDUnlockSubsystem* Unlocks = BoundUnlocks.Get();
	ProgressText->SetText(FText::Format(LOCTEXT("EquipmentProgress", "누적 승리 {0}회   |   킬 {1}회   |   플레이 {2}회"),
		Unlocks ? Unlocks->GetProgress(EDDUnlockStat::Wins) : 0,
		Unlocks ? Unlocks->GetProgress(EDDUnlockStat::Kills) : 0,
		Unlocks ? Unlocks->GetProgress(EDDUnlockStat::MatchesPlayed) : 0));
}

void UDDEquipmentPopupWidget::HandleUnlockProfileChanged()
{
	RefreshProgressText();
	RefreshCards();
}

void UDDEquipmentPopupWidget::BindData()
{
	Super::BindData();
	if (UDDUnlockSubsystem* Unlocks = ULocalPlayer::GetSubsystem<UDDUnlockSubsystem>(GetOwningLocalPlayer()))
	{
		BoundUnlocks = Unlocks;
		Unlocks->OnUnlockProfileChanged.AddUniqueDynamic(this, &ThisClass::HandleUnlockProfileChanged);
	}
	RefreshProgressText();

	// 내 PlayerState 구독: 장비가 바뀌면 / 거절되면 알림
	if (ADDLobbyPlayerState* LobbyPlayerState = GetMyLobbyPlayerState())
	{
		BoundPlayerState = LobbyPlayerState;
		EquipmentChangedHandle = LobbyPlayerState->OnEquipmentChanged.AddUObject(this, &ThisClass::HandleEquipmentChanged);
		EquipmentRejectedHandle = LobbyPlayerState->OnEquipmentRejected.AddUObject(this, &ThisClass::HandleEquipmentRejected);
	}

	// 열 때는 "지금 장착한 것"이 선택된 상태로 시작
	ReadEquippedFromPlayerState();
	SelectedWeaponId = EquippedWeaponId;
	SelectedArmorId = EquippedArmorId;
	SetWaitingForServer(false);
}

void UDDEquipmentPopupWidget::UnbindData()
{
	if (UDDUnlockSubsystem* Unlocks = BoundUnlocks.Get())
	{
		Unlocks->OnUnlockProfileChanged.RemoveDynamic(this, &ThisClass::HandleUnlockProfileChanged);
	}
	BoundUnlocks.Reset();

	if (ADDLobbyPlayerState* LobbyPlayerState = BoundPlayerState.Get())
	{
		LobbyPlayerState->OnEquipmentChanged.Remove(EquipmentChangedHandle);
		LobbyPlayerState->OnEquipmentRejected.Remove(EquipmentRejectedHandle);
	}
	BoundPlayerState.Reset();
	EquipmentChangedHandle.Reset();
	EquipmentRejectedHandle.Reset();

	Super::UnbindData();
}

TArray<FDDItemCardData> UDDEquipmentPopupWidget::MakeWeaponCardData() const
{
	TArray<FDDItemCardData> Result;

	const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
	const UDataTable* Table = GameInstance ? GameInstance->WeaponTable.LoadSynchronous() : nullptr;
	if (!Table)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DDEquipmentPopupWidget::MakeWeaponCardData] WeaponTable not set"));
		return Result;
	}

	// 행 순서 = 데이터 테이블에 적힌 순서
	for (const FName& RowName : Table->GetRowNames())
	{
		// 서버가 거절할 장비는 처음부터 보여주지 않는다 (서버와 같은 검증 함수)
		if (!GameInstance->IsValidWeaponId(RowName))
		{
			continue;
		}

		const FDDWeaponRow* Row = Table->FindRow<FDDWeaponRow>(RowName, TEXT("MakeWeaponCardData"), false);
		FDDItemCardData& Data = Result.AddDefaulted_GetRef();
		Data.ItemId = RowName;
		Data.DisplayName = (Row && !Row->DisplayName.IsEmpty()) ? Row->DisplayName : FText::FromName(RowName);
		Data.Icon = (Row && Row->Icon) ? Row->Icon.Get() : FallbackWeaponIcon.Get();
	}
	return Result;
}

TArray<FDDItemCardData> UDDEquipmentPopupWidget::MakeArmorCardData() const
{
	TArray<FDDItemCardData> Result;

	const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
	const UDataTable* Table = GameInstance ? GameInstance->ArmorTable.LoadSynchronous() : nullptr;
	if (!Table)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DDEquipmentPopupWidget::MakeArmorCardData] ArmorTable not set"));
		return Result;
	}

	for (const FName& RowName : Table->GetRowNames())
	{
		if (!GameInstance->IsValidArmorId(RowName))
		{
			continue;
		}

		const FDDArmorRow* Row = Table->FindRow<FDDArmorRow>(RowName, TEXT("MakeArmorCardData"), false);
		FDDItemCardData& Data = Result.AddDefaulted_GetRef();
		Data.ItemId = RowName;
		Data.DisplayName = (Row && !Row->DisplayName.IsEmpty()) ? Row->DisplayName : FText::FromName(RowName);
		Data.Icon = (Row && Row->Icon) ? Row->Icon.Get() : FallbackArmorIcon.Get();
	}
	return Result;
}

void UDDEquipmentPopupWidget::BuildCards(const TArray<FDDItemCardData>& Items, UHorizontalBox* Box, TArray<TObjectPtr<UDDItemCardWidget>>& OutCards)
{
	OutCards.Reset();
	if (!Box)
	{
		return;
	}
	Box->ClearChildren();

	if (!ItemCardClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DDEquipmentPopupWidget::BuildCards] ItemCardClass not set"));
		return;
	}

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		UDDItemCardWidget* Card = CreateWidget<UDDItemCardWidget>(this, ItemCardClass);
		if (!Card)
		{
			continue;
		}

		Card->SetCardData(Items[Index]);
		Card->OnCardClicked.AddDynamic(this, &ThisClass::HandleCardClicked);

		if (UHorizontalBoxSlot* CardSlot = Box->AddChildToHorizontalBox(Card))
		{
			CardSlot->SetPadding(FMargin(Index > 0 ? CardSpacing : 0.f, 0.f, 0.f, 0.f));
			CardSlot->SetVerticalAlignment(VAlign_Top);
		}
		OutCards.Add(Card);
	}
}

void UDDEquipmentPopupWidget::ReadEquippedFromPlayerState()
{
	EquippedWeaponId = NAME_None;
	EquippedArmorId = NAME_None;

	if (const ADDLobbyPlayerState* LobbyPlayerState = BoundPlayerState.Get())
	{
		EquippedWeaponId = LobbyPlayerState->GetWeaponId();
		EquippedArmorId = LobbyPlayerState->GetArmorId();
	}

	// 아직 복제가 안 왔으면 서버와 같은 기본 장비로 표시
	if (const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>())
	{
		if (EquippedWeaponId.IsNone())
		{
			EquippedWeaponId = GameInstance->DefaultWeaponId;
		}
		if (EquippedArmorId.IsNone())
		{
			EquippedArmorId = GameInstance->DefaultArmorId;
		}
	}
}

void UDDEquipmentPopupWidget::RefreshCards()
{
	for (UDDItemCardWidget* Card : WeaponCards)
	{
		const FName Id = Card->GetCardData().ItemId;
		const bool bUnlocked = UDDUnlockSubsystem::CanSelectWeapon(GetOwningPlayer(), Id);
		Card->SetRenderOpacity(bUnlocked ? 1.f : 0.55f);
		const int32 RequiredMatches = UDDUnlockSubsystem::GetRequiredWeaponMatches(Id);
		Card->SetToolTipText(!bUnlocked && RequiredMatches > 0
			? FText::Format(LOCTEXT("WeaponMatchesRequired", "누적 {0}판 플레이 시 해금"), RequiredMatches)
			: FText::GetEmpty());
		Card->SetSelected(Id == SelectedWeaponId);
		Card->SetEquipped(Id == EquippedWeaponId);
	}
	for (UDDItemCardWidget* Card : ArmorCards)
	{
		const FName Id = Card->GetCardData().ItemId;
		Card->SetSelected(Id == SelectedArmorId);
		Card->SetEquipped(Id == EquippedArmorId);
	}

	if (Btn_Confirm)
	{
		Btn_Confirm->SetButtonEnabled(!bWaitingForServer && HasChanges());
	}
}

bool UDDEquipmentPopupWidget::HasChanges() const
{
	return SelectedWeaponId != EquippedWeaponId || SelectedArmorId != EquippedArmorId;
}

void UDDEquipmentPopupWidget::SetWaitingForServer(bool bWaiting)
{
	bWaitingForServer = bWaiting;

	if (Btn_Confirm)
	{
		Btn_Confirm->SetLabel(bWaiting ? LOCTEXT("Applying", "적용 중...") : LOCTEXT("Confirm", "확인"));
	}
	RefreshCards();
}

ADDLobbyPlayerState* UDDEquipmentPopupWidget::GetMyLobbyPlayerState() const
{
	const APlayerController* PlayerController = GetOwningPlayer();
	return PlayerController ? PlayerController->GetPlayerState<ADDLobbyPlayerState>() : nullptr;
}

void UDDEquipmentPopupWidget::HandleCardClicked(UDDItemCardWidget* ClickedCard)
{
	// 서버 결과를 기다리는 동안에는 선택을 바꾸지 않는다
	if (!ClickedCard || bWaitingForServer)
	{
		return;
	}

	// 어느 줄의 카드인지에 따라 그 줄의 선택만 바꾼다 → 줄마다 하나만 선택
	const FName ClickedId = ClickedCard->GetCardData().ItemId;
	if (WeaponCards.Contains(ClickedCard))
	{
		if (!UDDUnlockSubsystem::CanSelectWeapon(GetOwningPlayer(), ClickedId))
		{
			if (UDDUISubsystem* UISubsystem = GetUISubsystem())
			{
				const int32 RequiredMatches = UDDUnlockSubsystem::GetRequiredWeaponMatches(ClickedId);
				UISubsystem->ShowNotice(RequiredMatches > 0
					? FText::Format(LOCTEXT("WeaponMatchesRequired", "누적 {0}판 플레이 시 해금"), RequiredMatches)
					: LOCTEXT("WeaponLocked", "아직 선택할 수 없는 무기예요."));
			}
			return;
		}
		SelectedWeaponId = ClickedId;
	}
	else if (ArmorCards.Contains(ClickedCard))
	{
		SelectedArmorId = ClickedId;
	}
	RefreshCards();
}

void UDDEquipmentPopupWidget::HandleCancelClicked()
{
	// 확인 전 선택은 팝업과 함께 사라진다. 다음에 열면 장착 중인 장비부터 다시 시작
	RequestClose();
}

void UDDEquipmentPopupWidget::HandleConfirmClicked()
{
	if (!HasChanges() || bWaitingForServer)
	{
		return;
	}

	ADDLobbyPlayerState* LobbyPlayerState = BoundPlayerState.Get();
	if (!LobbyPlayerState)
	{
		return;
	}

	// 바로 닫지 않고 서버 결과를 기다린다 → 성공은 HandleEquipmentChanged, 실패는 HandleEquipmentRejected
	SetWaitingForServer(true);
	LobbyPlayerState->RequestSelectEquipment(SelectedWeaponId, SelectedArmorId);
}

void UDDEquipmentPopupWidget::HandleEquipmentChanged()
{
	ReadEquippedFromPlayerState();

	// 내가 요청한 값이 확정됐으면 성공 → 닫기
	if (bWaitingForServer && !HasChanges())
	{
		RequestClose();
		return;
	}

	// 기다리는 중이 아니면 장착 표시만 갱신 (내가 고르던 선택은 유지)
	RefreshCards();
}

void UDDEquipmentPopupWidget::HandleEquipmentRejected(EDDEquipRejectReason Reason)
{
	SetWaitingForServer(false);

	FText Message;
	switch (Reason)
	{
	case EDDEquipRejectReason::WeaponLocked:
		Message = LOCTEXT("WeaponLocked", "아직 선택할 수 없는 무기예요.");
		break;
	case EDDEquipRejectReason::Ready:
		Message = LOCTEXT("RejectReady", "준비를 취소해야 장비를 바꿀 수 있어요");
		break;
	case EDDEquipRejectReason::Attacking:
		Message = LOCTEXT("RejectAttacking", "공격 중에는 장비를 바꿀 수 없어요");
		break;
	case EDDEquipRejectReason::InvalidItem:
		Message = LOCTEXT("RejectInvalid", "선택할 수 없는 장비예요");
		break;
	default:
		Message = LOCTEXT("RejectFailed", "장비를 바꾸지 못했어요. 다시 시도해 주세요");
		break;
	}

	// 장비 팝업 위에 알림이 쌓인다. 알림을 닫으면 고르던 상태 그대로 다시 확인할 수 있다
	if (UDDUISubsystem* UISubsystem = GetUISubsystem())
	{
		UISubsystem->ShowNotice(Message);
	}
}

#undef LOCTEXT_NAMESPACE
