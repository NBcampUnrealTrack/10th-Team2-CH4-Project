#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "DDBodyPaint.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTextureRenderTarget2D;

/** 몸에 칠한 획 하나. 위치는 몸 메시의 기본 자세 기준(cm)이라 어떤 자세에서도 같은 곳에 칠해집니다. */
USTRUCT()
struct FDDPaintStroke
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FVector> Points;

	UPROPERTY()
	FColor Color = FColor::White;

	UPROPERTY()
	float Radius = 4.f;

	UPROPERTY()
	bool bErase = false;

	// 한 번에 그은 선이 몸 밖으로 끊겼다 이어진 경우. 되돌리기는 이어진 획을 한꺼번에 지웁니다.
	UPROPERTY()
	bool bContinuesPrevious = false;

	bool operator==(const FDDPaintStroke& Other) const = default;
};

/** 한 캐릭터에 칠한 획 전체. 일반 배열 복제의 크기 한도(2048개, 64KB)에 걸리지 않게 직접 압축해서 보냅니다. */
USTRUCT()
struct FDDBodyPaintData
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FDDPaintStroke> Strokes;

	bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess);
	bool operator==(const FDDBodyPaintData& Other) const = default;
};

template<>
struct TStructOpsTypeTraits<FDDBodyPaintData> : public TStructOpsTypeTraitsBase2<FDDBodyPaintData>
{
	enum
	{
		WithNetSerializer = true,
		WithIdenticalViaEquality = true
	};
};

/** 획 기록을 색칠 텍스처로 그립니다. 텍스처는 M_DD_Body의 BodyPaintTexture로 씁니다. */
UCLASS(Transient)
class UDDBodyPaintCanvas : public UObject
{
	GENERATED_BODY()

public:
	static constexpr float MinRadius = 1.f;
	static constexpr float MaxRadius = 8.f;
	static constexpr int32 MaxPoints = 1500;

	UDDBodyPaintCanvas();
	virtual void BeginDestroy() override;

	void BeginStroke(const FColor& Color, float Radius, bool bErase);
	void AddPoint(const FVector& Point);
	/** 다음 점을 이전 점과 잇지 않습니다. */
	void BreakStroke();
	void EndStroke();

	void Undo();
	void Clear();
	/** bSpreadOverFrames면 여러 프레임에 나눠 그려서 다른 플레이어의 칠을 받을 때 화면이 끊기지 않게 합니다. */
	void SetStrokes(const TArray<FDDPaintStroke>& NewStrokes, bool bSpreadOverFrames = false);

	/** 빈 획을 빼고 크기와 점 개수를 허용 범위로 맞춥니다. */
	static TArray<FDDPaintStroke> LimitStrokes(const TArray<FDDPaintStroke>& Source);

	const TArray<FDDPaintStroke>& GetStrokes() const { return Strokes; }
	int32 GetPointCount() const { return PointCount; }
	/** 칠한 적이 없으면 nullptr입니다. */
	UTextureRenderTarget2D* GetTexture() const { return Target; }

	UMaterialInterface* GetPickMaterial() const { return PickMaterial; }
	/** 위치 텍스처에 0~1로 저장된 값을 몸 기준 위치(cm)로 되돌립니다. */
	FVector DecodePosition(const FLinearColor& Encoded) const;

private:
	struct FSegment
	{
		FVector Start;
		FVector End;
		FColor Color;
		float Radius;
		bool bErase;
	};

	void Redraw(bool bSpreadOverFrames = false);
	void QueueSegment(const FDDPaintStroke& Stroke, const FVector& Start, const FVector& End);
	/** 쌓인 선분을 순서대로 그립니다. 다 그리면 true입니다. */
	bool DrawQueued(int32 MaxDraws);
	bool TickDraw(float DeltaTime);
	bool PrepareTarget();

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BrushMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> EraserMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> PickMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Brush;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Eraser;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Target;
	UPROPERTY(Transient)
	TArray<FDDPaintStroke> Strokes;

	FDDPaintStroke Pending;	// 다음 점이 들어오면 새 획으로 추가할 설정
	bool bDrawing = false;
	bool bStartNewStroke = false;
	int32 PointCount = 0;
	TArray<FSegment> Queue;
	int32 QueueHead = 0;
	FTSTicker::FDelegateHandle DrawTicker;
};
