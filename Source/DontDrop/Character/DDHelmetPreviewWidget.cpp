#include "DDHelmetPreviewWidget.h"
#include "DontDropCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "System/DDUnlockSubsystem.h"
#include "UI/DDUIStyle.h"
#include "Styling/CoreStyle.h"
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
	if (CanSelectFace(Index)) FaceIndex = Index;
}

bool UDDHelmetPreviewWidget::CanSelectFace(int32 Index) const
{
	const auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
	return Character && Character->CanSelectFace(Index);
}

void UDDHelmetPreviewWidget::OpenPreview()
{
	bStandalonePreview = true;
	AddToPlayerScreen(100);
}

void UDDHelmetPreviewWidget::NativeConstruct()
{
	ReadAppearanceSelection();
	if (auto* PC = GetOwningPlayer(); bStandalonePreview && PC)
	{
		bPreviousCursor = PC->bShowMouseCursor;
		PC->SetShowMouseCursor(true);
	}
	Super::NativeConstruct();
}

void UDDHelmetPreviewWidget::ReadAppearanceSelection()
{
	SelectedIndex = 0;
	FaceIndex = 0;
	if (const auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn()))
	{
		for (const auto& Choice : Character->GetAppearanceSelections())
		{
			if (Choice.RowName == FaceRow && Character->CanSelectFace(Choice.PartIndex)) FaceIndex = Choice.PartIndex;
			if (Choice.RowName == HelmetRow && Character->CanSelectHelmet(Choice.PartIndex)) SelectedIndex = Choice.PartIndex;
		}
	}
}

void UDDHelmetPreviewWidget::NativeDestruct()
{
	if (auto* PC = GetOwningPlayer(); bStandalonePreview && PC) PC->SetShowMouseCursor(bPreviousCursor);
	Super::NativeDestruct();
}

void UDDHelmetPreviewWidget::ApplySelection()
{
	auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
	if (!Character || !Character->CanSelectHelmet(SelectedIndex) || !Character->CanSelectFace(FaceIndex)) return;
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

	const UDDUIStyle* Style = UDDUIStyle::Get();
	FSlateFontInfo HeadingFont = Style->TitleFont.HasValidFont()
		? Style->TitleFont : FCoreStyle::GetDefaultFontStyle("Bold", 20);
	HeadingFont.Size = 20;
	FSlateFontInfo ChoiceFont = Style->ButtonFont.HasValidFont()
		? Style->ButtonFont : FCoreStyle::GetDefaultFontStyle("Bold", 16);
	ChoiceFont.Size = 16;
	FSlateFontInfo DetailFont = Style->BodyFont.HasValidFont()
		? Style->BodyFont : FCoreStyle::GetDefaultFontStyle("Regular", 12);
	DetailFont.Size = 12;

	AppearanceButtonStyle.SetNormal(Style->MakeRoundedBrush(FLinearColor::White, Style->SmallCornerRadius));
	AppearanceButtonStyle.SetHovered(Style->MakeRoundedBrush(FLinearColor(0.87f, 0.87f, 0.87f), Style->SmallCornerRadius));
	AppearanceButtonStyle.SetPressed(Style->MakeRoundedBrush(FLinearColor(0.73f, 0.73f, 0.73f), Style->SmallCornerRadius));
	AppearanceButtonStyle.SetDisabled(Style->MakeRoundedBrush(Style->DisabledFill, Style->SmallCornerRadius));
	AppearanceButtonStyle.SetNormalPadding(FMargin(0.f));
	AppearanceButtonStyle.SetPressedPadding(FMargin(0.f));

	const TSharedRef<SVerticalBox> Body = SNew(SVerticalBox);
	const auto AddChoiceRow = [&](const FText& Heading, TArrayView<const TCHAR* const> Labels, bool bHelmet)
	{
		Body->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)
		[
			SNew(STextBlock).Text(Heading).Font(HeadingFont).ColorAndOpacity(Style->TextMain)
		];

		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 Index = 0; Index < Labels.Num(); ++Index)
		{
			const FText Label = FText::FromString(Labels[Index]);
			const int32 Requirement = bHelmet
				? UDDUnlockSubsystem::GetRequiredHelmetWins(Index)
				: UDDUnlockSubsystem::GetRequiredFaceKills(Index);
			const FText RequirementText = FText::Format(bHelmet
				? NSLOCTEXT("DDHelmet", "WinsRequired", "누적 {0}승")
				: NSLOCTEXT("DDHelmet", "KillsRequired", "누적 {0}킬"), Requirement);
			const auto CanSelectChoice = [this, Index, bHelmet]
			{
				return bHelmet ? CanSelectHelmet(Index) : CanSelectFace(Index);
			};
			const auto IsSelectedChoice = [this, Index, bHelmet]
			{
				return Index == (bHelmet ? SelectedIndex : FaceIndex);
			};

			Row->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, Index + 1 < Labels.Num() ? 8.f : 0.f, 0.f)
			[
				SNew(SButton)
				.ButtonStyle(&AppearanceButtonStyle)
				.ButtonColorAndOpacity_Lambda([Style, CanSelectChoice, IsSelectedChoice]() -> FSlateColor
				{
					if (!CanSelectChoice()) return FLinearColor::White;
					return IsSelectedChoice() ? Style->Highlight : Style->PanelRaised;
				})
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.ContentPadding(FMargin(8.f, 10.f))
				.IsEnabled_Lambda(CanSelectChoice)
				.OnClicked_Lambda([this, Index, bHelmet]
				{
					if (bHelmet) SelectHelmet(Index);
					else SelectFace(Index);
					return FReply::Handled();
				})
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Text(Label).Font(ChoiceFont)
						.ColorAndOpacity_Lambda([Style, CanSelectChoice, IsSelectedChoice]() -> FSlateColor
						{
							if (!CanSelectChoice()) return Style->DisabledText;
							return IsSelectedChoice() ? Style->Background : Style->TextMain;
						})
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Text(RequirementText).Font(DetailFont).ColorAndOpacity(Style->DisabledText)
						.Visibility_Lambda([CanSelectChoice, Requirement]
						{
							return Requirement > 0 && !CanSelectChoice() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
						})
					]
				]
			];
		}
		Body->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)[Row];
	};

	AddChoiceRow(NSLOCTEXT("DDHelmet", "HeadwearHeading", "모자"), MakeArrayView(HelmetLabels), true);
	AddChoiceRow(NSLOCTEXT("DDHelmet", "FaceHeading", "표정"), MakeArrayView(FaceLabels), false);

	Body->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 8.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
		[
			SNew(SButton).ButtonStyle(&AppearanceButtonStyle)
			.ButtonColorAndOpacity(Style->PanelRaised).ContentPadding(FMargin(16.f, 8.f))
			.OnClicked_Lambda([this]
			{
				if (!OnBackRequested.ExecuteIfBound()) RemoveFromParent();
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(NSLOCTEXT("DDHelmet", "Back", "뒤로"))
				.Font(ChoiceFont).ColorAndOpacity(Style->TextMain)
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton).ButtonStyle(&AppearanceButtonStyle)
			.ButtonColorAndOpacity(Style->Accent).ContentPadding(FMargin(16.f, 8.f))
			.OnClicked_Lambda([this] { ApplySelection(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(NSLOCTEXT("DDHelmet", "Apply", "적용"))
				.Font(ChoiceFont).ColorAndOpacity(Style->Background)
			]
		]
	];

	if (!bStandalonePreview) return Body;
	return SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(24)
	[
		SNew(SBorder).Padding(16).BorderImage(&AppearanceButtonStyle.Normal).BorderBackgroundColor(Style->Panel)
		[Body]
	];
}
