#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DDHexArenaBuilder.generated.h"

class ADDArenaZone;
class UStaticMesh;

// Editor placement tool. Generated zones are ordinary saved, replicated level actors.
UCLASS()
class DONTDROP_API ADDHexArenaBuilder : public AActor
{
	GENERATED_BODY()
public:
	ADDHexArenaBuilder();
	UFUNCTION(CallInEditor, Category = "Hex Arena")
	void GeneratePlatforms();
	UFUNCTION(CallInEditor, Category = "Hex Arena")
	void ClearGeneratedPlatforms();

	// Rings around the center: 0 = 1 tile, 1 = 7, 2 = 19, 3 = 37.
	UPROPERTY(EditAnywhere, Category = "Hex Arena", meta = (ClampMin = "0", ClampMax = "20"))
	int32 RingCount = 3;
	UPROPERTY(EditAnywhere, Category = "Hex Arena")
	TSubclassOf<ADDArenaZone> PlatformClass;
	// Regular hexagonal prism, with one vertex pointing along local +X.
	UPROPERTY(EditAnywhere, Category = "Hex Arena")
	TObjectPtr<UStaticMesh> HexMesh;
	// Center-to-vertex distance AFTER PlatformScale, in builder-local cm.
	UPROPERTY(EditAnywhere, Category = "Hex Arena", meta = (ClampMin = "1", Units = "cm"))
	float HexRadius = 100.f;
	UPROPERTY(EditAnywhere, Category = "Hex Arena", meta = (ClampMin = "0", Units = "cm"))
	float Gap = 0.f;
	UPROPERTY(EditAnywhere, Category = "Hex Arena")
	FVector PlatformScale = FVector::OneVector;
	// Use 30 if the mesh has an edge, rather than a vertex, facing +X.
	UPROPERTY(EditAnywhere, Category = "Hex Arena", meta = (Units = "deg"))
	float MeshYawOffset = 0.f;

	static FVector CellLocation(int32 Q, int32 R, float Radius, float EdgeGap);
	static int32 CellDistance(int32 Q, int32 R);
protected:
	virtual void BuildLayout(TMap<FIntPoint, int32>& CellRings) const;
	virtual FVector GetCellOffset(int32 Q, int32 R) const;
	virtual bool IsLayoutValid() const;
private:
	UPROPERTY(VisibleInstanceOnly, Category = "Hex Arena")
	TArray<TObjectPtr<ADDArenaZone>> GeneratedPlatforms;
	void ClearOwnedPlatforms();
};
