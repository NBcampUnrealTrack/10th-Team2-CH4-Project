// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "UI/DDUITypes.h"
#include "Engine/EngineBaseTypes.h" 
#include "DDUISubsystem.generated.h"

class UDDBaseWidget;
class UDDLobbySessionSubsystem;
class UInputAction;
class UInputMappingContext;
enum class EDDLobbyRejectReason : uint8;
class AGameStateBase;
class ADDGameState;
class UNetDriver;
struct FBlueprintSessionResult;
struct FMatchStateData;


DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDKillLogAdded, const FDDKillLogEntry&);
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
	UDDBaseWidget* ShowPopup(EDDPopup PopupType);	// 팝업 열기
	void CloseTopPopup();							// 가장 위 팝업 닫기
	void ShowNotice(const FText& Message);			// 범용 알림
	void StartCreateSession(const FString& RoomName);   // 접속 대기 화면 + 세션 생성 요청
	void CancelConnecting();                            // 요청 취소 + 메인 화면
	void StartJoinSession(const FBlueprintSessionResult& SessionResult);   // 접속 대기 화면 + 세션 참가 요청
	void LeaveSession();							 // 로비 or 게임에서 메인으로 나가기
	EDDScreen GetCurrentScreen() const { return CurrentScreen; }

	// 로비 요청 거절 사유 문구 (팀 / 모드)
	static FText GetLobbyRejectText(EDDLobbyRejectReason Reason);

	FOnDDKillLogAdded OnKillLogAdded;
	const TArray<FDDKillLogEntry>& GetRecentKillLogs() const { return RecentKillLogs; }



#if !UE_BUILD_SHIPPING
	void DebugForceScreen(EDDScreen NewScreen);
#endif

private:
	void ApplyInputMode();                 // 화면별 입력 모드 · 커서
	APlayerController* GetOwningPlayerController() const;  // 내 PC 꺼내기

	void BindGameData();  
	void BindToGameState(AGameStateBase* GameState);      // GameState를 찾으면 구독
	void UnbindGameData();                                // 이전 레벨 구독 정리
	void HandleMatchStateChanged(const FMatchStateData& MatchData);
	bool ShouldShowSpectatorHUD(const FMatchStateData& MatchData) const;

	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
	void HandlePostLoadMap(UWorld* LoadedWorld);
	void HandleArrivedAtWorld(UWorld* World);
	bool IsMyWorld(const UWorld* World) const;
	void SetPendingFailReason(EDDConnectFailReason Reason);
	void ShowPendingFailReason();
	static FText GetFailReasonText(EDDConnectFailReason Reason);

	// void HandleConnectResult(EFailConnect Result); // 구현 예정
	EDDScreen DecideScreen() const;
	void ShowScreen(EDDScreen NewScreen);
	UDDBaseWidget* CreateWidgetFromSettings(TSoftClassPtr<UDDBaseWidget> WidgetClass, int32 ZOrder);

	EDDScreen CurrentScreen = EDDScreen::None;

	UPROPERTY()
	TObjectPtr<UDDBaseWidget> CurrentScreenWidget;

	UPROPERTY()
	TArray<TObjectPtr<UDDBaseWidget>> PopupStack;

	void HandleCreateSessionComplete(bool bSuccess);
	UDDLobbySessionSubsystem* GetLobbySessions() const;   // 세션 요청 창구 (Lobby 서브시스템)

	FDelegateHandle CreateSessionHandle;

	void HandleJoinSessionComplete(bool bSuccess);
	void CloseAllPopups();

	FDelegateHandle JoinSessionHandle;

	TWeakObjectPtr<ADDGameState> BoundGameState;
	FDelegateHandle MatchStateHandle;

	TWeakObjectPtr<UWorld> GameStateWaitingWorld;   // GameState 도착을 기다리는 월드
	FDelegateHandle GameStateSetHandle;

	EDDConnectFailReason PendingFailReason = EDDConnectFailReason::None;
	bool bIsLeaving = false;   // 스스로 나가는 중에는 에러 알림 안 함

	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;

	TWeakObjectPtr<UWorld> LastArrivedWorld;
	FDelegateHandle PostLoadMapHandle;

	void BindUIInput(APlayerController* PlayerController);
	void HandleMenuInput();
	void HandleEquipmentInput();
	void HandleReadyInput();
	void HandleTeamInput();        // T: 다른 팀으로 (팀전)
	void HandleMatchTypeInput();   // M: 개인전 / 팀전 (방장)

	// 팀 / 모드 키는 에셋 없이 런타임에 만든다
	UPROPERTY()
	TObjectPtr<UInputMappingContext> LobbyMappingContext;

	UPROPERTY()
	TObjectPtr<UInputAction> TeamAction;

	UPROPERTY()
	TObjectPtr<UInputAction> MatchTypeAction;

	TWeakObjectPtr<UInputComponent> BoundInputComponent;

	TWeakObjectPtr<APlayerController> LastArrivedController;

	void UpdateKillLog(const FMatchStateData& MatchData, bool bSilent);
	void ResetKillLog();

	TSet<int32> KnownEliminatedPlayerIds;
	int32 KillLogRoundId = INDEX_NONE;
	TArray<FDDKillLogEntry> RecentKillLogs;

	static constexpr int32 MaxRecentKillLogs = 5;

	// TObjectPtr<UDDEventBannerWidget> EventBanner;					// 구현 예정
};
