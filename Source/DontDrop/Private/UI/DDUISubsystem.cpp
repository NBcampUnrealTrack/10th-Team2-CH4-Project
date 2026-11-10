#include "UI/DDUISubsystem.h"
#include "UI/DDUISettings.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDNoticePopupWidget.h" 
#include "System/DDGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "DDUISubsystem"

void UDDUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UDDGameInstance* GameInstance = GetDDGameInstance())
	{
		CreateSessionHandle = GameInstance->OnCreateSessionComplete.AddUObject(
			this, &UDDUISubsystem::HandleCreateSessionComplete);
		JoinSessionHandle = GameInstance->OnJoinSessionComplete.AddUObject(
			this, &UDDUISubsystem::HandleJoinSessionComplete);
	}
}

void UDDUISubsystem::Deinitialize()
{
	if (UDDGameInstance* GameInstance = GetDDGameInstance())
	{
		GameInstance->OnCreateSessionComplete.Remove(CreateSessionHandle);
		GameInstance->OnJoinSessionComplete.Remove(JoinSessionHandle);
	}

	CurrentScreenWidget = nullptr;
	PopupStack.Empty();

	Super::Deinitialize();
}

void UDDUISubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	UE_LOG(LogTemp, Log, TEXT("[DDUISubsystem::PlayerControllerChanged] PlyaerControllerChanged: %s"), *GetNameSafe(NewPlayerController));

	// 이전 레벨의 위젯은 레벨과 함께 사라짐 -> 기록만 초기화
	CurrentScreen = EDDScreen::None;
	CurrentScreenWidget = nullptr;
	PopupStack.Empty();

	if (!NewPlayerController)
	{
		return;	// 
	}
	BindGameData();
	RefreshScreen();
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

void UDDUISubsystem::ShowEquipmentSelect(bool bIsChangeMode)
{
}

void UDDUISubsystem::CloseEquipmentSelect()
{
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
	UDDGameInstance* GameInstance = GetDDGameInstance();
	if (!GameInstance)
	{
		ShowNotice(LOCTEXT("NoGameInstance", "세션을 시작할 수 없어요. 게임 인스턴스 설정을 확인해 주세요"));
		return;
	}

	ShowConnectingScreen();
	GameInstance->RequestCreateSession(RoomName);
}

void UDDUISubsystem::CancelConnecting()
{
	if (UDDGameInstance* GameInstance = GetDDGameInstance())
	{
		GameInstance->CancelPendingRequest();
	}
	RefreshScreen();
}

void UDDUISubsystem::StartJoinSession(const FBlueprintSessionResult& SessionResult)
{
	UDDGameInstance* GameInstance = GetDDGameInstance();
	if (!GameInstance)
	{
		ShowNotice(LOCTEXT("NoGameInstance", "세션을 시작할 수 없어요. 게임 인스턴스 설정을 확인해 주세요"));
		return;
	}

	CloseAllPopups();   // 세션 목록 팝업 닫기
	ShowConnectingScreen();
	GameInstance->RequestJoinSession(SessionResult);
}

void UDDUISubsystem::BindGameData()
{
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

	if (const UDDGameInstance* GameInstance = GetDDGameInstance())
	{
		if (CurrentLevelName == GameInstance->LobbyLevelName.ToString())
		{
			return EDDScreen::Lobby;
		}
	}

	// 3. 임시: 메인, 로비가 아니면 게임 화면 (TODO: 게임 단계 · 내 탈락 여부로 결정)
	return EDDScreen::InGame;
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
		return;   // BP가 로비 레벨을 엶 → PlayerControllerChanged에서 화면 결정
	}

	RefreshScreen();   // 메인 화면으로
	ShowNotice(LOCTEXT("CreateSessionFailed", "방을 만들지 못했어요. 다시 시도해 주세요"));
}

UDDGameInstance* UDDUISubsystem::GetDDGameInstance() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer ? Cast<UDDGameInstance>(LocalPlayer->GetGameInstance()) : nullptr;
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

	const bool bIsGameScreen = (CurrentScreen == EDDScreen::InGame || CurrentScreen == EDDScreen::Spectate);
	const bool bUseGameInput = PopupStack.IsEmpty() && bIsGameScreen;

	// 팝업이 하나라도 있으면 무조건 UI 입력모드
	if (bUseGameInput)
	{
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->SetShowMouseCursor(false);
	}
	else
	{
		FInputModeUIOnly InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerController->SetInputMode(InputMode);
		PlayerController->SetShowMouseCursor(true);
	}
}

APlayerController* UDDUISubsystem::GetOwningPlayerController() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer ? LocalPlayer->GetPlayerController(LocalPlayer->GetWorld()) : nullptr;
}

#if !UE_BUILD_SHIPPING
void UDDUISubsystem::DebugForceScreen(EDDScreen NewScreen)
{
	ShowScreen(NewScreen);
}
#endif