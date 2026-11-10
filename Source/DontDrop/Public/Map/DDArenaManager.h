#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Types/DDArenaTypes.h"
#include "DDArenaManager.generated.h"

class ADDArenaZone;

UCLASS()
class DONTDROP_API ADDArenaManager : public AActor
{
	GENERATED_BODY()
public:
	ADDArenaManager();
	bool InitializeArena();
	bool ResetArena();
	bool IsArenaReady() const;
	void StartShrink(float MatchStartServerTime);
	void StopShrink();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Timing", meta = (ClampMin = "0.0", Units = "s"))
	float InitialDelay = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Timing", meta = (ClampMin = "0.1", Units = "s"))
	float WarningDuration = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena|Timing", meta = (ClampMin = "0.0", Units = "s"))
	float DelayBetweenRings = 10.0f;
	// If enabled, the highest RingIndex remains as a permanent center platform.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	bool bKeepInnermostRing = false;

private:
	friend struct FDDArenaTestAccess;
	UPROPERTY(Transient)
	TArray<TObjectPtr<ADDArenaZone>> Zones;
	TArray<int32> RingOrder;
	FShrinkStateData ShrinkData;
	FTimerHandle StageTimer;
	bool bReady = false;
	bool bRunning = false;
	int32 CurrentRing = 0;
	float WarningTime = -1.0f;
	float EffectiveWarningDuration = 3.0f;
	float EffectiveRingDelay = 10.0f;
	void AdvanceShrink();
	void AdvanceShrinkAt(float ServerTime);
	void BeginRingWarning(int32 RingIndex, float CollapseServerTime);
	void CollapseRing(int32 RingIndex);
	void PublishShrinkState();
};
