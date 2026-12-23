#include "DDBodyPaint.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 SegmentsPerDraw = 16;	// 브러시 머티리얼이 한 번에 그리는 선분 수. 머티리얼의 파라미터 수와 같아야 합니다.
	constexpr int32 DrawsPerFrame = 4;

	struct FSegmentParameterNames
	{
		FName Start[SegmentsPerDraw], End[SegmentsPerDraw], Color[SegmentsPerDraw];
		FSegmentParameterNames()
		{
			for (int32 Index = 0; Index < SegmentsPerDraw; ++Index)
			{
				Start[Index] = *FString::Printf(TEXT("Start%d"), Index);
				End[Index] = *FString::Printf(TEXT("End%d"), Index);
				Color[Index] = *FString::Printf(TEXT("Color%d"), Index);
			}
		}
	};

	constexpr int32 PaintTextureSize = 1024;	// T_DD_BodyPositionMap과 같은 크기여야 경계가 어긋나지 않습니다.

	// 전송할 때 위치를 축마다 12비트(약 0.05cm)로 줄입니다. 몸 메시 전체가 들어가는 범위입니다.
	const FVector NetPositionMin(-100., -100., -5.);
	constexpr double NetPositionSize = 200.;
	constexpr uint32 NetPositionMax = 4095;
}

bool FDDBodyPaintData::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	bOutSuccess = true;
	uint32 StrokeCount = Strokes.Num();
	Ar.SerializeIntPacked(StrokeCount);
	// 획마다 점이 하나 이상 있으므로 획 수도 점 한도를 넘을 수 없습니다.
	if (Ar.IsLoading())
	{
		if (Ar.IsError() || StrokeCount > UDDBodyPaintCanvas::MaxPoints)
		{
			Ar.SetError();
			bOutSuccess = false;
			return true;
		}
		Strokes.Reset();
		Strokes.SetNum(StrokeCount);
	}

	uint32 TotalPoints = 0;
	for (FDDPaintStroke& Stroke : Strokes)
	{
		Ar << Stroke.Color.R << Stroke.Color.G << Stroke.Color.B;
		constexpr float RadiusRange = UDDBodyPaintCanvas::MaxRadius - UDDBodyPaintCanvas::MinRadius;
		uint8 Radius = static_cast<uint8>(FMath::RoundToInt32(FMath::Clamp((Stroke.Radius - UDDBodyPaintCanvas::MinRadius) / RadiusRange, 0.f, 1.f) * 255.f));
		Ar << Radius;
		uint8 Flags = (Stroke.bErase ? 1 : 0) | (Stroke.bContinuesPrevious ? 2 : 0);
		Ar.SerializeBits(&Flags, 2);
		uint32 PointCount = Stroke.Points.Num();
		Ar.SerializeIntPacked(PointCount);

		if (Ar.IsLoading())
		{
			TotalPoints += PointCount;
			if (Ar.IsError() || PointCount == 0 || PointCount > UDDBodyPaintCanvas::MaxPoints || TotalPoints > UDDBodyPaintCanvas::MaxPoints)
			{
				Strokes.Reset();
				Ar.SetError();
				bOutSuccess = false;
				return true;
			}
			Stroke.Color.A = 255;
			Stroke.Radius = UDDBodyPaintCanvas::MinRadius + Radius / 255.f * RadiusRange;
			Stroke.bErase = (Flags & 1) != 0;
			Stroke.bContinuesPrevious = (Flags & 2) != 0;
			Stroke.Points.SetNumUninitialized(PointCount);
		}
		for (FVector& Point : Stroke.Points)
		{
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				uint32 Value = Ar.IsLoading() ? 0 : static_cast<uint32>(FMath::RoundToInt32(
					FMath::Clamp((Point[Axis] - NetPositionMin[Axis]) / NetPositionSize, 0., 1.) * NetPositionMax));
				Ar.SerializeInt(Value, NetPositionMax + 1);
				if (Ar.IsLoading()) Point[Axis] = NetPositionMin[Axis] + Value * NetPositionSize / NetPositionMax;
			}
		}
	}
	return true;
}

UDDBodyPaintCanvas::UDDBodyPaintCanvas()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BrushAsset(TEXT("/Game/Characters/Materials/Body/M_DD_BodyBrush.M_DD_BodyBrush"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> EraserAsset(TEXT("/Game/Characters/Materials/Body/M_DD_BodyEraser.M_DD_BodyEraser"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PickAsset(TEXT("/Game/Characters/Materials/Body/M_DD_BodyPick.M_DD_BodyPick"));
	BrushMaterial = BrushAsset.Object;
	EraserMaterial = EraserAsset.Object;
	PickMaterial = PickAsset.Object;
}

void UDDBodyPaintCanvas::BeginDestroy()
{
	FTSTicker::RemoveTicker(DrawTicker);
	Super::BeginDestroy();
}

void UDDBodyPaintCanvas::BeginStroke(const FColor& Color, float Radius, bool bErase)
{
	Pending = FDDPaintStroke();
	Pending.Color = FColor(Color.R, Color.G, Color.B, 255);
	Pending.Radius = FMath::Clamp(Radius, MinRadius, MaxRadius);
	Pending.bErase = bErase;
	bDrawing = true;
	bStartNewStroke = true;
}

void UDDBodyPaintCanvas::AddPoint(const FVector& Point)
{
	if (!bDrawing || PointCount >= MaxPoints) return;

	if (!bStartNewStroke)
	{
		FDDPaintStroke& Stroke = Strokes.Last();
		const FVector Previous = Stroke.Points.Last();
		const float Distance = FVector::Dist(Previous, Point);
		if (Distance < FMath::Max(Stroke.Radius * 0.5f, 1.f)) return;
		// 팔에서 몸통처럼 떨어진 곳으로 건너뛰면 사이를 잇지 않습니다.
		if (Distance <= Stroke.Radius * 2.f + 4.f)
		{
			Stroke.Points.Add(Point);
			++PointCount;
			QueueSegment(Stroke, Previous, Point);
			return;
		}
	}

	FDDPaintStroke& Stroke = Strokes.Add_GetRef(Pending);
	Stroke.Points.Add(Point);
	++PointCount;
	bStartNewStroke = false;
	Pending.bContinuesPrevious = true;
	QueueSegment(Stroke, Point, Point);
}

void UDDBodyPaintCanvas::BreakStroke()
{
	bStartNewStroke = true;
}

void UDDBodyPaintCanvas::EndStroke()
{
	bDrawing = false;
}

void UDDBodyPaintCanvas::Undo()
{
	EndStroke();
	if (Strokes.IsEmpty()) return;
	bool bContinue = true;
	while (bContinue && !Strokes.IsEmpty())
	{
		bContinue = Strokes.Last().bContinuesPrevious;
		PointCount -= Strokes.Last().Points.Num();
		Strokes.Pop();
	}
	Redraw();
}

void UDDBodyPaintCanvas::Clear()
{
	SetStrokes({});
}

void UDDBodyPaintCanvas::SetStrokes(const TArray<FDDPaintStroke>& NewStrokes, bool bSpreadOverFrames)
{
	EndStroke();
	Strokes = LimitStrokes(NewStrokes);
	PointCount = 0;
	for (const FDDPaintStroke& Stroke : Strokes) PointCount += Stroke.Points.Num();
	Redraw(bSpreadOverFrames);
}

TArray<FDDPaintStroke> UDDBodyPaintCanvas::LimitStrokes(const TArray<FDDPaintStroke>& Source)
{
	TArray<FDDPaintStroke> Result;
	int32 Total = 0;
	for (const FDDPaintStroke& Stroke : Source)
	{
		if (Stroke.Points.IsEmpty()) continue;
		Total += Stroke.Points.Num();
		if (Total > MaxPoints) break;
		FDDPaintStroke& Added = Result.Add_GetRef(Stroke);
		Added.Radius = FMath::Clamp(Added.Radius, MinRadius, MaxRadius);
	}
	return Result;
}

FVector UDDBodyPaintCanvas::DecodePosition(const FLinearColor& Encoded) const
{
	FLinearColor Min(ForceInit), Size(ForceInit);
	if (PickMaterial)
	{
		PickMaterial->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("PositionMin")), Min);
		PickMaterial->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("PositionSize")), Size);
	}
	return FVector(Min.R + Encoded.R * Size.R, Min.G + Encoded.G * Size.G, Min.B + Encoded.B * Size.B);
}

bool UDDBodyPaintCanvas::PrepareTarget()
{
	if (!FApp::CanEverRender() || !GetWorld() || !BrushMaterial || !EraserMaterial) return false;
	if (!Target)
	{
		Target = NewObject<UTextureRenderTarget2D>(this);
		Target->RenderTargetFormat = RTF_RGBA8_SRGB;
		// 알파는 원래 색이 남은 정도입니다. 1이면 칠하지 않은 상태입니다.
		Target->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
		Target->bAutoGenerateMips = false;
		Target->AddressX = TA_Clamp;
		Target->AddressY = TA_Clamp;
		Target->InitAutoFormat(PaintTextureSize, PaintTextureSize);
		Target->UpdateResourceImmediate(true);
	}
	if (!Brush) Brush = UMaterialInstanceDynamic::Create(BrushMaterial, this);
	if (!Eraser) Eraser = UMaterialInstanceDynamic::Create(EraserMaterial, this);
	return true;
}

void UDDBodyPaintCanvas::Redraw(bool bSpreadOverFrames)
{
	Queue.Reset();
	QueueHead = 0;
	if (!Target && Strokes.IsEmpty()) return;
	if (!PrepareTarget()) return;
	UKismetRenderingLibrary::ClearRenderTarget2D(this, Target, Target->ClearColor);
	for (const FDDPaintStroke& Stroke : Strokes)
	{
		QueueSegment(Stroke, Stroke.Points[0], Stroke.Points[0]);
		for (int32 Index = 1; Index < Stroke.Points.Num(); ++Index)
		{
			QueueSegment(Stroke, Stroke.Points[Index - 1], Stroke.Points[Index]);
		}
	}
	if (!bSpreadOverFrames) DrawQueued(MAX_int32);
}

void UDDBodyPaintCanvas::QueueSegment(const FDDPaintStroke& Stroke, const FVector& Start, const FVector& End)
{
	if (!PrepareTarget()) return;
	Queue.Add({ Start, End, Stroke.Color, Stroke.Radius, Stroke.bErase });
	if (!DrawTicker.IsValid())
	{
		DrawTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDDBodyPaintCanvas::TickDraw));
	}
}

bool UDDBodyPaintCanvas::TickDraw(float DeltaTime)
{
	if (!DrawQueued(DrawsPerFrame)) return true;
	DrawTicker.Reset();
	return false;
}

bool UDDBodyPaintCanvas::DrawQueued(int32 MaxDraws)
{
	static const FSegmentParameterNames Names;
	if (!PrepareTarget())
	{
		Queue.Reset();
		QueueHead = 0;
		return true;
	}
	for (int32 Draw = 0; Draw < MaxDraws && QueueHead < Queue.Num(); ++Draw)
	{
		// 칠과 지우개는 섞는 방식이 달라 종류가 바뀌는 곳에서 끊어 그립니다.
		const bool bErase = Queue[QueueHead].bErase;
		UMaterialInstanceDynamic* Material = bErase ? Eraser : Brush;
		for (int32 Slot = 0; Slot < SegmentsPerDraw; ++Slot)
		{
			if (QueueHead < Queue.Num() && Queue[QueueHead].bErase == bErase)
			{
				const FSegment& Segment = Queue[QueueHead++];
				Material->SetVectorParameterValue(Names.Start[Slot], FLinearColor(Segment.Start.X, Segment.Start.Y, Segment.Start.Z, Segment.Radius));
				Material->SetVectorParameterValue(Names.End[Slot], FLinearColor(Segment.End));
				if (!bErase) Material->SetVectorParameterValue(Names.Color[Slot], FLinearColor(Segment.Color));
			}
			else
			{
				Material->SetVectorParameterValue(Names.Start[Slot], FLinearColor(0.f, 0.f, 0.f, -1.f));	// 반지름이 음수면 그리지 않습니다.
			}
		}
		UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, Target, Material);
	}
	if (QueueHead < Queue.Num()) return false;
	Queue.Reset();
	QueueHead = 0;
	return true;
}
