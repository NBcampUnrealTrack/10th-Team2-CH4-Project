// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "UI/DDUITypes.h"
#include "DDUISubsystem.generated.h"

class UDDBaseWidget;

UCLASS()
class DONTDROP_API UDDUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	void RefreshScreen();							// 상태로 화면 다시 결정
	void ShowConnectingScreen();					// 접속 대기 화면 (신호)
	void ShowEquipmentSelect(bool bIsChangeMode);	// 구현예정
	void CloseEquipmentSelect();					// 구현예정
	void ShowPopup(EDDPopup PopupType);				// 팝업 열기
	void CloseTopPopup();							// 가장 위 팝업 닫기
	void ShowNotice(const FText& Message);			// 범용 알림
	

#if !UE_BUILD_SHIPPING
	void DebufForceScreen(EDDScreen NewScreen);
#endif

private:
	void ApplyInputMode(EDDScreen Screen);                 // 화면별 입력 모드 · 커서
	APlayerController* GetOwningPlayerController() const;  // 내 PC 꺼내기

	void BindGameData();  
	// void HandleConnectResult(EFailConnect Result); // 구현 예정
	EDDScreen DecideScreen() const;
	void ShowScreen(EDDScreen NewScreen);
	UDDBaseWidget* CreateWidgetFromSettings(TSoftClassPtr<UDDBaseWidget> WidgetClass, int32 ZOrder);

	EDDScreen CurrentScreen = EDDScreen::None;

	UPROPERTY()
	TObjectPtr<UDDBaseWidget> CurrentScreenWidget;

	UPROPERTY()
	TArray<TObjectPtr<UDDBaseWidget>> PopupStack;

	// TObjectPtr<UDDEquipmentSelectWidget> EquipmentSelectWidget;		// 구현 예정
	// TObjectPtr<UDDEventBannerWidget> EventBanner;					// 구현 예정
	// EFailConnect PendingFailReason;									// 구현 예정

};
