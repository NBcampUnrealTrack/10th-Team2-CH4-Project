#include "Map/DDSquareHexArenaBuilder.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADDSquareHexArenaBuilder::ADDSquareHexArenaBuilder()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) HexMesh = Cube.Object;
	PlatformScale = FVector(1.f, 1.f, .2f);
}

FVector ADDSquareHexArenaBuilder::GetCellOffset(int32 Q, int32 R) const
{
	// Row lengths for radius 2: 3, 4, 5, 4, 3. Alternate rows offset half a tile.
	return FVector((Q + R * .5f) * (TileSize.X + Gap), R * (TileSize.Y + Gap), 0.f);
}

bool ADDSquareHexArenaBuilder::IsLayoutValid() const
{
	// Half-turns preserve the width/depth axes; arbitrary angles cause gaps/overlaps.
	return FMath::IsFinite(TileSize.X) && FMath::IsFinite(TileSize.Y)
		&& TileSize.X >= 1.f && TileSize.Y >= 1.f
		&& FMath::IsNearlyZero(FMath::Fmod(MeshYawOffset, 180.f), .001f);
}
