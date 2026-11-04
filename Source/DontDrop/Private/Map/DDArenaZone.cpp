// Fill out your copyright notice in the Description page of Project Settings.


#include "Map/DDArenaZone.h"

// Sets default values
ADDArenaZone::ADDArenaZone()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

}

// Called when the game starts or when spawned
void ADDArenaZone::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ADDArenaZone::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

