#pragma once

#include "Map/DDHexArenaBuilder.h"
#include "DDSquareHexArenaBuilder.generated.h"

// Square tiles in centered rows, forming a stepped hexagonal outer silhouette.
UCLASS()
class DONTDROP_API ADDSquareHexArenaBuilder : public ADDHexArenaBuilder
{
	GENERATED_BODY()
public:
	ADDSquareHexArenaBuilder();
	// Actual tile width/depth after PlatformScale, before builder transform.
	UPROPERTY(EditAnywhere, Category = "Square Arena", meta = (ClampMin = "1", Units = "cm"))
	FVector2D TileSize = FVector2D(100.f, 100.f);
protected:
	virtual FVector GetCellOffset(int32 Q, int32 R) const override;
	virtual bool IsLayoutValid() const override;
};
