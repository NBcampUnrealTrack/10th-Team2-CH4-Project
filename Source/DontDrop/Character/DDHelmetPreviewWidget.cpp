#include "DDHelmetPreviewWidget.h"
#include "DontDropCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FName HelmetRow(TEXT("Helmet"));
	const FName FaceRow(TEXT("Face"));
	const TCHAR* const FaceLabels[] = { TEXT("기본 표정"), TEXT("웃음"), TEXT("윙크"), TEXT("화남") };
	const TCHAR* const HelmetLabels[] = { TEXT("기본 투구"), TEXT("중절모"), TEXT("왕관") };
#if !UE_BUILD_SHIPPING
	FAutoConsoleCommandWithWorld OpenHelmetPreview(TEXT("DD.HelmetUI"), TEXT("Open the local helmet selection panel."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			if (!PC || !PC->IsLocalController() || !Cast<ADontDropCharacter>(PC->GetPawn())) return;
			TArray<UUserWidget*> Existing;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(PC, Existing, UDDHelmetPreviewWidget::StaticClass(), true);
			if (Existing.IsEmpty())
				if (auto* Panel = CreateWidget<UDDHelmetPreviewWidget>(PC)) Panel->OpenPreview();
		}));
#endif
}

void UDDHelmetPreviewWidget::SelectHelmet(int32 Index)
{
	if (CanSelectHelmet(Index)) SelectedIndex = Index;
}

bool UDDHelmetPreviewWidget::CanSelectHelmet(int32 Index) const
{
	const auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
	return Character && Character->CanSelectHelmet(Index);
}

void UDDHelmetPreviewWidget::SelectFace(int32 Index)
{
	if (Index >= 0 && Index < UE_ARRAY_COUNT(FaceLabels)) FaceIndex = Index;
}

void UDDHelmetPreviewWidget::OpenPreview()
{
	bStandalonePreview = true;
	AddToPlayerScreen(100);
}

void UDDHelmetPreviewWidget::NativeConstruct()
{
	SelectedIndex = 0;
	FaceIndex = 0;
	if (auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn()))
		for (const auto& Choice : Character->GetAppearanceSelections())
			{
			if (Choice.RowName == FaceRow && Choice.PartIndex >= 0 && Choice.PartIndex < 4) FaceIndex = Choice.PartIndex;
			if (Choice.RowName == HelmetRow && Character->CanSelectHelmet(Choice.PartIndex)) SelectedIndex = Choice.PartIndex;
		}
	if (auto* PC = GetOwningPlayer(); bStandalonePreview && PC)
	{
		bPreviousCursor = PC->bShowMouseCursor;
		PC->SetShowMouseCursor(true);
	}
	Super::NativeConstruct();
}

void UDDHelmetPreviewWidget::NativeDestruct()
{
	if (auto* PC = GetOwningPlayer(); bStandalonePreview && PC) PC->SetShowMouseCursor(bPreviousCursor);
	Super::NativeDestruct();
}

void UDDHelmetPreviewWidget::ApplySelection()
{
	auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
	if (!Character || !Character->CanSelectHelmet(SelectedIndex)) return;
	auto Choices = Character->GetAppearanceSelections();
	auto* Helmet = Choices.FindByPredicate([](const auto& Entry){ return Entry.RowName == HelmetRow; });
	if (!Helmet) Helmet = &Choices.AddDefaulted_GetRef();
	Helmet->RowName = HelmetRow;
	Helmet->PartIndex = SelectedIndex;
	auto* Face = Choices.FindByPredicate([](const auto& Entry){ return Entry.RowName == FaceRow; });
	if (!Face) Face = &Choices.AddDefaulted_GetRef();
	Face->RowName = FaceRow;
	Face->PartIndex = FaceIndex;
	Character->ApplyAppearanceSelections(Choices);
}

TSharedRef<SWidget> UDDHelmetPreviewWidget::RebuildWidget()
{
	if (WidgetTree && WidgetTree->RootWidget)
	{
		const auto* RootPanel = Cast<UPanelWidget>(WidgetTree->RootWidget);
		if (!RootPanel || RootPanel->GetChildrenCount() > 0) return Super::RebuildWidget();
	}
	auto Buttons = SNew(SVerticalBox);
	Buttons->AddSlot().AutoHeight()[SNew(STextBlock).Text_Lambda([this] { return FText::Format(NSLOCTEXT("DDHelmet","Selection","선택: {0}"), FText::FromString(HelmetLabels[SelectedIndex])); })];
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(HelmetLabels); ++Index)
	{
		Buttons->AddSlot().AutoHeight()
		[
			SNew(SButton)
			.Text(FText::FromString(HelmetLabels[Index]))
			.IsEnabled_Lambda([this, Index] { return CanSelectHelmet(Index); })
			.OnClicked_Lambda([this, Index] { SelectHelmet(Index); return FReply::Handled(); })
		];
	}
	Buttons->AddSlot().AutoHeight()[SNew(STextBlock).Text_Lambda([this] { return FText::FromString(FString::Printf(TEXT("표정: %s"), FaceLabels[FaceIndex])); })];
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(FaceLabels); ++Index)
		Buttons->AddSlot().AutoHeight()[SNew(SButton).Text(FText::FromString(FaceLabels[Index])).OnClicked_Lambda([this,Index]{ FaceIndex = Index; return FReply::Handled(); })];
	Buttons->AddSlot().AutoHeight()[SNew(SButton).Text(NSLOCTEXT("DDHelmet","Apply","적용")).OnClicked_Lambda([this]{ ApplySelection(); return FReply::Handled(); })];
	Buttons->AddSlot().AutoHeight()[SNew(SButton).Text(NSLOCTEXT("DDHelmet","Reset","기본 투구로 초기화")).OnClicked_Lambda([this]{ SelectedIndex = 0; ApplySelection(); return FReply::Handled(); })];
	if (bStandalonePreview) Buttons->AddSlot().AutoHeight()[SNew(SButton).Text(NSLOCTEXT("DDHelmet","Close","닫기")).OnClicked_Lambda([this]{ RemoveFromParent(); return FReply::Handled(); })];
	return SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(24)[SNew(SBorder).Padding(10)[Buttons]];
}
