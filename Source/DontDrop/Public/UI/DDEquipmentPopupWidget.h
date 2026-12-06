// DDEquipmentPopupWidget.h
// 장비 선택 팝업 (WBP_EquipmentPopup의 부모). 로비에서 E로 열고 닫는다.
// 무기 줄 / 방어구 줄에서 하나씩 고르고, 바뀐 게 있을 때만 확인 버튼이 켜진다.
//
// 데이터 출처
//   카드 목록 : UDDGameInstance의 WeaponTable / ArmorTable (행 이름 = 장비 ID)
//   장착 상태 : 내 ADDLobbyPlayerState의 WeaponId / ArmorId (복제)
//   장착 요청 : ADDLobbyPlayerState::ServerSelectEquipment → 결과는 OnEquipmentChanged / OnEquipmentRejected

#pragma once

#include "CoreMinimal.h"
#include "UI/DDPopupWidget.h"
#include "UI/DDItemCardWidget.h"
#include "DDEquipmentPopupWidget.generated.h"

class UHorizontalBox;
class UTextBlock;
class UTexture2D;
class UDDButtonWidget;
class UDDUnlockSubsystem;
class UDDHelmetPreviewWidget;
class UWidgetSwitcher;
class ADDLobbyPlayerState;
enum class EDDEquipRejectReason : uint8;

UCLASS(Abstract)
class DONTDROP_API UDDEquipmentPopupWidget : public UDDPopupWidget
{
	GENERATED_BODY()

protected:
	virtual void HandleCloseRequested() override;
	virtual void NativeOnInitialized() override;	// 버튼 연결 + 카드 생성 (한 번)
	virtual void BindData() override;				// 열릴 때: 장착 상태 읽기 + PlayerState 구독
	virtual void UnbindData() override;				// 닫힐 때: 구독 해제

	/** 카드로 쓸 WBP (WBP_DDItemCard). WBP의 Class Defaults에서 꼭 지정 */
	UPROPERTY(EditDefaultsOnly, Category = "DD|Equipment")
	TSubclassOf<UDDItemCardWidget> ItemCardClass;

	/** 테이블 행에 Icon이 비어 있을 때 쓰는 임시 아이콘 */
	UPROPERTY(EditDefaultsOnly, Category = "DD|Equipment")
	TObjectPtr<UTexture2D> FallbackWeaponIcon;

	UPROPERTY(EditDefaultsOnly, Category = "DD|Equipment")
	TObjectPtr<UTexture2D> FallbackArmorIcon;

	UPROPERTY(EditDefaultsOnly, Category = "DD|Equipment", meta = (ClampMin = "0"))
	float CardSpacing = 12.f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> HBox_Weapons;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> HBox_Armors;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UDDButtonWidget> Btn_Cancel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UDDButtonWidget> Btn_Confirm;

private:
	void CreateCustomizationPage();
	UFUNCTION()
	void OpenCustomization();
	void CloseCustomization();
	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> EquipmentPages;
	UPROPERTY(Transient)
	TObjectPtr<UDDHelmetPreviewWidget> CustomizationPage;
	FText EquipmentTitle;

	void CreateProgressText();

	void RefreshProgressText();

	UFUNCTION()
	void HandleUnlockProfileChanged();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ProgressText;

	TWeakObjectPtr<UDDUnlockSubsystem> BoundUnlocks;

	/** 테이블 → 카드 데이터 (검증을 통과한 행만) */
	TArray<FDDItemCardData> MakeWeaponCardData() const;
	TArray<FDDItemCardData> MakeArmorCardData() const;

	void BuildCards(const TArray<FDDItemCardData>& Items, UHorizontalBox* Box, TArray<TObjectPtr<UDDItemCardWidget>>& OutCards);

	/** PlayerState에서 장착 중인 장비를 읽는다. 복제 전이면 기본 장비 */
	void ReadEquippedFromPlayerState();

	/** 선택 / 장착 표시와 확인 버튼 상태를 현재 값으로 다시 그린다 */
	void RefreshCards();

	bool HasChanges() const;
	void SetWaitingForServer(bool bWaiting);

	ADDLobbyPlayerState* GetMyLobbyPlayerState() const;

	UFUNCTION()
	void HandleCardClicked(UDDItemCardWidget* ClickedCard);

	UFUNCTION()
	void HandleCancelClicked();

	UFUNCTION()
	void HandleConfirmClicked();

	void HandleEquipmentChanged();
	void HandleEquipmentRejected(EDDEquipRejectReason Reason);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDDItemCardWidget>> WeaponCards;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDDItemCardWidget>> ArmorCards;

	TWeakObjectPtr<ADDLobbyPlayerState> BoundPlayerState;
	FDelegateHandle EquipmentChangedHandle;
	FDelegateHandle EquipmentRejectedHandle;

	// 장착 중 (서버가 확정한 값) / 선택 중 (아직 확인 전)
	FName EquippedWeaponId;
	FName EquippedArmorId;
	FName SelectedWeaponId;
	FName SelectedArmorId;

	/** 확인을 누르고 서버 결과를 기다리는 중 */
	bool bWaitingForServer = false;
};
