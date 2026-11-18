#include "System/DDMatchGameMode.h"

#include "Character/DontDropCharacter.h"
#include "GameFramework/PlayerState.h"
#include "System/DDGameState.h"

int32 ADDMatchGameMode::ResolveKillCredit(APlayerState* VictimState) const
{
	const ADDGameState* State = GetGameState<ADDGameState>();
	if (!HasAuthority() || !IsValid(VictimState) || !State) return INDEX_NONE;
	const ADontDropCharacter* VictimCharacter = Cast<ADontDropCharacter>(VictimState->GetPawn());
	if (!IsValid(VictimCharacter)) return INDEX_NONE;

	APlayerState* AttackerState = nullptr;
	double HitTime = 0.0;
	if (!VictimCharacter->GetLastHitInfo(AttackerState, HitTime)
		|| !IsValid(AttackerState) || AttackerState == VictimState
		|| AttackerState->GetWorld() != GetWorld()) return INDEX_NONE;

	const double Elapsed = State->GetServerWorldTimeSeconds() - HitTime;
	const double Window = FMath::IsFinite(KillCreditWindowSeconds) ? FMath::Max(0.f, KillCreditWindowSeconds) : 5.f;
	if (!FMath::IsFinite(Elapsed) || Elapsed < 0.0 || Elapsed > Window) return INDEX_NONE;

	const int32* AttackerIndex = ParticipantIndices.Find(TWeakObjectPtr<APlayerState>(AttackerState));
	return AttackerIndex && PlayerResults.IsValidIndex(*AttackerIndex)
		? PlayerResults[*AttackerIndex].PlayerId : INDEX_NONE;
}
