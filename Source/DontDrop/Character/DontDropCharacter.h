// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"

#include "Character/PlayerDataRow.h"
#include "Character/PlayerMovementTuningRow.h"
#include "Character/CharacterAppearanceRow.h"
#include "Character/DDBodyPaint.h"

#include "Combat/ArmorComponent.h"
#include "Combat/CombatEquipmentInterface.h"

#include "DontDropCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
struct FInputActionInstance;
class UCombatComponent;
class UKnockbackComponent;
class UChargeMovementComponent;
class APlayerState;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
USTRUCT()
struct FCharacterAppearanceComponents
{
    GENERATED_BODY()
    UPROPERTY(Transient)
    TArray<TObjectPtr<USkeletalMeshComponent>> Meshes;
};

UCLASS(abstract)
class ADontDropCharacter : public ACharacter, public ICombatEquipmentInterface
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;


	// 플레이어 스탯용 데이터 테이블
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	FDataTableRowHandle PlayerData;

	// 플레이어 변경 스탯용 데이터 테이블
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Data")
	FDataTableRowHandle PlayerMovementTuning;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Data")
    FDataTableRowHandle DefaultAppearanceRow;

    UPROPERTY(Transient)
    TMap<FName, FCharacterAppearanceComponents> AppearancePartComponents;

	// 외형 테이블 행과 방어구 부위 연결
	UPROPERTY(EditDefaultsOnly, Category = "Appearance|Armor")
	TMap<FName, EDDArmorPart> ArmorAppearanceParts;

	// 전투 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cobat")
	UCombatComponent* CombatComponent = nullptr;	

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cobat")
	UArmorComponent* ArmorComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cobat")
	UKnockbackComponent* KnockbackComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Combat")
	UChargeMovementComponent* ChargeMovementComponent = nullptr;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* AttackAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* BlockAction;
private:
    // Pawn-owned appearance; no dependency on the removed character PlayerState.
    UPROPERTY(ReplicatedUsing=OnRep_AppearanceSelections)
    TArray<FCharacterAppearanceSelection> AppearanceSelections;
    UFUNCTION()
    void OnRep_AppearanceSelections();
    void RefreshAppearance();
    bool UpdateAppearanceMeshes(const TArray<FCharacterAppearanceSelection>& Selections,
        bool bValidateRequestedSelections, TArray<FCharacterAppearanceSelection>& AppliedSelections);
    UFUNCTION(Server, Reliable)
    void ServerApplyAppearanceSelections(const TArray<FCharacterAppearanceSelection>& Selections);

	// 구역별 몸 색. EDDBodyRegion 순서이며, 알파가 0이면 원래 몸 색입니다. 비어 있으면 전부 원래 색입니다.
	UPROPERTY(ReplicatedUsing=OnRep_BodyColors)
	TArray<FColor> BodyColors;
	UFUNCTION()
	void OnRep_BodyColors();
	UFUNCTION(Server, Reliable)
	void ServerApplyBodyColors(const TArray<FColor>& Colors);
	UPROPERTY(ReplicatedUsing=OnRep_BodyPaint)
	FDDBodyPaintData BodyPaintData;
	UFUNCTION()
	void OnRep_BodyPaint();
	UFUNCTION(Server, Reliable)
	void ServerApplyBodyPaint(const FDDBodyPaintData& Paint);
	UPROPERTY(Transient)
	TObjectPtr<UDDBodyPaintCanvas> BodyPaint;

	// 맵을 옮겨 새로 만들어진 캐릭터에도 같은 외형을 입히기 위해 서버에 보관합니다.
	void SaveAppearance() const;
	void RestoreAppearance();
	TWeakObjectPtr<APlayerState> AppearanceOwner;
    UFUNCTION()
    void HandleBlockMovementChanged(bool bBlocking);
    void HandleChargeMovementChanged();
    float BlockMoveSpeedMultiplier = 0.1f;
    float BlockAccelerationMultiplier = 0.1f;

	// ApplyCharacterData에서 테이블 값 또는 구조체 기본값을 저장합니다.
	float BaseMaxWalkSpeed {};
	float BaseMaxAcceleration {};
	float BaseBrakingDecelerationWalking {};
	float BaseGroundFriction {};
	float BaseGravityScale {};
	float BaseJumpZVelocity {};
	float BaseAirControl {};
	float BaseBrakingDecelerationFalling {};
	float BaseFallingLateralFriction {};
	float BaseRotationRateYaw {};

	float WeightSpeedReductionFactor {};
	float WeightAccelerationReductionFactor {};
	float WeightGroundBrakingReductionFactor {};
	float WeightFallingBrakingReductionFactor {};
	float WeightGroundFrictionReductionFactor {};
	float WeightFallingFrictionReductionFactor {};
	float WeightGravityIncreaseFactor {};
	float MinSpeed {};
	float StartMoveSpeed {};
	float AccelerationTime {};
	float MinAccelerationAlpha {};

	/*
	bool bBaseUseSeparateBrakingFriction = false;
	float BaseBrakingFriction = 0.f;
	float BaseBrakingFrictionFactor = 2.f;
	float MaxArmorWeight = 100.f;
	float LookSensitivity = 1.f;
	*/

public:
    virtual FRotator GetViewRotation() const override;

	/** Constructor */
	ADontDropCharacter();
    // Server getter only; the CombatComponent owns all hit-history data.
    UFUNCTION(BlueprintPure, Category="Combat|Hit")
    bool GetLastHitInfo(APlayerState*& OutAttacker, double& OutServerHitTime) const;
    virtual bool InitializeCombatEquipment_Implementation(FName WeaponID, FName ArmorID) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PossessedBy(AController* NewController) override;
    UFUNCTION(BlueprintCallable, Category="Appearance")
    void ApplyAppearanceSelections(const TArray<FCharacterAppearanceSelection>& Selections);
    bool CanSelectHelmet(int32 Index) const;
    bool CanSelectFace(int32 Index) const;
	const TArray<FCharacterAppearanceSelection>& GetAppearanceSelections() const { return AppearanceSelections; }	

	/** 구역별 몸 색을 적용합니다. EDDBodyRegion 순서로 DDBodyRegionCount개를 넘겨야 합니다. */
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void ApplyBodyColors(const TArray<FColor>& Colors);
	const TArray<FColor>& GetBodyColors() const { return BodyColors; }
	/** 몸에 직접 칠한 획을 적용합니다. 서버를 거쳐 모든 플레이어에게 보입니다. */
	void ApplyBodyPaint(const TArray<FDDPaintStroke>& Strokes);
	const TArray<FDDPaintStroke>& GetBodyPaint() const { return BodyPaintData.Strokes; }
	/** 몸 메시의 머티리얼에 구역 색과 칠을 넣습니다. 미리보기 캐릭터도 같은 함수를 씁니다. Paint가 없으면 칠하지 않은 상태입니다. */
	static void SetBodyMeshColors(USkeletalMeshComponent& Body, const TArray<FColor>& Colors, UTexture* Paint = nullptr);

	// 커스터마이징 미리보기에서 현재 외형을 복사할 때 씁니다.
	const TMap<FName, FCharacterAppearanceComponents>& GetAppearancePartComponents() const { return AppearancePartComponents; }
	const UDataTable* GetAppearanceTable() const { return DefaultAppearanceRow.DataTable; }
	/** 갑옷 종류마다 고른 디자인을 저장하는 외형 행 이름. 무방비는 NAME_None입니다. */
	static FName GetArmorDesignRowName(EDDArmorType Type);
	TConstArrayView<FDDArmorDesign> GetArmorDesigns(EDDArmorType Type) const;
	const FDDArmorDesign* FindArmorDesign(EDDArmorType Type, int32 Index) const;
	/** 외형 행에서 입힐 파츠를 찾습니다. 첫 번째 파츠는 방어구 디자인에 따라 바뀝니다. */
	const FCharacterMeshPart* FindAppearancePart(FName RowName, int32 PartIndex, const FDDArmorDesign* ArmorDesign) const;
	/** 지금 입은 갑옷 종류 */
	EDDArmorType GetWornArmorType() const;
	bool IsArmorAppearanceRow(FName RowName) const { return ArmorAppearanceParts.Contains(RowName); }
	void ApplyArmorColor(USkeletalMeshComponent& Part, EDDArmorType Type) const;

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	virtual void BeginPlay() override;

protected:
	// 방어구 상태가 변경되면 이동 속도를 갱신합니다.
	UFUNCTION()
	void HandleArmorStateChanged(const FArmorSnapshot& State);

protected:

	// 남아 있는 방어구 외형 표시
	// 방어구 색은 방어구 데이터 테이블(FDDArmorRow의 Appearance 항목)에서 읽습니다.
	FName AppliedArmorColorID;
	void RefreshArmorColor();
	void UpdateArmorAppearance(const TArray<EDDArmorPart>& RemainingParts);

	// 방어구 무게로 속도, 공중 감속도, 마찰력, 중력을 갱신합니다.
	void ApplyArmorWeightToMovement(float ArmorWeight);

	//플레이어 데이터 적용
	void ApplyCharacterData();

	/** Called for movement input */
	void Move(const FInputActionInstance& Instance);

	// 지상에서 정지 상태로 입력을 시작하면 출발 속도를 적용합니다.
	void StartMoving(const FInputActionInstance& Instance);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

	void Attack();
    void StopAttack();

	void StartBlock();

	void StopBlock();

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);


	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

