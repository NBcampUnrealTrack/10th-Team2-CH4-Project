#include "Map/DDArenaManager.h"

ADDArenaManager::ADDArenaManager()
{
	PrimaryActorTick.bCanEverTick = true;

}

bool ADDArenaManager::InitializeArena()
{
	return false;
}

bool ADDArenaManager::ResetArena()
{
	return false;
}

bool ADDArenaManager::IsArenaReady() const
{
	return false;
}

void ADDArenaManager::StartShrink(float MatchStartServerTime)
{
}

void ADDArenaManager::StopShrink()
{
}

void ADDArenaManager::BeginPlay()
{
	Super::BeginPlay();
	
}

void ADDArenaManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void ADDArenaManager::BeginRingWarning(int32 RingIndex, float CollapseServerTime)
{
}

void ADDArenaManager::CollapseRing(int32 RingIndex)
{
}

void ADDArenaManager::PublishShrinkState()
{
}

