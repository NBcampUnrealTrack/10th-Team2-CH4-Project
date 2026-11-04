// Fill out your copyright notice in the Description page of Project Settings.


#include "System/DDMatchGameMode.h"

bool ADDMatchGameMode::RegisterArena(ADDArenaManager* InArena)
{
	return false;
}

bool ADDMatchGameMode::RequestStartRound()
{
	return false;
}

bool ADDMatchGameMode::RequestElimination(APlayerState* Target, EEliminationReason Reason, int32 ExpectedRoundId)
{
	return false;
}

bool ADDMatchGameMode::RequestReturnToLobby()
{
	return false;
}

int32 ADDMatchGameMode::GetRoundId() const
{
	return int32();
}

bool ADDMatchGameMode::IsRoundInProgress() const
{
	return false;
}

void ADDMatchGameMode::BeginRound()
{
}

void ADDMatchGameMode::ProcessPendingEliminations()
{
}

void ADDMatchGameMode::EvaluateSoloResult()
{
}

void ADDMatchGameMode::EvaluateTeamResult()
{
}

void ADDMatchGameMode::FinishRound(const FMatchResult& InResult)
{
}

void ADDMatchGameMode::ReturnToLobby()
{
}

void ADDMatchGameMode::PublishMatchState()
{
}
