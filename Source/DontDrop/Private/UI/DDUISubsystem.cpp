#include "UI/DDUISubsystem.h"
#include "UI/DDUISettings.h"
#include "UI/DDBaseWidget.h"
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
	UE_LOG(LogTemp, Log, TEXT("[UISubsystem::PlyaerControllerChanged] PlyaerControllerChanged: %s"), *GetNameSafe(NewPlayerController));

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

}

void UDDUISubsystem::ShowEquipmentSelect(bool bIsChangeMode)
{
}

void UDDUISubsystem::CloseEquipmentSelect()
{
}

void UDDUISubsystem::ShowPopup(EDDPopup PopupType)
{
}

void UDDUISubsystem::CloseTopPopup()
{
}

void UDDUISubsystem::ShowNotice(const FText& Message)
{
}

void UDDUISubsystem::DebufForceScreen(EDDScreen NewScreen)
{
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
	UE_LOG(LogTemp, Log, TEXT("[UI::ShowScreen] ShowScreen: %s"), *UEnum::GetValueAsString(NewScreen));
	CurrentScreen = NewScreen;
}

UDDBaseWidget* UDDUISubsystem::CreateWidgetFromSettings(TSoftClassPtr<UDDBaseWidget> WidgetClass, int32 ZOrder)
{
	return nullptr;
}
