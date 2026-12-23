#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Character/DDBodyPaint.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDBodyPaintTest, "DontDrop.Character.BodyPaint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDBodyPaintTest::RunTest(const FString& Parameters)
{
	UDDBodyPaintCanvas* Canvas = NewObject<UDDBodyPaintCanvas>();
	TestNotNull(TEXT("Pick material is loaded"), Canvas->GetPickMaterial());
	TestTrue(TEXT("Position range is read from the material"), Canvas->DecodePosition(FLinearColor(1.f, 1.f, 1.f)).Equals(FVector(95., 30., 187.), 0.01));

	Canvas->AddPoint(FVector::ZeroVector);
	TestEqual(TEXT("Points outside a stroke are ignored"), Canvas->GetPointCount(), 0);

	Canvas->BeginStroke(FColor::Red, 4.f, false);
	Canvas->AddPoint(FVector(0., 0., 0.));
	Canvas->AddPoint(FVector(0.2, 0., 0.));
	Canvas->AddPoint(FVector(3., 0., 0.));
	Canvas->EndStroke();
	TestEqual(TEXT("Points that are too close are merged"), Canvas->GetPointCount(), 2);

	Canvas->BeginStroke(FColor::Blue, 100.f, true);
	Canvas->AddPoint(FVector(0., 0., 0.));
	Canvas->AddPoint(FVector(60., 0., 0.));
	Canvas->BreakStroke();
	Canvas->AddPoint(FVector(63., 0., 0.));
	Canvas->EndStroke();
	TestEqual(TEXT("Jumps and gaps split the line"), Canvas->GetStrokes().Num(), 4);
	TestEqual(TEXT("Radius is limited"), Canvas->GetStrokes().Last().Radius, UDDBodyPaintCanvas::MaxRadius);

	const TArray<FDDPaintStroke> Saved = Canvas->GetStrokes();
	Canvas->Undo();
	TestEqual(TEXT("Undo removes the whole line"), Canvas->GetStrokes().Num(), 1);
	TestEqual(TEXT("Undo returns the used amount"), Canvas->GetPointCount(), 2);
	Canvas->Undo();
	Canvas->Undo();
	TestEqual(TEXT("Undo past the start is safe"), Canvas->GetPointCount(), 0);

	Canvas->SetStrokes(Saved);
	TestEqual(TEXT("Strokes can be restored"), Canvas->GetPointCount(), 5);

	Canvas->Clear();
	Canvas->BeginStroke(FColor::Red, 1.f, false);
	for (int32 Index = 0; Index < UDDBodyPaintCanvas::MaxPoints + 10; ++Index) Canvas->AddPoint(FVector(Index, 0., 0.));
	TestEqual(TEXT("Total points are limited"), Canvas->GetPointCount(), UDDBodyPaintCanvas::MaxPoints);

	// 전송 압축
	FDDBodyPaintData Sent, Received;
	Sent.Strokes = Saved;
	bool bSuccess = false;
	FBitWriter Writer(0, true);
	Sent.NetSerialize(Writer, nullptr, bSuccess);
	FBitReader Reader(Writer.GetData(), Writer.GetNumBits());
	Received.NetSerialize(Reader, nullptr, bSuccess);
	TestTrue(TEXT("Paint survives the network"), bSuccess && !Reader.IsError() && Reader.GetBitsLeft() == 0);
	if (TestEqual(TEXT("Stroke count is kept"), Received.Strokes.Num(), Saved.Num()))
	{
		for (int32 Index = 0; Index < Saved.Num(); ++Index)
		{
			const FDDPaintStroke& A = Saved[Index];
			const FDDPaintStroke& B = Received.Strokes[Index];
			TestTrue(TEXT("Stroke settings are kept"), A.Color == B.Color && A.bErase == B.bErase
				&& A.bContinuesPrevious == B.bContinuesPrevious && FMath::IsNearlyEqual(A.Radius, B.Radius, 0.02f));
			TestTrue(TEXT("Points are kept"), A.Points.Num() == B.Points.Num() && A.Points[0].Equals(B.Points[0], 0.03));
		}
	}

	// 한 번 줄인 값은 다시 보내도 변하지 않아야 고칠 때마다 그림이 밀리지 않습니다.
	FBitWriter SecondWriter(0, true);
	Received.NetSerialize(SecondWriter, nullptr, bSuccess);
	FBitReader SecondReader(SecondWriter.GetData(), SecondWriter.GetNumBits());
	FDDBodyPaintData Again;
	Again.NetSerialize(SecondReader, nullptr, bSuccess);
	TestTrue(TEXT("Sending again changes nothing"), Again == Received);

	// 점 하나짜리 획만 가득한 경우가 가장 큽니다. 엔진의 한 묶음 한도는 64KB입니다.
	FDDBodyPaintData Largest;
	for (int32 Index = 0; Index < UDDBodyPaintCanvas::MaxPoints; ++Index)
	{
		Largest.Strokes.AddDefaulted_GetRef().Points.Add(FVector(Index % 90, 0., 0.));
	}
	FBitWriter LargestWriter(0, true);
	Largest.NetSerialize(LargestWriter, nullptr, bSuccess);
	AddInfo(FString::Printf(TEXT("Largest paint: %lld bytes"), LargestWriter.GetNumBytes()));
	TestTrue(TEXT("Largest paint fits in one bunch"), LargestWriter.GetNumBytes() < 32 * 1024);

	// 한도를 넘는 데이터는 거부합니다.
	Largest.Strokes.AddDefaulted_GetRef().Points.Add(FVector::ZeroVector);
	FBitWriter TooManyWriter(0, true);
	Largest.NetSerialize(TooManyWriter, nullptr, bSuccess);
	FBitReader TooManyReader(TooManyWriter.GetData(), TooManyWriter.GetNumBits());
	Received.NetSerialize(TooManyReader, nullptr, bSuccess);
	TestTrue(TEXT("Too many strokes are rejected"), !bSuccess && TooManyReader.IsError());
	return !HasAnyErrors();
}
#endif
