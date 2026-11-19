#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "Combat/ArmorComponent.h"
#include "DDMyEquipmentWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;
class APawn;
class ADDGameState;
struct FMatchStateData;

// 인게임 "내 장비": 무기 이름·아이콘 + 방어구 이름·아이콘 + 부위 3개 상태 (기존 ArmorStatus를 확장).
//
// 게임 중 무기와 방어구 종류는 바뀌지 않는다 → 이름·아이콘은 한 번만 읽는다 (복제 전이면 짧게 다시 시도).
// 바뀌는 건 부위 상태뿐:
//   부서짐   → ArmorComponent::OnArmorStateChanged (즉시)
//   라운드 리셋 → GameState RoundId 변경 시 다시 읽기 (OnArmorStateChanged는 부위가 "줄 때"만 오므로)
UCLASS(Abstract)
class DONTDROP_API UDDMyEquipmentWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativePreConstruct() override;
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Panel;   // HUD 판

    // 무기
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_WeaponIcon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_Weapon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_Weapon;

    // 방어구
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_ArmorIcon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_Armor;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_Armor;

    // 부위 (기존 ArmorStatus WBP의 이미지)
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> HelmetImage;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> ChestImage;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> LegsImage;

    /** 테이블 행에 Icon이 비어 있을 때 (장비 팝업, 로비와 같은 임시 아이콘) */
    UPROPERTY(EditDefaultsOnly, Category = "DD|Equipment")
    TObjectPtr<UTexture2D> FallbackWeaponIcon;

    UPROPERTY(EditDefaultsOnly, Category = "DD|Equipment")
    TObjectPtr<UTexture2D> FallbackArmorIcon;

private:
    UFUNCTION()
    void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

    UFUNCTION()
    void HandleArmorStateChanged(const FArmorSnapshot& State);

    void HandleMatchStateChanged(const FMatchStateData& MatchData);

    void BindToPawn(APawn* Pawn);
    void UnbindFromPawn();

    /** 무기·방어구 이름과 아이콘 (한 번). 복제 전이면 0.1초 뒤 다시 */
    void TryReadEquipment();

    /** 부위 3개 색 */
    void RefreshParts();
    void SetPartColor(UImage* PartImage, bool bBroken) const;

    TWeakObjectPtr<APlayerController> BoundPlayerController;
    TWeakObjectPtr<APawn> BoundPawn;
    TWeakObjectPtr<UArmorComponent> BoundArmor;
    TWeakObjectPtr<ADDGameState> BoundGameState;
    FDelegateHandle MatchStateHandle;

    FTimerHandle ReadRetryTimerHandle;
    FTimerHandle PartsRecheckTimerHandle;

    int32 LastRoundId = INDEX_NONE;
};