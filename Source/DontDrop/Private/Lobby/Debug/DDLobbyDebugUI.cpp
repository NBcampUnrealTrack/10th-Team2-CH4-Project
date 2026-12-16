// 26/12/10 Copyright Jinho Song

// Base include
#include "DDLobbyDebugUI.h"

// Engine include
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

// Online include
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"

// Slate include
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

// Lobby include
#include "Lobby/GameState/DDListenGameState.h"

// Subsystem include
#include "Lobby/SubSystem/DDCloseLobbySubsystem.h"
#include "Lobby/SubSystem/DDFindLobbySubsystem.h"
#include "Lobby/SubSystem/DDHideLobbySubsystem.h"
#include "Lobby/SubSystem/DDLockLobbySubsystem.h"

namespace
{
// Panel Helpers
//
// Command Button
TSharedRef<SWidget> MakeCommandButton(TWeakObjectPtr<const UDDLobbyDebugUI> Owner, const FString& Label, const FString& Command,
									  TFunction<void(const UDDLobbyDebugUI&, const FString&)> Run)
{
	return SNew(SBox)
		.Padding(2.f)
		[
			SNew(SButton)
			.Text(FText::FromString(Label))
			.ToolTipText(FText::FromString(Command))
			.OnClicked_Lambda([Owner, Command, Run]()
			{
				if (Owner.IsValid())
				{
					Run(*Owner, Command);
				}
				return FReply::Handled();
			})
		];
}
//
// Section Label
TSharedRef<SWidget> MakeLabel(const FString& Text)
{
	return SNew(SBox)
		.Padding(FMargin(2.f, 8.f, 2.f, 2.f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(Text))
			.ColorAndOpacity(FLinearColor(0.6f, 0.8f, 1.f))
		];
}

#if !UE_BUILD_SHIPPING
// Console Command
//
// Toggle Panel
void TogglePanel(const TArray<FString>& Args, UWorld* World)
{
	UGameInstance* Instance = World && World->IsGameWorld() ? World->GetGameInstance() : nullptr;
	if (UDDLobbyDebugUI* UI = Instance ? Instance->GetSubsystem<UDDLobbyDebugUI>() : nullptr)
	{
		UI->Toggle();
	}
}

FAutoConsoleCommandWithWorldAndArgs UICommand(TEXT("DD.Lobby.UI"), TEXT("Toggle the session test panel."),
											  FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&TogglePanel), ECVF_Cheat);
#endif
} // namespace

// Subsystem Methods
//
// Create Condition
bool UDDLobbyDebugUI::ShouldCreateSubsystem(UObject* Outer) const
{
	return !UE_BUILD_SHIPPING && Super::ShouldCreateSubsystem(Outer);
}
//
// Initialize
void UDDLobbyDebugUI::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDDFindLobbySubsystem>();
	GetGameInstance()->GetSubsystem<UDDFindLobbySubsystem>()->OnLobbySearchCompleted.AddDynamic(this, &ThisClass::OnFindCompleted);
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::OnPostLoadMap);
}
//
// Deinitialize
void UDDLobbyDebugUI::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	if (UDDFindLobbySubsystem* Find = GetGameInstance()->GetSubsystem<UDDFindLobbySubsystem>())
	{
		Find->OnLobbySearchCompleted.RemoveAll(this);
	}
	RemovePanel();
	Panel.Reset();
	ResultsBox.Reset();
	Super::Deinitialize();
}

// UI Methods
//
// Toggle Panel
void UDDLobbyDebugUI::Toggle()
{
	bOpen = !bOpen;
	if (bOpen)
	{
		AddPanel();
		ScheduleInputModeRetry();
	}
	else
	{
		RemovePanel();
		ApplyInputMode(false);
	}
}

// Panel Helper Methods
//
// Add To Viewport
void UDDLobbyDebugUI::AddPanel()
{
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (!Viewport)
	{
		return;
	}
	if (!Panel.IsValid())
	{
		Panel = BuildPanel();
		RebuildResults();
	}
	// Remove first so a map load that kept the widget does not add it twice.
	Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	Viewport->AddViewportWidgetContent(Panel.ToSharedRef(), 100);
}
//
// Remove From Viewport
void UDDLobbyDebugUI::RemovePanel()
{
	UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
	if (Viewport && Panel.IsValid())
	{
		Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
}
//
// Build Panel
TSharedRef<SWidget> UDDLobbyDebugUI::BuildPanel()
{
	const TWeakObjectPtr<const UDDLobbyDebugUI> Owner(this);
	const auto Run = [](const UDDLobbyDebugUI& UI, const FString& Command) { UI.RunCommand(Command); };
	const auto Button = [&Owner, &Run](const FString& Label, const FString& Command)
	{
		return MakeCommandButton(Owner, Label, Command, Run);
	};

	return SNew(SBox)
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Top)
		.Padding(16.f)
		.Visibility(EVisibility::SelfHitTestInvisible)
		[
			SNew(SBox)
			.WidthOverride(520.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
				.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.8f))
				.Padding(10.f)
				[
					SNew(SVerticalBox)

					// Title
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("DD Lobby Test")))
						]
						+ SHorizontalBox::Slot().AutoWidth()
						[
							Button(TEXT("Close Panel"), TEXT("DD.Lobby.UI"))
						]
					]

					// Status
					+ SVerticalBox::Slot().AutoHeight().Padding(2.f, 6.f)
					[
						SNew(STextBlock)
						.Text_Lambda([Owner]() { return Owner.IsValid() ? Owner->GetStatusText() : FText::GetEmpty(); })
						.ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.85f))
					]

					// Make / Find / Join
					+ SVerticalBox::Slot().AutoHeight()[MakeLabel(TEXT("Lobby"))]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Create 2"), TEXT("DD.Lobby.Create 2"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Create 4"), TEXT("DD.Lobby.Create 4"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Create 6"), TEXT("DD.Lobby.Create 6"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Find"), TEXT("DD.Lobby.Find"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Invite"), TEXT("DD.Lobby.Invite"))]
					]

					// Leave / Close
					+ SVerticalBox::Slot().AutoHeight()[MakeLabel(TEXT("Exit (guest: Leave / host: Close)"))]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Leave"), TEXT("DD.Lobby.Leave"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Close"), TEXT("DD.Lobby.Close"))]
					]

					// Hide / Lock
					+ SVerticalBox::Slot().AutoHeight()[MakeLabel(TEXT("Access (host only)"))]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Hide"), TEXT("DD.Lobby.Hide"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Show"), TEXT("DD.Lobby.Show"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Lock"), TEXT("DD.Lobby.Lock"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Unlock"), TEXT("DD.Lobby.Unlock"))]
					]

					// Lobby rules (ADDListenGameMode levels only)
					+ SVerticalBox::Slot().AutoHeight()[MakeLabel(TEXT("Lobby (mode: host only)"))]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Solo"), TEXT("DD.Lobby.Mode solo"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Team"), TEXT("DD.Lobby.Mode team"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Red"), TEXT("DD.Lobby.Team red"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Blue"), TEXT("DD.Lobby.Team blue"))]
						+ SHorizontalBox::Slot().AutoWidth()[Button(TEXT("Ready"), TEXT("DD.Lobby.Ready"))]
					]

					// Search Results
					+ SVerticalBox::Slot().AutoHeight()[MakeLabel(TEXT("Search results"))]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox)
						.MaxDesiredHeight(240.f)
						[
							SNew(SScrollBox)
							+ SScrollBox::Slot()
							[
								SAssignNew(ResultsBox, SVerticalBox)
							]
						]
					]
				]
			]
		];
}
//
// Rebuild Search Results
void UDDLobbyDebugUI::RebuildResults()
{
	if (!ResultsBox.IsValid())
	{
		return;
	}
	ResultsBox->ClearChildren();

	const TArray<FBlueprintSessionResult> Results = GetGameInstance()->GetSubsystem<UDDFindLobbySubsystem>()->GetSessions();
	if (Results.IsEmpty())
	{
		ResultsBox->AddSlot().AutoHeight().Padding(2.f)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("No results. Press Find.")))
		];
		return;
	}

	const TWeakObjectPtr<const UDDLobbyDebugUI> Owner(this);
	const auto Run = [](const UDDLobbyDebugUI& UI, const FString& Command) { UI.RunCommand(Command); };
	for (int32 Index = 0; Index < Results.Num(); ++Index)
	{
		const FOnlineSessionSearchResult& Result = Results[Index].OnlineResult;
		const int32 MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
		const int32 Players = MaxPlayers - Result.Session.NumOpenPublicConnections;
		ResultsBox->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				MakeCommandButton(Owner, FString::Printf(TEXT("Join %d"), Index), FString::Printf(TEXT("DD.Lobby.Join %d"), Index), Run)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(6.f, 0.f)
			[
				SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("%s  (%d/%d)  %dms"), *Result.Session.OwningUserName,
																		Players, MaxPlayers, Result.PingInMs)))
			]
		];
	}
}
//
// Status Text
FText UDDLobbyDebugUI::GetStatusText() const
{
	const UWorld* World = GetWorld();
	const UGameInstance* Instance = GetGameInstance();
	if (!World || !Instance)
	{
		return FText::GetEmpty();
	}

	const TCHAR* NetMode = TEXT("Standalone");
	switch (World->GetNetMode())
	{
	case NM_ListenServer:
		NetMode = TEXT("Listen Server");
		break;
	case NM_Client:
		NetMode = TEXT("Client");
		break;
	case NM_DedicatedServer:
		NetMode = TEXT("Dedicated Server");
		break;
	default:
		break;
	}

	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(World);
	const FNamedOnlineSession* Session = Sessions.IsValid() ? Sessions->GetNamedSession(NAME_GameSession) : nullptr;
	FString SessionText = TEXT("none");
	FString Role = TEXT("-");
	if (Session)
	{
		SessionText = FString::Printf(TEXT("%s (%s)"), *Session->GetSessionIdStr(), EOnlineSessionState::ToString(Session->SessionState));
		Role = Instance->GetSubsystem<UDDCloseLobbySubsystem>()->IsHostingSession() ? TEXT("Host") : TEXT("Guest");
	}
	else if (World->GetNetMode() == NM_ListenServer)
	{
		Role = TEXT("Host (no session)");
	}
	else if (World->GetNetMode() == NM_Client)
	{
		Role = TEXT("Guest (no session)");
	}

	const bool bHidden = Instance->GetSubsystem<UDDHideLobbySubsystem>()->IsSessionHidden();
	const bool bLocked = Instance->GetSubsystem<UDDLockLobbySubsystem>()->IsSessionLocked();
	FString LobbyText = TEXT("not in a lobby");
	if (const ADDListenGameState* Lobby = World->GetGameState<ADDListenGameState>())
	{
		const FLobbyData& Data = Lobby->GetLobbyData();
		LobbyText = FString::Printf(TEXT("%s / %s | Players %d/%d | Start: %s"),
									*UEnum::GetDisplayValueAsText(Data.MatchType).ToString(), *UEnum::GetDisplayValueAsText(Data.GameMode).ToString(),
									Data.CurPlayer, Data.MaxPlayer, *UEnum::GetDisplayValueAsText(Lobby->GetStartBlock()).ToString());
		for (const FServerPlayerData& Player : Lobby->GetServerPlayerList())
		{
			LobbyText += FString::Printf(TEXT("\n  %s%s | %s | %s | %s / %s"), Player.bIsHost ? TEXT("[Host] ") : TEXT(""),
										 *Player.PlayerName.ToString(), Player.IsOnReady ? TEXT("Ready") : TEXT("Not ready"),
										 *UEnum::GetDisplayValueAsText(Player.Team).ToString(), *Player.WeaponId.ToString(), *Player.ArmorId.ToString());
		}
	}
	return FText::FromString(FString::Printf(TEXT("Map: %s | Net mode: %s\nSession: %s\nRole: %s | Search: %s | Joins: %s\nLobby: %s"),
											 *World->GetMapName(), NetMode, *SessionText, *Role, bHidden ? TEXT("Hidden") : TEXT("Listed"),
											 bLocked ? TEXT("Locked") : TEXT("Open"), *LobbyText));
}
//
// Run Console Command
void UDDLobbyDebugUI::RunCommand(const FString& Command) const
{
	// Reuse the console commands so results, pending checks and on-screen messages stay identical.
	if (UWorld* World = GetWorld(); World && GEngine)
	{
		GEngine->Exec(World, *Command);
	}
}

// Input Helper Methods
//
// Apply Input Mode
bool UDDLobbyDebugUI::ApplyInputMode(bool bShowCursor) const
{
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController(GetWorld());
	if (!IsValid(Player))
	{
		return false;
	}
	if (bShowCursor)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Player->SetInputMode(Mode);
	}
	else
	{
		Player->SetInputMode(FInputModeGameOnly());
	}
	Player->SetShowMouseCursor(bShowCursor);
	return true;
}
//
// Retry Input Mode
void UDDLobbyDebugUI::ScheduleInputModeRetry()
{
	UWorld* World = GetWorld();
	if (!World || ApplyInputMode(true))
	{
		return;
	}

	// A joining client gets its PlayerController after the map loads, so try again for a few seconds.
	InputModeRetries = 0;
	World->GetTimerManager().SetTimer(InputModeRetryTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UWorld* CurrentWorld = GetWorld();
		if (!bOpen || !CurrentWorld || ApplyInputMode(true) || ++InputModeRetries >= 20)
		{
			if (CurrentWorld)
			{
				CurrentWorld->GetTimerManager().ClearTimer(InputModeRetryTimer);
			}
		}
	}), 0.25f, true);
}

// Callback Methods
//
// Map Loaded Callback
void UDDLobbyDebugUI::OnPostLoadMap(UWorld* LoadedWorld)
{
	// Loading a map removes every viewport widget, so put the panel back if it was open.
	if (bOpen && LoadedWorld && LoadedWorld->GetGameInstance() == GetGameInstance())
	{
		AddPanel();
		ScheduleInputModeRetry();
	}
}
//
// Find Complete Callback
void UDDLobbyDebugUI::OnFindCompleted(bool bSuccess, const TArray<FBlueprintSessionResult>& Results)
{
	RebuildResults();
}
