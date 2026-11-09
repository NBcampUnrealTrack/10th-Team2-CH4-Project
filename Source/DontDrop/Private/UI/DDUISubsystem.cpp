#include "UI/DDUISubsystem.h"
#include "UI/DDUISettings.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDNoticePopupWidget.h" 
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

void UDDUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UDDUISubsystem::Deinitialize()
{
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
	return EDDScreen::None;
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