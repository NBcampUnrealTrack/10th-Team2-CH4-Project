#include "DDHelmetPreviewWidget.h"
#include "DontDropCharacter.h"
#include "DDAppearancePreviewActor.h"
#include "DDBodyPaint.h"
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
#include "Widgets/Input/SSlider.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FName HelmetRow(TEXT("Helmet"));
	const FName FaceRow(TEXT("Face"));
	const TCHAR* const FaceLabels[] = { TEXT("기본 표정"), TEXT("웃음"), TEXT("윙크"), TEXT("화남") };
	const TCHAR* const HelmetLabels[] = { TEXT("기본 투구"), TEXT("중절모"), TEXT("왕관") };

	const TPair<EDDArmorType, const TCHAR*> ArmorTypes[] =
	{
		{ EDDArmorType::Light, TEXT("경갑") }, { EDDArmorType::Medium, TEXT("중형") }, { EDDArmorType::Heavy, TEXT("중갑") }
	};

	// EDDBodyRegion 순서와 같아야 합니다.
	const TCHAR* const RegionLabels[] = { TEXT("머리"), TEXT("몸통"), TEXT("팔"), TEXT("다리") };
	static_assert(UE_ARRAY_COUNT(RegionLabels) == DDBodyRegionCount);

	// 첫 칸(알파 0)은 원래 몸 색입니다.
	const FColor BodyPalette[] =
	{
		FColor(0, 0, 0, 0), FColor(214, 48, 49), FColor(240, 120, 40), FColor(250, 200, 50), FColor(120, 190, 60), FColor(30, 140, 80), FColor(60, 190, 190),
		FColor(50, 120, 220), FColor(50, 60, 150), FColor(130, 80, 200), FColor(235, 110, 170), FColor(140, 90, 55), FColor(120, 125, 130), FColor(40, 42, 46)
	};
	constexpr int32 PaletteColumns = 7;

	// 구역 다음에 오는 도구 번호
	constexpr int32 BrushTool = DDBodyRegionCount;
	constexpr int32 EraserTool = DDBodyRegionCount + 1;
	constexpr int32 ToolCount = DDBodyRegionCount + 2;

	// 씬 캡처의 알파는 반대로 저장되므로(배경 = 1) 뒤집어서 그립니다.
	class SCharacterPreviewImage : public SLeafWidget
	{
	public:
		DECLARE_DELEGATE_OneParam(FOnPointer, FVector2D);
		SLATE_BEGIN_ARGS(SCharacterPreviewImage) {}
			SLATE_ARGUMENT(const FSlateBrush*, Brush)
			SLATE_ATTRIBUTE(float, BrushRadius)	// 가로 폭에 대한 비율. 0이면 칠하는 도구가 아닙니다.
			SLATE_EVENT(FOnPointer, OnPaintBegin)
			SLATE_EVENT(FOnPointer, OnPaintMove)
			SLATE_EVENT(FSimpleDelegate, OnPaintEnd)
			SLATE_EVENT(FOnPointer, OnRotate)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Brush = InArgs._Brush;
			BrushRadius = InArgs._BrushRadius;
			OnPaintBegin = InArgs._OnPaintBegin;
			OnPaintMove = InArgs._OnPaintMove;
			OnPaintEnd = InArgs._OnPaintEnd;
			OnRotate = InArgs._OnRotate;
		}

		// 포커스를 받지 않으면 누르는 순간 게임 화면이 포커스와 마우스를 가져가 드래그가 끊깁니다.
		virtual bool SupportsKeyboardFocus() const override { return true; }

		virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
		{
			const bool bLeft = Event.GetEffectingButton() == EKeys::LeftMouseButton;
			if (HasMouseCapture() || (!bLeft && Event.GetEffectingButton() != EKeys::RightMouseButton)) return FReply::Handled();
			bPainting = bLeft && BrushRadius.Get(0.f) > 0.f;
			DragButton = Event.GetEffectingButton();
			Cursor = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
			if (bPainting) OnPaintBegin.ExecuteIfBound(ToView(Geometry, Event));
			return FReply::Handled().CaptureMouse(AsShared());
		}
		virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override
		{
			const FVector2D Previous = Cursor;
			Cursor = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
			Invalidate(EInvalidateWidgetReason::Paint);
			if (!HasMouseCapture()) return FReply::Unhandled();
			if (bPainting) OnPaintMove.ExecuteIfBound(ToView(Geometry, Event));
			else OnRotate.ExecuteIfBound(Cursor - Previous);
			return FReply::Handled();
		}
		virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
		{
			if (!HasMouseCapture() || Event.GetEffectingButton() != DragButton) return FReply::Handled();
			FinishPainting();
			return FReply::Handled().ReleaseMouseCapture();
		}
		virtual void OnMouseCaptureLost(const FCaptureLostEvent& Event) override
		{
			FinishPainting();
			SLeafWidget::OnMouseCaptureLost(Event);
		}
		virtual FVector2D ComputeDesiredSize(float) const override { return Brush->GetImageSize(); }
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), Brush,
				ESlateDrawEffect::InvertAlpha, WidgetStyle.GetColorAndOpacityTint());

			const float Radius = BrushRadius.Get(0.f) * Geometry.GetLocalSize().X;
			if (Radius <= 0.f || !(IsHovered() || bPainting)) return LayerId;
			TArray<FVector2f> Circle;
			for (int32 Step = 0; Step <= 32; ++Step)
			{
				const float Angle = UE_TWO_PI * Step / 32.f;
				Circle.Add(FVector2f(Cursor) + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
			// 밝은 색과 어두운 색 위에서 모두 보이도록 두 겹으로 그립니다.
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Geometry.ToPaintGeometry(), Circle, ESlateDrawEffect::None, FLinearColor::Black, true, 3.f);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, Geometry.ToPaintGeometry(), Circle, ESlateDrawEffect::None, FLinearColor::White, true, 1.5f);
			return LayerId + 2;
		}

	private:
		static FVector2D ToView(const FGeometry& Geometry, const FPointerEvent& Event)
		{
			return FVector2D(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition())) / FVector2D(Geometry.GetLocalSize());
		}
		void FinishPainting()
		{
			if (bPainting) OnPaintEnd.ExecuteIfBound();
			bPainting = false;
		}

		TAttribute<float> BrushRadius;
		FOnPointer OnPaintBegin, OnPaintMove, OnRotate;
		FSimpleDelegate OnPaintEnd;
		FKey DragButton;
		FVector2D Cursor = FVector2D::ZeroVector;
		bool bPainting = false;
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

TConstArrayView<FDDArmorDesign> UDDHelmetPreviewWidget::GetArmorDesigns() const
{
	const auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
	return Character ? Character->GetArmorDesigns(ArmorType) : TConstArrayView<FDDArmorDesign>();
}

void UDDHelmetPreviewWidget::SelectArmor(int32 Index)
{
	if (!GetArmorDesigns().IsValidIndex(Index)) return;
	ArmorIndices.Add(ArmorType, Index);
	bShowArmor = true;
}

void UDDHelmetPreviewWidget::SelectArmorType(EDDArmorType Type)
{
	if (Type == EDDArmorType::Unarmored) return;
	ArmorType = Type;
	bShowArmor = true;
}

TSharedRef<SWidget> UDDHelmetPreviewWidget::MakeArmorTypeTabs(const FSlateFontInfo& DetailFont)
{
	const UDDUIStyle* Style = UDDUIStyle::Get();
	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (const auto& Entry : ArmorTypes)
	{
		const EDDArmorType Type = Entry.Key;
		Tabs->AddSlot().AutoWidth().Padding(4.f, 0.f, 0.f, 0.f)
		[
			SNew(SButton).ButtonStyle(&AppearanceButtonStyle).HAlign(HAlign_Center).ContentPadding(FMargin(14.f, 4.f))
			.ButtonColorAndOpacity_Lambda([this, Style, Type]() -> FSlateColor { return ArmorType == Type ? Style->Highlight : Style->PanelRaised; })
			.OnClicked_Lambda([this, Type] { SelectArmorType(Type); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Entry.Value)).Font(DetailFont)
				.ColorAndOpacity_Lambda([this, Style, Type]() -> FSlateColor { return ArmorType == Type ? Style->Background : Style->TextMain; })
			]
		];
	}
	return Tabs;
}

void UDDHelmetPreviewWidget::SelectBodyColor(EDDBodyRegion Region, FColor Color)
{
	const int32 Index = static_cast<int32>(Region);
	if (!BodyColors.IsValidIndex(Index)) return;
	BodyColors[Index] = Color;
	bShowArmor = false;	// 방어구에 가려진 색도 바로 보이게 합니다.
}

bool UDDHelmetPreviewWidget::IsPaintToolSelected() const
{
	return SelectedTool >= BrushTool;
}

void UDDHelmetPreviewWidget::SelectPaintTool(bool bErase, FColor Color, float Radius)
{
	SelectedTool = bErase ? EraserTool : BrushTool;
	if (!bErase) BrushColor = Color;
	BrushRadius = FMath::Clamp(Radius, UDDBodyPaintCanvas::MinRadius, UDDBodyPaintCanvas::MaxRadius);
	bShowArmor = false;
}

void UDDHelmetPreviewWidget::PaintLine(FVector2D From, FVector2D To)
{
	if (!IsPaintToolSelected()) return;
	PaintInputs.Add({ EPaintInput::Begin, From });
	PaintInputs.Add({ EPaintInput::Move, To });
	PaintInputs.Add({ EPaintInput::End, To });
}

void UDDHelmetPreviewWidget::UndoPaint()
{
	if (PaintCanvas) PaintCanvas->Undo();
}

void UDDHelmetPreviewWidget::ClearPaint()
{
	if (PaintCanvas) PaintCanvas->Clear();
}

void UDDHelmetPreviewWidget::RotatePreview(float Degrees)
{
	if (IsValid(PreviewActor)) PreviewActor->Rotate(Degrees);
}

float UDDHelmetPreviewWidget::GetBrushRadiusInView() const
{
	return IsPaintToolSelected() && IsValid(PreviewActor) ? BrushRadius / (PreviewActor->GetViewHalfWidth() * 2.f) : 0.f;
}

void UDDHelmetPreviewWidget::ProcessPaintInputs()
{
	if (PaintInputs.IsEmpty() || !PaintCanvas || !IsValid(PreviewActor)) return;
	const TArray<FPaintInput> Inputs = MoveTemp(PaintInputs);
	PaintInputs.Reset();

	TArray<FLinearColor> Pixels;
	FIntPoint Size;
	const bool bHasPositions = PreviewActor->ReadBodyPositions(PaintCanvas->GetPickMaterial(), Pixels, Size);
	const auto PaintAt = [&](const FVector2D& Position)
	{
		const FIntPoint Pixel(FMath::FloorToInt32(Position.X * Size.X), FMath::FloorToInt32(Position.Y * Size.Y));
		const bool bInside = bHasPositions && Pixel.X >= 0 && Pixel.Y >= 0 && Pixel.X < Size.X && Pixel.Y < Size.Y;
		if (bInside && Pixels[Pixel.Y * Size.X + Pixel.X].A < 0.5f)
		{
			PaintCanvas->AddPoint(PaintCanvas->DecodePosition(Pixels[Pixel.Y * Size.X + Pixel.X]));
		}
		else
		{
			PaintCanvas->BreakStroke();
		}
	};

	for (const FPaintInput& Input : Inputs)
	{
		switch (Input.Type)
		{
		case EPaintInput::Begin:
			PaintCanvas->BeginStroke(BrushColor, BrushRadius, SelectedTool == EraserTool);
			PaintAt(Input.Position);
			break;
		case EPaintInput::Move:
		{
			// 빠르게 움직여도 끊기지 않게 지나온 길을 따라 촘촘히 찍습니다.
			const FVector2D Delta = Input.Position - LastPaintPosition;
			const int32 Steps = FMath::Clamp(FMath::CeilToInt32((Delta * FVector2D(Size)).Size() / 2.0), 1, 512);
			for (int32 Step = 1; Step <= Steps; ++Step) PaintAt(LastPaintPosition + Delta * Step / Steps);
			break;
		}
		case EPaintInput::End:
			PaintCanvas->EndStroke();
			break;
		}
		LastPaintPosition = Input.Position;
	}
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
	ArmorType = EDDArmorType::Medium;
	ArmorIndices.Reset();
	for (const auto& Entry : ArmorTypes) ArmorIndices.Add(Entry.Key, 0);
	bShowArmor = true;
	BodyColors.Init(FColor(0, 0, 0, 0), DDBodyRegionCount);
	PaintInputs.Reset();
	if (!PaintCanvas) PaintCanvas = NewObject<UDDBodyPaintCanvas>(this);
	PreviewedCharacter.Reset();	// 방어구가 바뀌었을 수 있으니 열 때마다 새로 만듭니다.
	if (const auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn()))
	{
		if (Character->GetBodyColors().Num() == DDBodyRegionCount) BodyColors = Character->GetBodyColors();
		PaintCanvas->SetStrokes(Character->GetBodyPaint());
		if (Character->GetWornArmorType() != EDDArmorType::Unarmored) ArmorType = Character->GetWornArmorType();
		for (const auto& Choice : Character->GetAppearanceSelections())
		{
			if (Choice.RowName == FaceRow && Character->CanSelectFace(Choice.PartIndex)) FaceIndex = Choice.PartIndex;
			for (const auto& Entry : ArmorTypes)
			{
				if (Choice.RowName == ADontDropCharacter::GetArmorDesignRowName(Entry.Key) && Character->FindArmorDesign(Entry.Key, Choice.PartIndex))
					ArmorIndices.Add(Entry.Key, Choice.PartIndex);
			}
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
	const int32 ArmorIndex = ArmorIndices.FindRef(ArmorType);
	if (PreviewedCharacter.Get() != Character || PreviewedHelmet != SelectedIndex || PreviewedFace != FaceIndex
		|| PreviewedArmorDesign != ArmorIndex || PreviewedArmorType != ArmorType || bPreviewedArmor != bShowArmor)
	{
		PreviewActor->Build(*Character, { { HelmetRow, SelectedIndex }, { FaceRow, FaceIndex }, { ADontDropCharacter::GetArmorDesignRowName(ArmorType), ArmorIndex } },
			ArmorType, bShowArmor, PreviewTarget);
		PreviewedCharacter = Character;
		PreviewedHelmet = SelectedIndex;
		PreviewedFace = FaceIndex;
		PreviewedArmorDesign = ArmorIndex;
		PreviewedArmorType = ArmorType;
		bPreviewedArmor = bShowArmor;
	}
	ProcessPaintInputs();
	PreviewActor->SetBodyColors(BodyColors, PaintCanvas ? PaintCanvas->GetTexture() : nullptr);
	PreviewActor->Capture();
}

void UDDHelmetPreviewWidget::ApplySelection()
{
	auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
	if (!Character || !Character->CanSelectHelmet(SelectedIndex) || !Character->CanSelectFace(FaceIndex)) return;
	auto Choices = Character->GetAppearanceSelections();
	const auto SetChoice = [&Choices](FName RowName, int32 PartIndex)
	{
		auto* Choice = Choices.FindByPredicate([RowName](const auto& Entry){ return Entry.RowName == RowName; });
		if (!Choice) Choice = &Choices.AddDefaulted_GetRef();
		Choice->RowName = RowName;
		Choice->PartIndex = PartIndex;
	};
	SetChoice(HelmetRow, SelectedIndex);
	SetChoice(FaceRow, FaceIndex);
	for (const auto& Entry : ArmorIndices)
	{
		if (Character->FindArmorDesign(Entry.Key, Entry.Value)) SetChoice(ADontDropCharacter::GetArmorDesignRowName(Entry.Key), Entry.Value);
	}
	Character->ApplyAppearanceSelections(Choices);
	Character->ApplyBodyColors(BodyColors);
	if (PaintCanvas) Character->ApplyBodyPaint(PaintCanvas->GetStrokes());
	GoBack();
}

void UDDHelmetPreviewWidget::GoBack()
{
	if (!OnBackRequested.ExecuteIfBound()) RemoveFromParent();
}

TSharedRef<SWidget> UDDHelmetPreviewWidget::MakeBodyColorSection(const FSlateFontInfo& HeadingFont, const FSlateFontInfo& DetailFont)
{
	const UDDUIStyle* Style = UDDUIStyle::Get();

	const TSharedRef<SHorizontalBox> Regions = SNew(SHorizontalBox);
	for (int32 Region = 0; Region < ToolCount; ++Region)
	{
		const FText Label = Region == BrushTool ? NSLOCTEXT("DDHelmet", "BrushTool", "브러시")
			: Region == EraserTool ? NSLOCTEXT("DDHelmet", "EraserTool", "지우개") : FText::FromString(RegionLabels[Region]);
		Regions->AddSlot().FillWidth(1.f).Padding(Region == BrushTool ? 14.f : Region > 0 ? 4.f : 0.f, 0.f, 0.f, 0.f)
		[
			SNew(SButton).ButtonStyle(&AppearanceButtonStyle).HAlign(HAlign_Center).ContentPadding(FMargin(4.f, 6.f))
			.ButtonColorAndOpacity_Lambda([this, Style, Region]() -> FSlateColor
			{
				return SelectedTool == Region ? Style->Highlight : Style->PanelRaised;
			})
			.OnClicked_Lambda([this, Region]
			{
				SelectedTool = Region;
				if (IsPaintToolSelected()) bShowArmor = false;
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(Label).Font(DetailFont)
				.ColorAndOpacity_Lambda([this, Style, Region]() -> FSlateColor
				{
					return SelectedTool == Region ? Style->Background : Style->TextMain;
				})
			]
		];
	}

	const TSharedRef<SUniformGridPanel> Palette = SNew(SUniformGridPanel).SlotPadding(FMargin(2.f));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(BodyPalette); ++Index)
	{
		const FColor Color = BodyPalette[Index];
		const bool bDefault = Color.A == 0;
		Palette->AddSlot(Index % PaletteColumns, Index / PaletteColumns)
		[
			SNew(SBorder).Padding(3.f).BorderImage(&AppearanceButtonStyle.Normal)
			.BorderBackgroundColor_Lambda([this, Style, Color]() -> FSlateColor
			{
				const bool bSelected = SelectedTool == BrushTool ? BrushColor == Color
					: BodyColors.IsValidIndex(SelectedTool) && BodyColors[SelectedTool] == Color;
				return bSelected ? Style->Highlight : FLinearColor::Transparent;
			})
			[
				SNew(SBox).HeightOverride(30.f)
				[
					SNew(SButton).ButtonStyle(&AppearanceButtonStyle).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.ContentPadding(0.f)
					.ButtonColorAndOpacity(bDefault ? FLinearColor(0.93f, 0.95f, 0.94f) : FLinearColor(Color))
					.OnClicked_Lambda([this, Color]
					{
						if (!IsPaintToolSelected()) SelectBodyColor(static_cast<EDDBodyRegion>(SelectedTool), Color);
						else SelectPaintTool(Color.A == 0, Color, BrushRadius);	// "기본"은 원래 색으로 되돌리는 지우개입니다.
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(DetailFont).ColorAndOpacity(FLinearColor::Black)
						.Text(bDefault ? NSLOCTEXT("DDHelmet", "DefaultBodyColor", "기본") : FText::GetEmpty())
					]
				]
			]
		];
	}

	return SNew(SVerticalBox)
	+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)
	[
		SNew(STextBlock).Text(NSLOCTEXT("DDHelmet", "BodyColorHeading", "몸 색")).Font(HeadingFont).ColorAndOpacity(Style->TextMain)
	]
	+ SVerticalBox::Slot().AutoHeight()[Regions]
	+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[Palette]
	+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[MakePaintToolRow(DetailFont)];
}

TSharedRef<SWidget> UDDHelmetPreviewWidget::MakePaintToolRow(const FSlateFontInfo& DetailFont)
{
	const UDDUIStyle* Style = UDDUIStyle::Get();
	const auto MakeActionButton = [&](const FText& Label, void (UDDHelmetPreviewWidget::*Action)()) -> TSharedRef<SWidget>
	{
		return SNew(SButton).ButtonStyle(&AppearanceButtonStyle).ButtonColorAndOpacity(Style->PanelRaised).ContentPadding(FMargin(10.f, 6.f))
			.IsEnabled_Lambda([this] { return PaintCanvas && PaintCanvas->GetPointCount() > 0; })
			.OnClicked_Lambda([this, Action] { (this->*Action)(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Label).Font(DetailFont).ColorAndOpacity(Style->TextMain)
			];
	};

	// 숨겨도 자리는 남겨서 도구를 바꿀 때 창 크기가 흔들리지 않게 합니다.
	return SNew(SHorizontalBox)
	.Visibility_Lambda([this] { return IsPaintToolSelected() ? EVisibility::SelfHitTestInvisible : EVisibility::Hidden; })
	+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
	[
		SNew(STextBlock).Text(NSLOCTEXT("DDHelmet", "BrushSize", "크기")).Font(DetailFont).ColorAndOpacity(Style->TextMain)
	]
	+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
	[
		SNew(SSlider).MinValue(UDDBodyPaintCanvas::MinRadius).MaxValue(UDDBodyPaintCanvas::MaxRadius)
		.Value_Lambda([this] { return BrushRadius; })
		.OnValueChanged_Lambda([this](float Value) { BrushRadius = Value; })
	]
	+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
	[
		SNew(STextBlock).Font(DetailFont).ColorAndOpacity(Style->TextSub)
		.Text_Lambda([this]
		{
			const int32 Used = PaintCanvas ? PaintCanvas->GetPointCount() : 0;
			return FText::Format(NSLOCTEXT("DDHelmet", "PaintLeft", "남은 양 {0}%"),
				FMath::FloorToInt32(100.f * (UDDBodyPaintCanvas::MaxPoints - Used) / UDDBodyPaintCanvas::MaxPoints));
		})
	]
	+ SHorizontalBox::Slot().AutoWidth()[MakeActionButton(NSLOCTEXT("DDHelmet", "UndoPaint", "되돌리기"), &UDDHelmetPreviewWidget::UndoPaint)]
	+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f, 0.f, 0.f)[MakeActionButton(NSLOCTEXT("DDHelmet", "ClearPaint", "모두 지우기"), &UDDHelmetPreviewWidget::ClearPaint)];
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
	// < > 로 넘겨 고르는 한 줄. 잠긴 항목도 볼 수 있게 넘기고, 적용은 ApplySelection에서 막습니다.
	struct FChoiceRow
	{
		FText Heading;
		TFunction<int32*()> Index;
		TFunction<int32()> Count;
		TFunction<FText(int32)> Label;
		TFunction<bool(int32)> CanSelect;
		TFunction<FText(int32)> LockReason;
		bool bShowArmor;	// 모자는 방어구와 함께 숨겨지므로 고르면 다시 보여줍니다.
		TSharedRef<SWidget> HeadingExtra = SNullWidget::NullWidget;
		TFunction<FText()> Note = [] { return FText::GetEmpty(); };
	};
	const auto AddChoiceRow = [&](const FChoiceRow& Choice)
	{
		Body->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(Choice.Heading).Font(HeadingFont).ColorAndOpacity(Style->TextMain)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Choice.HeadingExtra]
		];

		const auto CanSelectCurrent = [Choice] { return Choice.CanSelect(*Choice.Index()); };
		const auto MakeStepButton = [&](const TCHAR* Arrow, int32 Direction) -> TSharedRef<SWidget>
		{
			return SNew(SBox).WidthOverride(52.f)
			[
				SNew(SButton)
				.ButtonStyle(&AppearanceButtonStyle)
				.ButtonColorAndOpacity(Style->PanelRaised)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnClicked_Lambda([this, Choice, Direction]
				{
					const int32 Count = Choice.Count();
					int32& Index = *Choice.Index();
					if (Count > 0) Index = (Index + Direction + Count) % Count;
					if (Choice.bShowArmor) bShowArmor = true;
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
						.Text_Lambda([Choice] { return Choice.Label(*Choice.Index()); })
						.ColorAndOpacity_Lambda([Style, CanSelectCurrent]() -> FSlateColor
						{
							return CanSelectCurrent() ? Style->Background : Style->DisabledText;
						})
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(DetailFont)
						.Text_Lambda([Choice, CanSelectCurrent]
						{
							const FText Position = FText::Format(NSLOCTEXT("DDHelmet", "ChoicePosition", "{0} / {1}{2}"),
								*Choice.Index() + 1, Choice.Count(), Choice.Note());
							return CanSelectCurrent() ? Position : FText::Format(
								NSLOCTEXT("DDHelmet", "LockedChoice", "{0}  ·  {1}"), Position, Choice.LockReason(*Choice.Index()));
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
	const auto LabelOf = [](TArrayView<const TCHAR* const> Labels)
	{
		return [Labels](int32 Index) { return Labels.IsValidIndex(Index) ? FText::FromString(Labels[Index]) : FText::GetEmpty(); };
	};

	AddChoiceRow({ NSLOCTEXT("DDHelmet", "ArmorHeading", "방어구"), [this] { return &ArmorIndices.FindOrAdd(ArmorType); },
		[this] { return GetArmorDesigns().Num(); },
		[this](int32 Index) { return GetArmorDesigns().IsValidIndex(Index) ? GetArmorDesigns()[Index].DisplayName : FText::GetEmpty(); },
		[this](int32 Index) { return GetArmorDesigns().IsValidIndex(Index); },
		[](int32) { return NSLOCTEXT("DDHelmet", "NoArmorDesign", "고를 수 없음"); }, true, MakeArmorTypeTabs(DetailFont),
		[this]
		{
			const auto* Character = Cast<ADontDropCharacter>(GetOwningPlayerPawn());
			return Character && Character->GetWornArmorType() == ArmorType
				? NSLOCTEXT("DDHelmet", "WornArmorType", "  ·  착용 중인 종류") : FText::GetEmpty();
		} });
	AddChoiceRow({ NSLOCTEXT("DDHelmet", "HeadwearHeading", "모자"), [this] { return &SelectedIndex; },
		[] { return UE_ARRAY_COUNT(HelmetLabels); }, LabelOf(MakeArrayView(HelmetLabels)),
		[this](int32 Index) { return CanSelectHelmet(Index); },
		[](int32 Index) { return FText::Format(NSLOCTEXT("DDHelmet", "LockedByWins", "잠김: 누적 {0}승 필요"), UDDUnlockSubsystem::GetRequiredHelmetWins(Index)); }, true });
	AddChoiceRow({ NSLOCTEXT("DDHelmet", "FaceHeading", "표정"), [this] { return &FaceIndex; },
		[] { return UE_ARRAY_COUNT(FaceLabels); }, LabelOf(MakeArrayView(FaceLabels)),
		[this](int32 Index) { return CanSelectFace(Index); },
		[](int32 Index) { return FText::Format(NSLOCTEXT("DDHelmet", "LockedByKills", "잠김: 누적 {0}킬 필요"), UDDUnlockSubsystem::GetRequiredFaceKills(Index)); }, false });
	Body->AddSlot().AutoHeight()[MakeBodyColorSection(HeadingFont, DetailFont)];

	Body->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 8.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 10.f, 0.f)
		[
			SNew(SButton).ButtonStyle(&AppearanceButtonStyle)
			.ButtonColorAndOpacity(Style->PanelRaised).ContentPadding(FMargin(16.f, 8.f))
			.OnClicked_Lambda([this] { GoBack(); return FReply::Handled(); })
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
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBorder).Padding(4.f).BorderImage(&AppearanceButtonStyle.Normal).BorderBackgroundColor(Style->PanelRaised)
			[
				SNew(SCharacterPreviewImage).Brush(&PreviewBrush)
				.Cursor_Lambda([this]() -> TOptional<EMouseCursor::Type> { return IsPaintToolSelected() ? EMouseCursor::Crosshairs : EMouseCursor::GrabHand; })
				.BrushRadius_UObject(this, &UDDHelmetPreviewWidget::GetBrushRadiusInView)
				.OnPaintBegin_Lambda([this](FVector2D Position) { bShowArmor = false; PaintInputs.Add({ EPaintInput::Begin, Position }); })
				.OnPaintMove_Lambda([this](FVector2D Position) { PaintInputs.Add({ EPaintInput::Move, Position }); })
				.OnPaintEnd_Lambda([this] { PaintInputs.Add({ EPaintInput::End, LastPaintPosition }); })
				.OnRotate_Lambda([this](FVector2D Delta) { RotatePreview(-Delta.X * 0.6f); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(STextBlock).Font(DetailFont).ColorAndOpacity(Style->TextSub)
			.Text_Lambda([this]
			{
				return IsPaintToolSelected() ? NSLOCTEXT("DDHelmet", "PaintHint", "왼쪽 드래그: 칠하기 / 오른쪽 드래그: 돌리기")
					: NSLOCTEXT("DDHelmet", "RotateHint", "드래그: 돌리기");
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
		[
			SNew(SButton).ButtonStyle(&AppearanceButtonStyle).HAlign(HAlign_Center).ContentPadding(FMargin(8.f, 6.f))
			.ButtonColorAndOpacity(Style->PanelRaised)
			.OnClicked_Lambda([this] { bShowArmor = !bShowArmor; return FReply::Handled(); })
			[
				SNew(STextBlock).Font(DetailFont).ColorAndOpacity(Style->TextMain)
				.Text_Lambda([this]
				{
					return bShowArmor ? NSLOCTEXT("DDHelmet", "HideArmor", "방어구 벗고 보기") : NSLOCTEXT("DDHelmet", "ShowArmor", "방어구 입고 보기");
				})
			]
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
