#include "Map/DDFallDetector.h"

ADDFallDetector::ADDFallDetector()
{
	PrimaryActorTick.bCanEverTick = true;

}

// Called when the game starts or when spawned
void ADDFallDetector::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ADDFallDetector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void ADDFallDetector::ReportFall(APlayerState* Target, int32 ExpectedRoundId)
{
}

