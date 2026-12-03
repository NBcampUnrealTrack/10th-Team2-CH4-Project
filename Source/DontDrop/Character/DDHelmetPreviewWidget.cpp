#include "DDHelmetPreviewWidget.h"
#include "DontDropCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"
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
	if (Index >= 0 && Index < UE_ARRAY_COUNT(HelmetLabels)) SelectedIndex = Index;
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
			if (Choice.RowName == HelmetRow && Choice.PartIndex >= 0 && Choice.PartIndex < 3) SelectedIndex = Choice.PartIndex;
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
	if (!Character) return;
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
	const FLinearColor Accent(0.12f, 0.78f, 0.88f);
	auto Content = SNew(SVerticalBox);
	Content->AddSlot().AutoHeight().Padding(0, 0, 0, 8)
	[
		SNew(STextBlock).Text(NSLOCTEXT("DDHelmet","Title","캐릭터 외형"))
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).ColorAndOpacity(Accent)
	];

	auto AddSelector = [&](FText Label, bool bHelmet)
	{
		auto Step = [this, bHelmet](int32 Direction)
		{
			const int32 Count = bHelmet ? UE_ARRAY_COUNT(HelmetLabels) : UE_ARRAY_COUNT(FaceLabels);
			const int32 Current = bHelmet ? SelectedIndex : FaceIndex;
			const int32 Next = (Current + Count + Direction) % Count;
			if (bHelmet) SelectHelmet(Next);
			else SelectFace(Next);
			return FReply::Handled();
		};
		Content->AddSlot().AutoHeight().Padding(0, 4)[SNew(STextBlock).Text(Label)];
		Content->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SButton).ContentPadding(FMargin(9,4)).Text(FText::FromString(TEXT("◀"))).OnClicked_Lambda([Step]{return Step(-1);})]
			+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).Text_Lambda([this,bHelmet]{return FText::FromString(bHelmet ? HelmetLabels[SelectedIndex] : FaceLabels[FaceIndex]);})]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SButton).ContentPadding(FMargin(9,4)).Text(FText::FromString(TEXT("▶"))).OnClicked_Lambda([Step]{return Step(1);})]
		];
	};
	AddSelector(NSLOCTEXT("DDHelmet","Headwear","머리 장식"), true);
	AddSelector(NSLOCTEXT("DDHelmet","Expression","표정"), false);
	Content->AddSlot().AutoHeight().Padding(0,6,0,3)[SNew(SButton).HAlign(HAlign_Center).ContentPadding(6).ButtonColorAndOpacity(Accent)
		.Text(NSLOCTEXT("DDHelmet","ApplyAppearance","외형 적용")).OnClicked_Lambda([this]{ ApplySelection(); return FReply::Handled(); })];
	Content->AddSlot().AutoHeight()[SNew(SButton).HAlign(HAlign_Center).Text(NSLOCTEXT("DDHelmet","Reset","기본 투구로 초기화")).OnClicked_Lambda([this]{ SelectHelmet(0); ApplySelection(); return FReply::Handled(); })];
	if (bStandalonePreview)
		Content->AddSlot().AutoHeight().Padding(0,3)[SNew(SButton).HAlign(HAlign_Center).Text(NSLOCTEXT("DDHelmet","Close","닫기")).OnClicked_Lambda([this]{ RemoveFromParent(); return FReply::Handled(); })];
	return SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(FMargin(8))
	[SNew(SBox).WidthOverride(204)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
	.BorderBackgroundColor(FLinearColor(.025f,.035f,.075f,.96f)).Padding(12)[Content]]];
}