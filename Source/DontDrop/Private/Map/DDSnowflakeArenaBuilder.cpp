#include "Map/DDSnowflakeArenaBuilder.h"

ADDSnowflakeArenaBuilder::ADDSnowflakeArenaBuilder()
{
	RingCount = 14;
	HexRadius = 127.4f;
}

bool ADDSnowflakeArenaBuilder::IsLayoutValid() const
{
	return Super::IsLayoutValid()
		&& HubRadius >= 1 && HubRadius <= 16
		&& ForkLength >= 1 && ForkLength <= 9
		&& ForkSpacing >= 2 && ForkSpacing <= 6
		&& RingCount >= HubRadius + 4;
}

void ADDSnowflakeArenaBuilder::BuildLayout(TMap<FIntPoint, int32>& CellRings) const
{
	const FIntPoint Directions[] = {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}};
	const int32 DirectionCount = UE_ARRAY_COUNT(Directions);
	const int32 InnerArmEnd = (HubRadius + RingCount) / 2;

	for (int32 Q = -HubRadius; Q <= HubRadius; ++Q)
	{
		for (int32 R = -HubRadius; R <= HubRadius; ++R)
		{
			const int32 Distance = CellDistance(Q, R);
			if (Distance <= HubRadius && (!bOpenCenter || Distance > 0))
			{
				CellRings.Add(FIntPoint(Q, R), 2);
			}
		}
	}

	for (int32 Index = 0; Index < DirectionCount; ++Index)
	{
		const FIntPoint Direction = Directions[Index];
		for (int32 Step = HubRadius + 1; Step <= RingCount; ++Step)
		{
			CellRings.Add(Direction * Step, Step <= InnerArmEnd ? 1 : 0);
		}

		const FIntPoint Left = Directions[(Index + 1) % DirectionCount];
		const FIntPoint Right = Directions[(Index + DirectionCount - 1) % DirectionCount];
		for (int32 JunctionStep = HubRadius + 2; JunctionStep <= RingCount - 2; JunctionStep += ForkSpacing)
		{
			// Keep neighboring stems apart and leave a bare tip beyond the final fork.
			const int32 BranchLength = FMath::Min3(ForkLength, JunctionStep - 2, (RingCount - JunctionStep) / 2);
			const FIntPoint Junction = Direction * JunctionStep;
			for (int32 Step = 1; Step <= BranchLength; ++Step)
			{
				const int32 RingIndex = JunctionStep + Step <= InnerArmEnd ? 1 : 0;
				CellRings.Add(Junction + Left * Step, RingIndex);
				CellRings.Add(Junction + Right * Step, RingIndex);
			}
		}
	}
}
