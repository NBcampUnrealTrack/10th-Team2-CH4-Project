#include "UI/DDUISubsystem.h"
#include "UI/DDUISettings.h"
#include "System/DDPlayerSettings.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDNoticePopupWidget.h" 
#include "UI/DDEquipmentPopupWidget.h"
#include "UI/DDLobbyWidget.h"
#include "UI/DDConnectingWidget.h"
#include "System/DDGameInstance.h"
#include "System/DDGameState.h"   
#include "System/DDLobbyGameMode.h"
#include "System/DDLobbyPlayerState.h"
#include "Lobby/GameState/DDListenGameState.h"
#include "Lobby/PlayerState/DDListenPlayerState.h"
#include "Lobby/Enums/DDLobbyEnums.h"
#include "Lobby/Settings/DDLobbySettings.h"
#include "Lobby/SubSystem/DDLobbySessionSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UObjectGlobals.h" 
#include "Engine/Engine.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"


#define LOCTEXT_NAMESPACE "DDUISubsystem"

void UDDUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GetMutableDefault<UDDPlayerSettings>()->InitializeAudio();

	if (UDDLobbySessionSubsystem* Sessions = GetLobbySessions())
	{
		CreateSessionHandle = Sessions->OnCreateSessionComplete.AddUObject(
			this, &UDDUISubsystem::HandleCreateSessionComplete);
		JoinSessionHandle = Sessions->OnJoinSessionComplete.AddUObject(
			this, &UDDUISubsystem::HandleJoinSessionComplete);
	}

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UDDUISubsystem::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UDDUISubsystem::HandleTravelFailure);
	}

	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
		this, &UDDUISubsystem::HandlePostLoadMap);
}

void UDDUISubsystem::Deinitialize()
{
	GetMutableDefault<UDDPlayerSettings>()->ReleaseAudio();
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);

	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}

	if (UDDLobbySessionSubsystem* Sessions = GetLobbySessions())
	{
		Sessions->OnCreateSessionComplete.Remove(CreateSessionHandle);
		Sessions->OnJoinSessionComplete.Remove(JoinSessionHandle);
	}

	CurrentScreenWidget = nullptr;
	PopupStack.Empty();

	UnbindGameData();

	Super::Deinitialize();
}

void UDDUISubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);

	if (NewPlayerController)
	{
		HandleArrivedAtWorld(NewPlayerController->GetWorld());
	}
}

void UDDUISubsystem::RefreshScreen()
{
	const EDDScreen NewScreen = DecideScreen();
	if (NewScreen == CurrentScreen)
	{
		return;
	}
	ShowScreen(NewScreen);
}

void UDDUISubsystem::ShowConnectingScreen()
{
	ShowScreen(EDDScreen::Connecting);
}

UDDBaseWidget* UDDUISubsystem::ShowPopup(EDDPopup PopupType)
{
	const UDDUISettings* Settings = GetDefault<UDDUISettings>();
	const TSoftClassPtr<UDDBaseWidget>* WidgetClass = Settings->PopupWidgetClasses.Find(PopupType);
	if (!WidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DDUISubsystem::ShowPopup] WBP not set: %s"), *UEnum::GetValueAsString(PopupType));
		return nullptr;
	}	

	UDDBaseWidget* Popup = CreateWidgetFromSettings(*WidgetClass, Settings->PopupZOrder + PopupStack.Num());
	if (!Popup)
	{
		return nullptr;
	}

	PopupStack.Add(Popup);
	ApplyInputMode();
	return Popup;
}

void UDDUISubsystem::CloseTopPopup()
{
	if (PopupStack.IsEmpty())
	{
		return;
	}

	UDDBaseWidget* TopPopup = PopupStack.Pop();
	if (TopPopup)
	{
		TopPopup->RemoveFromParent();
	}
	ApplyInputMode();
}

void UDDUISubsystem::ShowNotice(const FText& Message)
{
	if (UDDNoticePopupWidget* Notice = Cast<UDDNoticePopupWidget>(ShowPopup(EDDPopup::Notice)))
	{
		Notice->SetMessage(Message);
	}
}

void UDDUISubsystem::StartCreateSession(const FString& RoomName)
{
	UDDLobbySessionSubsystem* Sessions = GetLobbySessions();
	if (!Sessions)
	{
		ShowNotice(LOCTEXT("NoGameInstance", "세션을 시작할 수 없어요. 게임 인스턴스 설정을 확인해 주세요"));
		return;
	}

	ShowConnectingScreen();
	if (UDDConnectingWidget* ConnectingWidget = Cast<UDDConnectingWidget>(CurrentScreenWidget))
	{
		ConnectingWidget->SetMode(EDDNameInputMode::Create);   // "방을 만드는 중"
	}
	Sessions->RequestCreateSession(RoomName);
}

void UDDUISubsystem::CancelConnecting()
{
	if (UDDLobbySessionSubsystem* Sessions = GetLobbySessions())
	{
		Sessions->CancelPendingRequest();
	}
	RefreshScreen();
}

void UDDUISubsystem::StartJoinSession(const FBlueprintSessionResult& SessionResult)
{
	UDDLobbySessionSubsystem* Sessions = GetLobbySessions();
	if (!Sessions)
	{
		ShowNotice(LOCTEXT("NoGameInstance", "세션을 시작할 수 없어요. 게임 인스턴스 설정을 확인해 주세요"));
		return;
	}

	CloseAllPopups();   // 세션 목록 팝업 닫기
	ShowConnectingScreen();
	if (UDDConnectingWidget* ConnectingWidget = Cast<UDDConnectingWidget>(CurrentScreenWidget))
	{
		ConnectingWidget->SetMode(EDDNameInputMode::Join);     // "방에 참가하는 중"
	}
	Sessions->RequestJoinSession(SessionResult);
}

void UDDUISubsystem::LeaveSession()
{
	UDDLobbySessionSubsystem* Sessions = GetLobbySessions();
	if (!Sessions)
	{
		return;
	}

	bIsLeaving = true;   // 스스로 나갈 때 생기는 연결 종료는 에러로 보지 않음
	CloseAllPopups();
	Sessions->RequestLeaveSession();
}

void UDDUISubsystem::BindGameData()
{
	UWorld* World = GetLocalPlayer() ? GetLocalPlayer()->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	if (AGameStateBase* GameState = World->GetGameState())
	{
		BindToGameState(GameState);   // 이미 있으면 바로
	}
	else
	{
		// 클라이언트는 GameState가 PC보다 늦게 복제될 수 있음 → 도착하면 구독
		GameStateWaitingWorld = World;
		GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &UDDUISubsystem::BindToGameState);
	}
}

void UDDUISubsystem::BindToGameState(AGameStateBase* GameState)
{
	// 기다리던 중이었다면 대기 구독 해제
	if (GameStateWaitingWorld.IsValid())
	{
		GameStateWaitingWorld->GameStateSetEvent.Remove(GameStateSetHandle);
		GameStateWaitingWorld.Reset();
	}

	// 메인, 로비 레벨은 ADDGameState가 아님 → 레벨 기준 판단만 사용
	ADDGameState* DDGameState = Cast<ADDGameState>(GameState);
	if (DDGameState)
	{
		BoundGameState = DDGameState;
		MatchStateHandle = DDGameState->OnMatchStateChanged.AddUObject(
			this, &UDDUISubsystem::HandleMatchStateChanged);

		UpdateKillLog(DDGameState->GetMatchData(), /*bSilent*/ true);
	}

	RefreshScreen();   // 구독 전에 이미 바뀐 단계도 반영
}

void UDDUISubsystem::UnbindGameData()
{
	ResetKillLog();

	if (BoundGameState.IsValid())
	{
		BoundGameState->OnMatchStateChanged.Remove(MatchStateHandle);
	}
	BoundGameState.Reset();

	if (GameStateWaitingWorld.IsValid())
	{
		GameStateWaitingWorld->GameStateSetEvent.Remove(GameStateSetHandle);
	}
	GameStateWaitingWorld.Reset();
}

void UDDUISubsystem::HandleMatchStateChanged(const FMatchStateData& MatchData)
{
	UE_LOG(LogTemp, Log, TEXT("[UISubsystem::HandleMatchStateChanged] Phase: %s, Alive: %d"),
		*UEnum::GetValueAsString(MatchData.Phase), MatchData.AlivePlayerCount);
	UpdateKillLog(MatchData, /*bSilent*/ false);
	RefreshScreen();
}

bool UDDUISubsystem::ShouldShowSpectatorHUD(const FMatchStateData& MatchData) const
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	const APlayerState* PlayerState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
	if (!PlayerState)
	{
		return false;
	}

	const int32 MyPlayerId = PlayerState->GetPlayerId();   // 확인 5번: 서준님 PlayerId와 같은 값이어야 함
	for (const FPlayerMatchResult& Player : MatchData.Players)
	{
		if (Player.PlayerId == MyPlayerId)
		{
			return Player.bEliminated;
		}
	}
	// Mid-match arrivals have no result entry of their own.
	return true;
}

EDDScreen UDDUISubsystem::DecideScreen() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UWorld* World = LocalPlayer ? LocalPlayer->GetWorld() : nullptr;
	if (!World)
	{
		return EDDScreen::None;
	}

	// 1. 메인 화면
	const UDDUISettings* Settings = GetDefault<UDDUISettings>();
	const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
	if (CurrentLevelName == Settings->MainMenuLevel.GetAssetName())
	{
		return EDDScreen::Main;
	}

	// 2. 게임 화면 - 구현 예정 -> 내 탈락 여부로 Lobby / InGame / Spectate / Result 결정

	if (CurrentLevelName == UDDLobbySettings::Get().LobbyLevel.GetAssetName())
	{
		return EDDScreen::Lobby;
	}

	// 3. 게임 단계
	const ADDGameState* DDGameState = BoundGameState.Get();
	if (!DDGameState)
	{
		return EDDScreen::None;   // GameState 도착 전
	}

	const FMatchStateData MatchData = DDGameState->GetMatchData();
	switch (MatchData.Phase)
	{
	//case EMatchPhase::FinalResult:
	case EMatchPhase::Result:
		return EDDScreen::Result;

	case EMatchPhase::FinalResult:
		return EDDScreen::FinalResult;   // 빠지면 default(Waiting)로 떨어짐

	case EMatchPhase::Intro:
		return EDDScreen::None; // Hide waiting UI during the camera fade and intro.

	case EMatchPhase::Playing:
		return ShouldShowSpectatorHUD(MatchData) ? EDDScreen::Spectate : EDDScreen::InGame;

	case EMatchPhase::Lobby:
	default:
		return EDDScreen::Waiting; 
	}
	//return EDDScreen::None;
}

void UDDUISubsystem::ShowScreen(EDDScreen NewScreen)
{
	UE_LOG(LogTemp, Log, TEXT("[DDUISubsystem::ShowScreen] ShowScreen: %s"), *UEnum::GetValueAsString(NewScreen));

	// 1. 이전 화면 닫기
	if (CurrentScreenWidget)
	{
		CurrentScreenWidget->RemoveFromParent();
		CurrentScreenWidget = nullptr;
	}
	CurrentScreen = NewScreen;

	if (NewScreen == EDDScreen::None)
	{
		return;
	}

	// 2. 새 화면 열기
	const UDDUISettings* Settings = GetDefault<UDDUISettings>();
	const TSoftClassPtr<UDDBaseWidget>* WidgetClass = Settings->ScreenWidgetClasses.Find(NewScreen);
	if (!WidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[DDUISubsystem::ShowScreen] WBP not set: %s"), *UEnum::GetValueAsString(NewScreen));
		return;
	}
	CurrentScreenWidget = CreateWidgetFromSettings(*WidgetClass, Settings->ScreenZOrder);

	// 3. 입력 모드
	ApplyInputMode();
}

UDDBaseWidget* UDDUISubsystem::CreateWidgetFromSettings(TSoftClassPtr<UDDBaseWidget> WidgetClass, int32 ZOrder)
{
	APlayerController* PlayerController = GetOwningPlayerController();
	UClass* LoadedClass = WidgetClass.LoadSynchronous();
	if (!PlayerController || !LoadedClass)
	{
		return nullptr;
	}

	UDDBaseWidget* Widget = CreateWidget<UDDBaseWidget>(PlayerController, LoadedClass);
	if (Widget)
	{
		Widget->AddToViewport(ZOrder);
	}
	return Widget;
}

void UDDUISubsystem::HandleCreateSessionComplete(bool bSuccess)
{
	if (bSuccess)
	{
		return;   // 세션 서브시스템(또는 BP)이 로비 레벨을 엶 → PlayerControllerChanged에서 화면 결정
	}

	RefreshScreen();   // 메인 화면으로
	ShowNotice(LOCTEXT("CreateSessionFailed", "방을 만들지 못했어요. 다시 시도해 주세요"));
}

UDDLobbySessionSubsystem* UDDUISubsystem::GetLobbySessions() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameInstance* GameInstance = LocalPlayer ? LocalPlayer->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UDDLobbySessionSubsystem>() : nullptr;
}

void UDDUISubsystem::HandleJoinSessionComplete(bool bSuccess)
{
	if (bSuccess)
	{
		return;   // 엔진이 호스트에게 이동 → PlayerControllerChanged에서 화면 결정
	}

	RefreshScreen();
	ShowNotice(LOCTEXT("JoinSessionFailed", "방에 참가하지 못했어요. 방이 가득 찼거나 닫혔을 수 있어요"));
}

void UDDUISubsystem::CloseAllPopups()
{
	while (!PopupStack.IsEmpty())
	{
		CloseTopPopup();
	}
}

void UDDUISubsystem::ApplyInputMode()
{
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController)
	{
		return;
	}

	const bool bIsGameScreen = (CurrentScreen == EDDScreen::Lobby
		|| CurrentScreen == EDDScreen::InGame
		|| CurrentScreen == EDDScreen::Spectate
		|| CurrentScreen == EDDScreen::Waiting);
	const bool bUseGameInput = PopupStack.IsEmpty() && bIsGameScreen;

	if (bIsGameScreen && PopupStack.IsEmpty())
	{
		// 게임 화면: 게임 입력만
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->SetShowMouseCursor(false);
	}
	else if (bIsGameScreen)
	{
		// 게임 화면 + 팝업: 캐릭터 조작 유지 + 커서로 팝업 클릭 (UX 1번)
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PlayerController->SetInputMode(InputMode);
		PlayerController->SetShowMouseCursor(true);
	}
	else
	{
		// 메뉴 화면: UI 입력만
		FInputModeUIOnly InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerController->SetInputMode(InputMode);
		PlayerController->SetShowMouseCursor(true);
	}
}

bool UDDUISubsystem::IsMyWorld(const UWorld* World) const
{
	// GEngine 이벤트는 모든 월드의 에러가 옴 → PIE에서 다른 창의 에러는 무시
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return !World || !LocalPlayer || World == LocalPlayer->GetWorld();
}

void UDDUISubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (bIsLeaving || !IsMyWorld(World))
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[UISubsystem::HandleNetworkFailure] %s / %s"),
		ENetworkFailure::ToString(FailureType), *ErrorString);

	EDDConnectFailReason Reason = EDDConnectFailReason::Unknown;
	switch (FailureType)
	{
	case ENetworkFailure::ConnectionLost:
	case ENetworkFailure::ConnectionTimeout:
		Reason = EDDConnectFailReason::ConnectionLost;
		break;

	case ENetworkFailure::NetChecksumMismatch:
	case ENetworkFailure::NetGuidMismatch:
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer:
		Reason = EDDConnectFailReason::VersionMismatch;
		break;

	case ENetworkFailure::NetDriverListenFailure:
		Reason = EDDConnectFailReason::ListenFailed;
		break;

	case ENetworkFailure::PendingConnectionFailure:
	case ENetworkFailure::FailureReceived:
	case ENetworkFailure::NetDriverCreateFailure:
	case ENetworkFailure::NetDriverAlreadyExists:
		Reason = EDDConnectFailReason::ConnectFailed;
		break;

	default:
		break;
	}

	// Lobby GameMode가 PreLogin에서 돌려준 거절 사유 (DDLobbyError, Lock 서브시스템 문구)
	if (ErrorString.Contains(DDLobbyError::Full))
	{
		Reason = EDDConnectFailReason::LobbyFull;
	}
	else if (ErrorString.Contains(DDLobbyError::MatchStarted))
	{
		Reason = EDDConnectFailReason::MatchStarted;
	}
	else if (ErrorString.Contains(TEXT("locked")))
	{
		Reason = EDDConnectFailReason::LobbyLocked;
	}

	SetPendingFailReason(Reason);
}

void UDDUISubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (bIsLeaving || !IsMyWorld(World))
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[UISubsystem::HandleTravelFailure] %s / %s"),
		ETravelFailure::ToString(FailureType), *ErrorString);

	SetPendingFailReason(FailureType == ETravelFailure::PackageVersion
		? EDDConnectFailReason::VersionMismatch
		: EDDConnectFailReason::TravelFailed);
}

void UDDUISubsystem::SetPendingFailReason(EDDConnectFailReason Reason)
{
	// 첫 에러가 진짜 원인 → 뒤따라오는 에러로 덮어쓰지 않음
	if (PendingFailReason == EDDConnectFailReason::None)
	{
		PendingFailReason = Reason;
	}
}

void UDDUISubsystem::ShowPendingFailReason()
{
	if (PendingFailReason == EDDConnectFailReason::None)
	{
		return;
	}

	const FText Message = GetFailReasonText(PendingFailReason);
	PendingFailReason = EDDConnectFailReason::None;   // 읽고 지우기
	ShowNotice(Message);
}

FText UDDUISubsystem::GetFailReasonText(EDDConnectFailReason Reason)
{
	switch (Reason)
	{
	case EDDConnectFailReason::ConnectionLost:
		return LOCTEXT("FailConnectionLost", "호스트와의 연결이 끊어졌어요");
	case EDDConnectFailReason::VersionMismatch:
		return LOCTEXT("FailVersion", "게임 버전이 달라요. 최신 빌드로 업데이트해 주세요");
	case EDDConnectFailReason::ListenFailed:
		return LOCTEXT("FailListen", "방을 열지 못했어요. 다시 시도해 주세요");
	case EDDConnectFailReason::ConnectFailed:
		return LOCTEXT("FailConnect", "방이 가득 찼거나 닫혔을 수 있어요");
	case EDDConnectFailReason::TravelFailed:
		return LOCTEXT("FailTravel", "이동 중 문제가 생겼어요. 다시 시도해 주세요");
	case EDDConnectFailReason::LobbyFull:
		return LOCTEXT("FailLobbyFull", "방이 가득 찼어요");
	case EDDConnectFailReason::LobbyLocked:
		return LOCTEXT("FailLobbyLocked", "방장이 방을 잠갔어요");
	case EDDConnectFailReason::MatchStarted:
		return LOCTEXT("FailMatchStarted", "이미 게임이 시작된 방이에요");
	default:
		return LOCTEXT("FailUnknown", "연결에 문제가 생겼어요");
	}
}

APlayerController* UDDUISubsystem::GetOwningPlayerController() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer ? LocalPlayer->GetPlayerController(LocalPlayer->GetWorld()) : nullptr;
}

void UDDUISubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (LoadedWorld && IsMyWorld(LoadedWorld))   // PIE: 다른 창의 맵 로드는 무시
	{
		HandleArrivedAtWorld(LoadedWorld);
	}
}

void UDDUISubsystem::HandleArrivedAtWorld(UWorld* World)
{
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!World || !PlayerController)
	{
		return;   // PlayerController가 없으면 PlayerControllerChanged 때 다시
	}

	// 같은 레벨이라도 PlayerController가 바뀌었으면 다시 처리 (Seamless Travel 교체 대비)
	if (World == LastArrivedWorld.Get() && PlayerController == LastArrivedController.Get())
	{
		return;
	}
	LastArrivedWorld = World;
	LastArrivedController = PlayerController;

	UE_LOG(LogTemp, Log, TEXT("[UISubsystem::HandleArrivedAtWorld] %s / %s"),
		*World->GetMapName(), *GetNameSafe(PlayerController));

	// 이전 레벨의 화면과 팝업을 직접 닫기
	if (CurrentScreenWidget)
	{
		CurrentScreenWidget->RemoveFromParent();
	}
	for (UDDBaseWidget* Popup : PopupStack)
	{
		if (Popup)
		{
			Popup->RemoveFromParent();
		}
	}

	UnbindGameData();
	CurrentScreen = EDDScreen::None;
	CurrentScreenWidget = nullptr;
	PopupStack.Empty();

	BindGameData();
	RefreshScreen();

	bIsLeaving = false;
	ShowPendingFailReason();

	BindUIInput(GetOwningPlayerController());
}

void UDDUISubsystem::BindUIInput(APlayerController* PlayerController)
{
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return;
	}

	const UDDUISettings* Settings = GetDefault<UDDUISettings>();

	// 1. UI 입력 설정(IMC) 등록
	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
		ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		UInputMappingContext* Context = Settings->UIMappingContext.LoadSynchronous();
		if (Context && !InputSubsystem->HasMappingContext(Context))
		{
			InputSubsystem->AddMappingContext(Context, Settings->UIMappingPriority);
		}

		// 로비 팀 / 모드 키: 입력 에셋 없이 코드로 만든다 (키는 Project Settings > DD Lobby)
		if (!LobbyMappingContext)
		{
			const UDDLobbySettings& LobbySettings = UDDLobbySettings::Get();
			LobbyMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_DDLobbyRuntime"));
			TeamAction = NewObject<UInputAction>(this, TEXT("IA_DDLobbyTeam"));
			MatchTypeAction = NewObject<UInputAction>(this, TEXT("IA_DDLobbyMatchType"));
			TeamAction->ValueType = EInputActionValueType::Boolean;
			MatchTypeAction->ValueType = EInputActionValueType::Boolean;
			if (LobbySettings.TeamSwitchKey.IsValid())
			{
				LobbyMappingContext->MapKey(TeamAction, LobbySettings.TeamSwitchKey);
			}
			if (LobbySettings.MatchTypeKey.IsValid())
			{
				LobbyMappingContext->MapKey(MatchTypeAction, LobbySettings.MatchTypeKey);
			}
		}
		if (!InputSubsystem->HasMappingContext(LobbyMappingContext))
		{
			InputSubsystem->AddMappingContext(LobbyMappingContext, Settings->UIMappingPriority);
		}
	}

	// 2. 입력 액션 연결
	UEnhancedInputComponent* InputComponent = Cast<UEnhancedInputComponent>(PlayerController->InputComponent);
	if (!InputComponent)
	{
		// 클라이언트는 InputComponent가 한 박자 늦게 만들어질 수 있음 → 다음 틱에 다시
		TWeakObjectPtr<APlayerController> WeakController = PlayerController;
		PlayerController->GetWorldTimerManager().SetTimerForNextTick([this, WeakController]()
		{
			BindUIInput(WeakController.Get());
		});
		return;
	}

	if (InputComponent == BoundInputComponent.Get())
	{
		return;   // 같은 InputComponent에 두 번 연결하지 않음
	}
	BoundInputComponent = InputComponent;

	if (UInputAction* Action = Settings->MenuAction.LoadSynchronous())
	{
		InputComponent->BindAction(Action, ETriggerEvent::Started, this, &UDDUISubsystem::HandleMenuInput);
	}
	if (UInputAction* Action = Settings->EquipmentAction.LoadSynchronous())
	{
		InputComponent->BindAction(Action, ETriggerEvent::Started, this, &UDDUISubsystem::HandleEquipmentInput);
	}
	if (UInputAction* Action = Settings->ReadyAction.LoadSynchronous())
	{
		InputComponent->BindAction(Action, ETriggerEvent::Started, this, &UDDUISubsystem::HandleReadyInput);
	}
	if (TeamAction)
	{
		InputComponent->BindAction(TeamAction.Get(), ETriggerEvent::Started, this, &UDDUISubsystem::HandleTeamInput);
	}
	if (MatchTypeAction)
	{
		InputComponent->BindAction(MatchTypeAction.Get(), ETriggerEvent::Started, this, &UDDUISubsystem::HandleMatchTypeInput);
	}
}

// 화면에 따라 반응할지 결정 (지금은 로그만, 2-2부터 기능 연결)
void UDDUISubsystem::HandleMenuInput()
{
	// 1. 팝업이 열려 있으면 ESC = 가장 위 팝업 닫기
	if (!PopupStack.IsEmpty())
	{
		CloseTopPopup();
		return;
	}

	// 2. 설정을 열 수 있는 화면에서만
	const bool bCanOpenSettings = (CurrentScreen == EDDScreen::Lobby
		|| CurrentScreen == EDDScreen::Waiting
		|| CurrentScreen == EDDScreen::InGame
		|| CurrentScreen == EDDScreen::Spectate);

	if (bCanOpenSettings)
	{
		ShowPopup(EDDPopup::Settings);
	}
}

void UDDUISubsystem::HandleEquipmentInput()
{
	if (CurrentScreen != EDDScreen::Lobby)
	{
		return;
	}

	// 팝업이 열려 있을 때: 맨 위가 장비 팝업이면 E = 닫기 (토글), 다른 팝업이면 무시
	if (!PopupStack.IsEmpty())
	{
		const UDDBaseWidget* TopPopup = PopupStack.Last();
		if (TopPopup && TopPopup->IsA<UDDEquipmentPopupWidget>())
		{
			CloseTopPopup();
		}
		return;
	}

	// 준비 중에는 변경 불가
	const APlayerController* PlayerController = GetOwningPlayerController();
	const ADDLobbyPlayerState* LobbyPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDLobbyPlayerState>() : nullptr;
	if (LobbyPlayerState && LobbyPlayerState->IsLobbyReady())
	{
		ShowNotice(LOCTEXT("EquipmentLocked", "준비를 취소해야 장비를 바꿀 수 있어요"));
		return;
	}

	ShowPopup(EDDPopup::Equipment);
}

// F 키: 임시로 호스트 게임 시작
void UDDUISubsystem::HandleReadyInput()
{
	if (CurrentScreen != EDDScreen::Lobby || !PopupStack.IsEmpty())
	{
		return;   // 로비에서, 팝업이 없을 때만
	}

	const APlayerController* PlayerController = GetOwningPlayerController();
	bool bRequested = false;

	// Lobby 스택(ADDListenGameMode) 우선, 없으면 기존 System 로비
	if (ADDListenPlayerState* ListenPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDListenPlayerState>() : nullptr)
	{
		ListenPlayerState->ServerSetLobbyReady(!ListenPlayerState->IsLobbyReady());
		bRequested = true;
	}
	else if (ADDLobbyPlayerState* LobbyPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDLobbyPlayerState>() : nullptr)
	{
		LobbyPlayerState->ServerSetLobbyReady(!LobbyPlayerState->IsLobbyReady());
		bRequested = true;
	}

	// 결과(글자 변경)는 복제 후 로비 HUD가 반영. 키캡 눌림은 입력 즉시 보여준다
	if (bRequested)
	{
		if (UDDLobbyWidget* LobbyWidget = Cast<UDDLobbyWidget>(CurrentScreenWidget))
		{
			LobbyWidget->PlayReadyKeyFeedback();
		}
	}
}

// T 키: 다른 팀으로 이동 (팀전, 준비 전). 결과는 복제로 반영, 거절은 OnRequestRejected 알림
void UDDUISubsystem::HandleTeamInput()
{
	if (CurrentScreen != EDDScreen::Lobby || !PopupStack.IsEmpty())
	{
		return;
	}

	const APlayerController* PlayerController = GetOwningPlayerController();
	ADDListenPlayerState* ListenPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDListenPlayerState>() : nullptr;
	const ADDListenGameState* ListenGameState = PlayerController ? PlayerController->GetWorld()->GetGameState<ADDListenGameState>() : nullptr;
	if (!ListenPlayerState || !ListenGameState)
	{
		return;   // System 로비에는 팀이 없음
	}

	if (ListenGameState->GetMatchType() != EMatchType::Team)
	{
		ShowNotice(LOCTEXT("TeamOnlyInTeamMode", "팀전일 때만 팀을 바꿀 수 있어요"));
		return;
	}
	if (ListenPlayerState->IsLobbyReady())
	{
		ShowNotice(LOCTEXT("TeamLockedWhileReady", "준비를 취소해야 팀을 바꿀 수 있어요"));
		return;
	}

	ListenPlayerState->ServerRequestTeam(ListenPlayerState->GetTeam() == ETeam::Red ? ETeam::Blue : ETeam::Red);
}

// M 키: 방장만 개인전 / 팀전 전환 (모두의 준비가 풀린다)
void UDDUISubsystem::HandleMatchTypeInput()
{
	if (CurrentScreen != EDDScreen::Lobby || !PopupStack.IsEmpty())
	{
		return;
	}

	const APlayerController* PlayerController = GetOwningPlayerController();
	ADDListenPlayerState* ListenPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDListenPlayerState>() : nullptr;
	const ADDListenGameState* ListenGameState = PlayerController ? PlayerController->GetWorld()->GetGameState<ADDListenGameState>() : nullptr;
	if (!ListenPlayerState || !ListenGameState)
	{
		return;
	}

	if (!ListenGameState->IsHost(ListenPlayerState))
	{
		ShowNotice(LOCTEXT("ModeHostOnly", "방장만 게임 방식을 바꿀 수 있어요"));
		return;
	}

	ListenPlayerState->ServerRequestMatchType(ListenGameState->GetMatchType() == EMatchType::Team ? EMatchType::Solo : EMatchType::Team);
}

FText UDDUISubsystem::GetLobbyRejectText(EDDLobbyRejectReason Reason)
{
	switch (Reason)
	{
	case EDDLobbyRejectReason::Ready:
		return LOCTEXT("RejectReady", "준비를 취소한 뒤 다시 시도해 주세요");
	case EDDLobbyRejectReason::NotHost:
		return LOCTEXT("RejectNotHost", "방장만 할 수 있어요");
	case EDDLobbyRejectReason::NotTeamMode:
		return LOCTEXT("RejectNotTeamMode", "팀전일 때만 팀을 바꿀 수 있어요");
	case EDDLobbyRejectReason::TeamFull:
		return LOCTEXT("RejectTeamFull", "그 팀은 자리가 꽉 찼어요");
	case EDDLobbyRejectReason::InvalidTeam:
		return LOCTEXT("RejectInvalidTeam", "선택할 수 없는 팀이에요");
	case EDDLobbyRejectReason::NotInLobby:
		return LOCTEXT("RejectNotInLobby", "지금은 바꿀 수 없어요");
	default:
		return LOCTEXT("RejectUnknown", "요청을 처리하지 못했어요");
	}
}

void UDDUISubsystem::UpdateKillLog(const FMatchStateData& MatchData, bool bSilent)
{
	// 새 라운드면 처음부터
	if (MatchData.RoundId != KillLogRoundId)
	{
		ResetKillLog();
		KillLogRoundId = MatchData.RoundId;
	}

	const APlayerController* PlayerController = GetOwningPlayerController();
	const UWorld* World = PlayerController ? PlayerController->GetWorld() : nullptr;

	for (const FPlayerMatchResult& Player : MatchData.Players)
	{
		if (!Player.bEliminated || KnownEliminatedPlayerIds.Contains(Player.PlayerId))
		{
			continue;
		}
		KnownEliminatedPlayerIds.Add(Player.PlayerId);

		// 늦게 도착했을 때 이미 지난 탈락은 기록만 하고 표시하지 않음
		if (bSilent)
		{
			continue;
		}

		FDDKillLogEntry Entry;
		Entry.VictimName = Player.PlayerName;
		Entry.bDisconnected = Player.bDisconnected;
		Entry.CreatedTime = World ? World->GetTimeSeconds() : 0.0;

		if (Player.KillerPlayerId != INDEX_NONE)
		{
			const FPlayerMatchResult* Killer = MatchData.Players.FindByPredicate(
				[&Player](const FPlayerMatchResult& Candidate) { return Candidate.PlayerId == Player.KillerPlayerId; });
			if (Killer)
			{
				Entry.KillerName = Killer->PlayerName;
			}
		}

		RecentKillLogs.Add(Entry);
		if (RecentKillLogs.Num() > MaxRecentKillLogs)
		{
			RecentKillLogs.RemoveAt(0);
		}

		UE_LOG(LogTemp, Log, TEXT("[UISubsystem::KillLog] %s -> %s%s"),
			Entry.KillerName.IsEmpty() ? TEXT("(없음)") : *Entry.KillerName,
			*Entry.VictimName, Entry.bDisconnected ? TEXT(" (연결 끊김)") : TEXT(""));

		OnKillLogAdded.Broadcast(Entry);
	}
}

void UDDUISubsystem::ResetKillLog()
{
	KnownEliminatedPlayerIds.Reset();
	RecentKillLogs.Reset();
	KillLogRoundId = INDEX_NONE;
}


#if !UE_BUILD_SHIPPING
void UDDUISubsystem::DebugForceScreen(EDDScreen NewScreen)
{
	ShowScreen(NewScreen);
}
#endif

#undef LOCTEXT_NAMESPACE
