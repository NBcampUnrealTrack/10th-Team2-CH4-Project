#include "Map/DDArenaZone.h"

ADDArenaZone::ADDArenaZone()
{
	PrimaryActorTick.bCanEverTick = true;

}

int32 ADDArenaZone::GetRingIndex() const
{
	return int32();
}

FZoneStateData ADDArenaZone::GetZoneData() const
{
	return FZoneStateData();
}

void ADDArenaZone::BeginWarning(float CollapseServerTime)
{
}

void ADDArenaZone::CollapseZone()
{
}

void ADDArenaZone::ResetZone()
{
}

void ADDArenaZone::BeginPlay()
{
	Super::BeginPlay();
	
}

void ADDArenaZone::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void ADDArenaZone::ApplyZoneState()
{
}

