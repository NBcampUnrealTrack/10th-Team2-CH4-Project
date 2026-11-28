#include "Map/DDArenaManager.h"
#include "Map/DDArenaZone.h"
#include "System/DDGameState.h"
#include "System/DDMatchGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDArena, Log, All);

ADDArenaManager::ADDArenaManager()
{
	PrimaryActorTick.bCanEverTick = false;
}

bool ADDArenaManager::InitializeArena()
{
	if (GetNetMode() == NM_Client || bRunning) return false;
	bReady = false;
	Zones.Reset();
	RingOrder.Reset();
	// A level has one owner for all arena zones, avoiding competing timers.
	for (TActorIterator<ADDArenaManager> It(GetWorld()); It; ++It)
	{
		if (*It != this)
		{
			UE_LOG(LogDDArena, Warning, TEXT("Arena initialization rejected: place only one ArenaManager."));
			return false;
		}
	}
	for (TActorIterator<ADDArenaZone> It(GetWorld()); It; ++It)
	{
		if (It->GetRingIndex() < 0) return false;
		Zones.Add(*It);
		RingOrder.AddUnique(It->GetRingIndex());
	}
	RingOrder.Sort();
	if (bKeepInnermostRing && !RingOrder.IsEmpty()) RingOrder.Pop();
	if (Zones.IsEmpty() || RingOrder.IsEmpty())
	{
		UE_LOG(LogDDArena, Warning, TEXT("Arena needs at least one collapsible ring (two rings when keeping the center)."));
		return false;
	}
	bReady = true;
	return true;
}

bool ADDArenaManager::IsArenaReady() const
{
	if (!bReady || RingOrder.IsEmpty()) return false;
	for (const ADDArenaZone* Zone : Zones)
	{
		if (!IsValid(Zone)) return false;
	}
	return true;
}

bool ADDArenaManager::ResetArena()
{
	if (GetNetMode() == NM_Client || !IsArenaReady()) return false;
	GetWorldTimerManager().ClearTimer(StageTimer);
	bRunning = false;
	CurrentRing = 0;
	for (ADDArenaZone* Zone : Zones) Zone->ResetZone();
	ShrinkData = FShrinkStateData();
	WarningTime = -1.0f;
	PublishShrinkState();
	return true;
}

void ADDArenaManager::StartShrink(float MatchStartServerTime)
{
	if (GetNetMode() == NM_Client || bRunning || !FMath::IsFinite(MatchStartServerTime)) return;
	ADDMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ADDMatchGameMode>();
	if (!Mode || !Mode->IsRoundInProgress() || !ResetArena()) return;
	EffectiveWarningDuration = FMath::Max(0.1f, WarningDuration);
	EffectiveRingDelay = FMath::Max(0.0f, DelayBetweenRings);
	bRunning = true;
	ShrinkData.RoundId = Mode->GetRoundId();
	ShrinkData.Phase = EShrinkPhase::Waiting;
	ShrinkData.TargetRingIndex = RingOrder[0];
	WarningTime = MatchStartServerTime + FMath::Max(0.0f, InitialDelay);
	ShrinkData.CollapseServerTime = WarningTime + EffectiveWarningDuration;
	PublishShrinkState();
	AdvanceShrink();
}

void ADDArenaManager::AdvanceShrink()
{
	if (GetNetMode() == NM_Client || !bRunning) return;
	ADDMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ADDMatchGameMode>();
	ADDGameState* State = GetWorld()->GetGameState<ADDGameState>();
	if (!Mode || !State || !Mode->IsRoundInProgress() || Mode->GetRoundId() != ShrinkData.RoundId)
	{
		StopShrink();
		return;
	}
	AdvanceShrinkAt(State->GetServerWorldTimeSeconds());
}

void ADDArenaManager::AdvanceShrinkAt(float ServerTime)
{
	GetWorldTimerManager().ClearTimer(StageTimer);
	// Deadlines stay anchored to match time even after a slow server frame.
	while (bRunning)
	{
		const float Deadline = ShrinkData.Phase == EShrinkPhase::Waiting
			? WarningTime : ShrinkData.CollapseServerTime;
		if (ServerTime < Deadline)
		{
			GetWorldTimerManager().SetTimer(StageTimer, this, &ThisClass::AdvanceShrink, Deadline - ServerTime, false);
			return;
		}
		const int32 RingIndex = RingOrder[CurrentRing];
		if (ShrinkData.Phase == EShrinkPhase::Waiting)
		{
			BeginRingWarning(RingIndex, ShrinkData.CollapseServerTime);
		}
		else
		{
			const float PreviousCollapseTime = ShrinkData.CollapseServerTime;
			CollapseRing(RingIndex);
			if (!bRunning) return;
			++CurrentRing;
			if (CurrentRing >= RingOrder.Num())
			{
				StopShrink();
				if (ADDMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ADDMatchGameMode>())
				{
					Mode->OnArenaShrinkCompleted(this, ShrinkData.RoundId);
				}
				return;
			}
			ShrinkData.Phase = EShrinkPhase::Waiting;
			ShrinkData.TargetRingIndex = RingOrder[CurrentRing];
			WarningTime = PreviousCollapseTime + EffectiveRingDelay;
			ShrinkData.CollapseServerTime = WarningTime + EffectiveWarningDuration;
			PublishShrinkState();
		}
	}
}

void ADDArenaManager::BeginRingWarning(int32 RingIndex, float CollapseServerTime)
{
	ShrinkData.Phase = EShrinkPhase::Warning;
	for (ADDArenaZone* Zone : Zones)
	{
		if (!bRunning) return;
		if (IsValid(Zone) && Zone->GetRingIndex() == RingIndex) Zone->BeginWarning(CollapseServerTime);
	}
	PublishShrinkState();
}

void ADDArenaManager::CollapseRing(int32 RingIndex)
{
	for (ADDArenaZone* Zone : Zones)
	{
		if (!bRunning) return;
		if (IsValid(Zone) && Zone->GetRingIndex() == RingIndex) Zone->CollapseZone();
	}
}

void ADDArenaManager::StopShrink()
{
	if (GetNetMode() == NM_Client) return;
	GetWorldTimerManager().ClearTimer(StageTimer);
	bRunning = false;
	ShrinkData.Phase = EShrinkPhase::Finished;
	ShrinkData.TargetRingIndex = INDEX_NONE;
	ShrinkData.CollapseServerTime = -1.0f;
	for (ADDArenaZone* Zone : Zones)
	{
		// Cancel a pending warning, but leave already collapsed zones collapsed.
		if (IsValid(Zone) && Zone->GetZoneData().State == EZoneState::Warning) Zone->ResetZone();
	}
	PublishShrinkState();
}

void ADDArenaManager::PublishShrinkState()
{
	if (ADDGameState* State = GetWorld()->GetGameState<ADDGameState>()) State->SetShrinkData(ShrinkData);
}

void ADDArenaManager::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_Client) return;
	if (ADDMatchGameMode* Mode = GetWorld()->GetAuthGameMode<ADDMatchGameMode>())
	{
		if (InitializeArena()) Mode->RegisterArena(this);
	}
}

void ADDArenaManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(StageTimer);
	bRunning = false;
	Super::EndPlay(EndPlayReason);
}
