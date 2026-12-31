#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Types/DDArenaTypes.h"
#include "DDArenaZone.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UPrimitiveComponent;

UCLASS()
class DONTDROP_API ADDArenaZone : public AActor
{
	GENERATED_BODY()
public:
	ADDArenaZone();
	UFUNCTION(BlueprintPure, Category = "Arena")
	int32 GetRingIndex() const;
	UFUNCTION(BlueprintPure, Category = "Arena")
	FZoneStateData GetZoneData() const;
	void BeginWarning(float CollapseServerTime);
	void CollapseZone();
	void ResetZone();
	void SetHammerWarning(AActor* Source, bool bEnabled);
	bool HasHammerWarning() const { return bHammerWarning; }
    // Owner-side aim preview only. Actual danger warnings remain replicated.
    void SetHammerPreview(UMaterialInterface* Material);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Arena")
	TObjectPtr<UStaticMeshComponent> PlatformMesh;
	// Same index collapses together; smaller indices collapse first.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena", meta = (ClampMin = "0"))
	int32 RingIndex = 0;
	// Optional warning material, applied to all material slots.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Arena")
	TObjectPtr<UMaterialInterface> WarningMaterial;
    UPROPERTY(EditDefaultsOnly, Category="Arena|Hammer Warning")
    TObjectPtr<UMaterialInterface> HammerWarningMaterial;
	UFUNCTION(BlueprintImplementableEvent, Category = "Arena")
	void OnZoneStateUpdated(const FZoneStateData& Data);

private:
	friend class ADDHexArenaBuilder;
	UPROPERTY(ReplicatedUsing = OnRep_ZoneData)
	FZoneStateData ZoneData;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> OriginalMaterials;
	bool bAppearanceCached = false;
	TMap<TWeakObjectPtr<UPrimitiveComponent>, ECollisionEnabled::Type> SavedCollisionModes;
	UFUNCTION()
	void OnRep_ZoneData();
	void ApplyZoneState();
    void ApplyWarningMaterials();
    UFUNCTION() void OnRep_HammerWarning();
    UPROPERTY(ReplicatedUsing=OnRep_HammerWarning) bool bHammerWarning = false;
    TSet<TWeakObjectPtr<AActor>> HammerWarningSources;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> HammerPreviewMaterial;
};
