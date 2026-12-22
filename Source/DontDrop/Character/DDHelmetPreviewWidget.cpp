#include "DDHelmetPreviewWidget.h"
#include "DontDropCharacter.h"
#include "DDAppearancePreviewActor.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "System/DDUnlockSubsystem.h"
#include "UI/DDUIStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SLeafWidget.h"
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

	// 씬 캡처의 알파는 반대로 저장되므로(배경 = 1) 뒤집어서 그립니다.
	class SCharacterPreviewImage : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCharacterPreviewImage) {}
			SLATE_ARGUMENT(const FSlateBrush*, Brush)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs) { Brush = InArgs._Brush; }
		virtual FVector2D ComputeDesiredSize(float) const override { return Brush->GetImageSize(); }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), Brush,
				ESlateDrawEffect::InvertAlpha, WidgetStyle.GetColorAndOpacityTint());
			return LayerId;
		}

	private:
		const FSlateBrush* Brush = nullptr;
	};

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

bool UDDHelmetPreviewWidget::CanApplySelection() const
{
	return CanSelectHelmet(SelectedIndex) && CanSelectFace(FaceIndex);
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
	PreviewedCharacter.Reset();	// 방어구가 바뀌었을 수 있으니 열 때마다 새로 만듭니다.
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
	if (PreviewActor) PreviewActor->Destroy();
	PreviewActor = nullptr;
	PreviewedCharacter.Reset();
	Super::NativeDestruct();
}

void UDDHelmetPreviewWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateCharacterPreview();
}

void UDDHelmetPreviewWidget::UpdateCharacterPreview()
{
	auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
	if (!Character || !PreviewTarget) return;
	if (!IsValid(PreviewActor))
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		PreviewActor = GetWorld()->SpawnActor<ADDAppearancePreviewActor>(FVector(0.f, 0.f, 50000.f), FRotator::ZeroRotator, Params);
		PreviewedCharacter.Reset();
		if (!PreviewActor) return;
	}
	if (PreviewedCharacter.Get() != Character || PreviewedHelmet != SelectedIndex || PreviewedFace != FaceIndex)
	{
		PreviewActor->Build(*Character, { { HelmetRow, SelectedIndex }, { FaceRow, FaceIndex } }, PreviewTarget);
		PreviewedCharacter = Character;
		PreviewedHelmet = SelectedIndex;
		PreviewedFace = FaceIndex;
	}
	PreviewActor->Capture();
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

		const auto CanSelectCurrent = [this, bHelmet]
		{
			return bHelmet ? CanSelectHelmet(SelectedIndex) : CanSelectFace(FaceIndex);
		};
		const auto MakeStepButton = [&](const TCHAR* Arrow, int32 Direction) -> TSharedRef<SWidget>
		{
			return SNew(SBox).WidthOverride(52.f)
			[
				SNew(SButton)
				.ButtonStyle(&AppearanceButtonStyle)
				.ButtonColorAndOpacity(Style->PanelRaised)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnClicked_Lambda([this, bHelmet, Direction, Count = Labels.Num()]
				{
					// 잠긴 항목도 볼 수 있게 넘기고, 적용은 ApplySelection에서 막습니다.
					int32& Index = bHelmet ? SelectedIndex : FaceIndex;
					Index = (Index + Direction + Count) % Count;
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(FText::FromString(Arrow)).Font(HeadingFont).ColorAndOpacity(Style->TextMain)
				]
			];
		};

		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[MakeStepButton(TEXT("<"), -1)]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(&AppearanceButtonStyle.Normal)
			.BorderBackgroundColor_Lambda([Style, CanSelectCurrent]() -> FSlateColor
			{
				return CanSelectCurrent() ? Style->Highlight : Style->DisabledFill;
			})
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Padding(FMargin(8.f, 10.f))
			[
				SNew(SBox).MinDesiredWidth(220.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(ChoiceFont)
						.Text_Lambda([this, bHelmet, Labels]
						{
							const int32 Index = bHelmet ? SelectedIndex : FaceIndex;
							return Labels.IsValidIndex(Index) ? FText::FromString(Labels[Index]) : FText::GetEmpty();
						})
						.ColorAndOpacity_Lambda([Style, CanSelectCurrent]() -> FSlateColor
						{
							return CanSelectCurrent() ? Style->Background : Style->DisabledText;
						})
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(DetailFont)
						.Text_Lambda([this, bHelmet, CanSelectCurrent, Count = Labels.Num()]
						{
							const int32 Index = bHelmet ? SelectedIndex : FaceIndex;
							if (CanSelectCurrent())
							{
								return FText::Format(NSLOCTEXT("DDHelmet", "ChoicePosition", "{0} / {1}"), Index + 1, Count);
							}
							return FText::Format(bHelmet
								? NSLOCTEXT("DDHelmet", "LockedWins", "{0} / {1}  ·  잠김: 누적 {2}승 필요")
								: NSLOCTEXT("DDHelmet", "LockedKills", "{0} / {1}  ·  잠김: 누적 {2}킬 필요"),
								Index + 1, Count, bHelmet
									? UDDUnlockSubsystem::GetRequiredHelmetWins(Index)
									: UDDUnlockSubsystem::GetRequiredFaceKills(Index));
						})
						.ColorAndOpacity_Lambda([Style, CanSelectCurrent]() -> FSlateColor
						{
							return CanSelectCurrent() ? Style->Background : Style->TextMain;
						})
					]
				]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()[MakeStepButton(TEXT(">"), 1)];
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
			.ButtonColorAndOpacity_Lambda([this, Style]() -> FSlateColor
			{
				return CanApplySelection() ? Style->Accent : FLinearColor::White;
			})
			.ContentPadding(FMargin(16.f, 8.f))
			.IsEnabled_Lambda([this] { return CanApplySelection(); })
			.OnClicked_Lambda([this] { ApplySelection(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(NSLOCTEXT("DDHelmet", "Apply", "적용"))
				.Font(ChoiceFont)
				.ColorAndOpacity_Lambda([this, Style]() -> FSlateColor
				{
					return CanApplySelection() ? Style->Background : Style->DisabledText;
				})
			]
		]
	];

	const FVector2D PreviewSize(280.f, 360.f);
	if (!PreviewTarget)
	{
		PreviewTarget = NewObject<UTextureRenderTarget2D>(this);
		PreviewTarget->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
		PreviewTarget->InitCustomFormat(PreviewSize.X * 2, PreviewSize.Y * 2, PF_FloatRGBA, true);
	}
	PreviewBrush.SetResourceObject(PreviewTarget);
	PreviewBrush.ImageSize = PreviewSize;

	const TSharedRef<SWidget> Content = SNew(SHorizontalBox)
	+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 4.f, 16.f, 0.f)
	[
		SNew(SBorder).Padding(4.f).BorderImage(&AppearanceButtonStyle.Normal).BorderBackgroundColor(Style->PanelRaised)
		[
			SNew(SCharacterPreviewImage).Brush(&PreviewBrush)
		]
	]
	+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Body];

	if (!bStandalonePreview) return Content;
	return SNew(SBox).Visibility(EVisibility::SelfHitTestInvisible).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(24)
	[
		SNew(SBorder).Padding(16).BorderImage(&AppearanceButtonStyle.Normal).BorderBackgroundColor(Style->Panel)
		[Content]
	];
}
