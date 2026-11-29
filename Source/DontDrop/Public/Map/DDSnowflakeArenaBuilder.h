#pragma once

#include "Map/DDHexArenaBuilder.h"
#include "DDSnowflakeArenaBuilder.generated.h"

UCLASS()
class DONTDROP_API ADDSnowflakeArenaBuilder : public ADDHexArenaBuilder
{
	GENERATED_BODY()

public:
	ADDSnowflakeArenaBuilder();

	// Outer radius of the center platform, in hex grid steps.
	UPROPERTY(EditAnywhere, Category = "Snowflake Arena", meta = (ClampMin = "1", ClampMax = "16"))
	int32 HubRadius = 2;

	// Maximum tiles on each side branch. Branches taper near the hub and tips.
	UPROPERTY(EditAnywhere, Category = "Snowflake Arena", meta = (ClampMin = "1", ClampMax = "9"))
	int32 ForkLength = 3;

	// Number of grid steps between successive branch pairs along a stem.
	UPROPERTY(EditAnywhere, Category = "Snowflake Arena", meta = (ClampMin = "2", ClampMax = "6"))
	int32 ForkSpacing = 2;

	UPROPERTY(EditAnywhere, Category = "Snowflake Arena")
	bool bOpenCenter = false;

protected:
	virtual void BuildLayout(TMap<FIntPoint, int32>& CellRings) const override;
	virtual bool IsLayoutValid() const override;
};
