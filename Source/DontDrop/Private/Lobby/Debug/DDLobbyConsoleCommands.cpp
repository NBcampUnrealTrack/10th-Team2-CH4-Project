// 26/12/07 Copyright Jinho Song

#include "DDLobbyConsoleCommands.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Lobby/SubSystem/DDCloseLobbySubsystem.h"
#include "Lobby/SubSystem/DDHideLobbySubsystem.h"
#include "Lobby/SubSystem/DDLockLobbySubsystem.h"
#include "Lobby/SubSystem/DDFindLobbySubsystem.h"
#include "Lobby/SubSystem/DDInviteLobbySubsystem.h"
#include "Lobby/SubSystem/DDJoinLobbySubsystem.h"
#include "Lobby/SubSystem/DDMakeLobbySubsystem.h"
#include "Lobby/SubSystem/DDQuitLobbySubsystem.h"
#include "Lobby/SubSystem/DDLobbyHandoffSubsystem.h"
#include "Lobby/PlayerState/DDListenPlayerState.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyConsole, Log, All);

namespace
{
void Report(UWorld* World, const FString& Message, FColor Color)
{
	UE_LOG(LogDDLobbyConsole, Display, TEXT("[%s] %s"), *GetNameSafe(World), *Message);
#if !UE_BUILD_SHIPPING
	// Screen messages are shared between PIE windows, so identify the originating world.
	if (GEngine)
	{
		const FString Label = World ? World->GetOutermost()->GetName() : TEXT("No world");
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 8.f, Color,
			FString::Printf(TEXT("[DD.Lobby | %s] %s"), *Label, *Message));
	}
#endif
	UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	if (APlayerController* Player = Instance ? Instance->GetFirstLocalPlayerController(World) : nullptr)
	{
		Player->ClientMessage(Message);
	}
}

// Exclude the command handlers and their static registrations from Shipping.
#if !UE_BUILD_SHIPPING
// Bind before starting the request. Some online providers complete during Activate().
template <typename TSubsystem, typename TEvent, typename TStart>
void RunRequest(UWorld* World, const TCHAR* Name, TEvent TSubsystem::* EventMember, FName Callback, TStart Start)
{
	UGameInstance* Instance = World && World->IsGameWorld() ? World->GetGameInstance() : nullptr;
	APlayerController* Player = Instance ? Instance->GetFirstLocalPlayerController(World) : nullptr;
	auto* Subsystem = Instance ? Instance->GetSubsystem<TSubsystem>() : nullptr;
	auto* Receiver = Instance ? Instance->GetSubsystem<UDDLobbyConsoleCommands>() : nullptr;
	if (!IsValid(Player) || !Subsystem || !Receiver)
	{
		Report(World, FString::Printf(TEXT("%s requires a running game with a local player."), Name), FColor::Red);
		return;
	}

	auto& Event = Subsystem->*EventMember;
	FScriptDelegate Listener;
	Listener.BindUFunction(Receiver, Callback);
	if (Event.Contains(Listener))
	{
		Report(World, FString::Printf(TEXT("%s already pending."), Name), FColor::Yellow);
		return;
	}

	Event.AddUnique(Listener);
	if (!Start(Subsystem, Player))
	{
		Event.Remove(Listener);
		Report(World, FString::Printf(TEXT("%s request rejected."), Name), FColor::Red);
	}
	else if (Event.Contains(Listener))
	{
		Report(World, FString::Printf(TEXT("%s request accepted. Waiting for completion."), Name), FColor::Cyan);
	}
}

// Console arguments are decimal integers. Reject overflow before converting to int32.
bool ReadNumber(const TArray<FString>& Args, int32 Min, int32 Max, int32& Value)
{
	if (Args.Num() != 1 || Args[0].IsEmpty())
	{
		return false;
	}
	int64 Parsed = 0;
	for (const TCHAR Digit : Args[0])
	{
		if (Digit < TEXT('0') || Digit > TEXT('9'))
		{
			return false;
		}
		Parsed = Parsed * 10 + (Digit - TEXT('0'));
		if (Parsed > Max)
		{
			return false;
		}
	}
	Value = static_cast<int32>(Parsed);
	return Value >= Min;
}

void Create(const TArray<FString>& Args, UWorld* World)
{
	int32 MaxPlayers = 6;
	if (!Args.IsEmpty() && !ReadNumber(Args, 2, 6, MaxPlayers))
	{
		Report(World, TEXT("Usage: DD.Lobby.Create [2-6] (default 6)"), FColor::Yellow);
		return;
	}
	RunRequest(World, TEXT("Create"), &UDDMakeLobbySubsystem::OnLobbyCreateCompleted,
			   GET_FUNCTION_NAME_CHECKED(UDDLobbyConsoleCommands, OnCreate),
			   [MaxPlayers](UDDMakeLobbySubsystem* Make, APlayerController* Player)
			   {
				   Make->GetGameInstance()->GetSubsystem<UDDLobbyHandoffSubsystem>()->ResetMatchSetup();
				   return Make->MakeLobby(Player, MaxPlayers);
			   });
}

void Find(const TArray<FString>& Args, UWorld* World)
{
	if (!Args.IsEmpty())
	{
		Report(World, TEXT("Usage: DD.Lobby.Find"), FColor::Yellow);
		return;
	}
	RunRequest(World, TEXT("Find"), &UDDFindLobbySubsystem::OnLobbySearchCompleted,
			   GET_FUNCTION_NAME_CHECKED(UDDLobbyConsoleCommands, OnFind),
			   [](UDDFindLobbySubsystem* Search, APlayerController* Player)
			   { return Search->FindAllSessions(Player); });
}

void Join(const TArray<FString>& Args, UWorld* World)
{
	int32 Index = 0;
	if (!ReadNumber(Args, 0, MAX_int32, Index))
	{
		Report(World, TEXT("Usage: DD.Lobby.Join <result index>"), FColor::Yellow);
		return;
	}

	UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	auto* Receiver = Instance ? Instance->GetSubsystem<UDDLobbyConsoleCommands>() : nullptr;
	auto* Search = Instance ? Instance->GetSubsystem<UDDFindLobbySubsystem>() : nullptr;
	if (Search && Receiver && Search->OnLobbySearchCompleted.IsAlreadyBound(Receiver, &UDDLobbyConsoleCommands::OnFind))
	{
		Report(World, TEXT("Wait for DD.Lobby.Find to finish before joining."), FColor::Yellow);
		return;
	}

	RunRequest(World, TEXT("Join"), &UDDJoinLobbySubsystem::OnLobbyJoinCompleted,
			   GET_FUNCTION_NAME_CHECKED(UDDLobbyConsoleCommands, OnJoin),
			   [Index](UDDJoinLobbySubsystem* Lobby, APlayerController* Player)
			   { return Lobby->JoinSession(Player, Index); });
}

void Leave(const TArray<FString>& Args, UWorld* World)
{
	if (!Args.IsEmpty())
	{
		Report(World, TEXT("Usage: DD.Lobby.Leave"), FColor::Yellow);
		return;
	}
	RunRequest(World, TEXT("Leave"), &UDDQuitLobbySubsystem::OnLobbyLeaveCompleted,
			   GET_FUNCTION_NAME_CHECKED(UDDLobbyConsoleCommands, OnLeave),
			   [](UDDQuitLobbySubsystem* Lobby, APlayerController* Player)
			   { return Lobby->LeaveSession(Player); });
}

void Close(const TArray<FString>& Args, UWorld* World)
{
	if (!Args.IsEmpty())
	{
		Report(World, TEXT("Usage: DD.Lobby.Close"), FColor::Yellow);
		return;
	}
	RunRequest(World, TEXT("Close"), &UDDCloseLobbySubsystem::OnLobbyCloseCompleted,
			   GET_FUNCTION_NAME_CHECKED(UDDLobbyConsoleCommands, OnClose),
			   [](UDDCloseLobbySubsystem* Lobby, APlayerController* Player)
			   { return Lobby->CloseSession(Player); });
}

void SetHidden(const TArray<FString>& Args, UWorld* World, bool bHide)
{
	const TCHAR* Name = bHide ? TEXT("Hide") : TEXT("Show");
	if (!Args.IsEmpty())
	{
		Report(World, FString::Printf(TEXT("Usage: DD.Lobby.%s"), Name), FColor::Yellow);
		return;
	}
	RunRequest(World, Name, &UDDHideLobbySubsystem::OnLobbyHideCompleted,
			   GET_FUNCTION_NAME_CHECKED(UDDLobbyConsoleCommands, OnHide),
			   [bHide](UDDHideLobbySubsystem* Lobby, APlayerController* Player)
			   { return bHide ? Lobby->HideSession(Player) : Lobby->ShowSession(Player); });
}

void SetLocked(const TArray<FString>& Args, UWorld* World, bool bLock)
{
	const TCHAR* Name = bLock ? TEXT("Lock") : TEXT("Unlock");
	if (!Args.IsEmpty())
	{
		Report(World, FString::Printf(TEXT("Usage: DD.Lobby.%s"), Name), FColor::Yellow);
		return;
	}
	RunRequest(World, Name, &UDDLockLobbySubsystem::OnLobbyLockCompleted,
			   GET_FUNCTION_NAME_CHECKED(UDDLobbyConsoleCommands, OnLock),
			   [bLock](UDDLockLobbySubsystem* Lobby, APlayerController* Player)
			   { return bLock ? Lobby->LockSession(Player) : Lobby->UnlockSession(Player); });
}

void Hide(const TArray<FString>& Args, UWorld* World) { SetHidden(Args, World, true); }
void Show(const TArray<FString>& Args, UWorld* World) { SetHidden(Args, World, false); }
void Lock(const TArray<FString>& Args, UWorld* World) { SetLocked(Args, World, true); }
void Unlock(const TArray<FString>& Args, UWorld* World) { SetLocked(Args, World, false); }

// Lobby player commands. They work only when the level runs ADDListenGameMode.
ADDListenPlayerState* FindLocalListenPlayer(UWorld* World)
{
	UGameInstance* Instance = World && World->IsGameWorld() ? World->GetGameInstance() : nullptr;
	APlayerController* Player = Instance ? Instance->GetFirstLocalPlayerController(World) : nullptr;
	ADDListenPlayerState* LobbyPlayer = Player ? Player->GetPlayerState<ADDListenPlayerState>() : nullptr;
	if (!LobbyPlayer)
	{
		Report(World, TEXT("No lobby player. The level must use ADDListenGameMode."), FColor::Red);
		return nullptr;
	}

	// Report refusals once per player state.
	if (auto* Receiver = Instance->GetSubsystem<UDDLobbyConsoleCommands>(); Receiver && !LobbyPlayer->OnRequestRejected.IsBoundToObject(Receiver))
	{
		LobbyPlayer->OnRequestRejected.AddUObject(Receiver, &UDDLobbyConsoleCommands::OnLobbyRequestRejected);
	}
	return LobbyPlayer;
}

void SetLobbyMode(const TArray<FString>& Args, UWorld* World)
{
	const FString Mode = Args.Num() == 1 ? Args[0].ToLower() : FString();
	if (Mode != TEXT("solo") && Mode != TEXT("team"))
	{
		Report(World, TEXT("Usage: DD.Lobby.Mode solo|team"), FColor::Yellow);
		return;
	}
	if (ADDListenPlayerState* LobbyPlayer = FindLocalListenPlayer(World))
	{
		LobbyPlayer->ServerRequestMatchType(Mode == TEXT("team") ? EMatchType::Team : EMatchType::Solo);
		Report(World, FString::Printf(TEXT("Mode request sent: %s"), *Mode), FColor::Cyan);
	}
}

void SetLobbyTeam(const TArray<FString>& Args, UWorld* World)
{
	const FString TeamName = Args.Num() == 1 ? Args[0].ToLower() : FString();
	if (TeamName != TEXT("red") && TeamName != TEXT("blue"))
	{
		Report(World, TEXT("Usage: DD.Lobby.Team red|blue"), FColor::Yellow);
		return;
	}
	if (ADDListenPlayerState* LobbyPlayer = FindLocalListenPlayer(World))
	{
		LobbyPlayer->ServerRequestTeam(TeamName == TEXT("red") ? ETeam::Red : ETeam::Blue);
		Report(World, FString::Printf(TEXT("Team request sent: %s"), *TeamName), FColor::Cyan);
	}
}

void ToggleLobbyReady(const TArray<FString>& Args, UWorld* World)
{
	int32 Value = 0;
	if (!Args.IsEmpty() && !ReadNumber(Args, 0, 1, Value))
	{
		Report(World, TEXT("Usage: DD.Lobby.Ready [0|1] (toggle without argument)"), FColor::Yellow);
		return;
	}
	if (ADDListenPlayerState* LobbyPlayer = FindLocalListenPlayer(World))
	{
		const bool bReady = Args.IsEmpty() ? !LobbyPlayer->IsLobbyReady() : Value == 1;
		LobbyPlayer->ServerSetLobbyReady(bReady);
		Report(World, FString::Printf(TEXT("Ready request sent: %s"), bReady ? TEXT("ready") : TEXT("not ready")), FColor::Cyan);
	}
}

void Invite(const TArray<FString>& Args, UWorld* World)
{
	if (!Args.IsEmpty())
	{
		Report(World, TEXT("Usage: DD.Lobby.Invite"), FColor::Yellow);
		return;
	}
	UGameInstance* Instance = World && World->IsGameWorld() ? World->GetGameInstance() : nullptr;
	auto* Invitations = Instance ? Instance->GetSubsystem<UDDInviteLobbySubsystem>() : nullptr;
	const bool bOpened = Invitations && Invitations->ShowSteamInviteUI(Instance->GetFirstLocalPlayerController(World));
	Report(World, bOpened ? TEXT("Steam invite overlay requested.") : TEXT("Cannot open Steam invite overlay. Check Steam and the active lobby."),
		bOpened ? FColor::Green : FColor::Red);
}

FAutoConsoleCommandWithWorldAndArgs ModeCommand(TEXT("DD.Lobby.Mode"), TEXT("Host: switch the lobby to solo or team."),
												FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetLobbyMode), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs TeamCommand(TEXT("DD.Lobby.Team"), TEXT("Team mode: move to red or blue (not while ready)."),
												FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetLobbyTeam), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs ReadyCommand(TEXT("DD.Lobby.Ready"), TEXT("Toggle or set the lobby ready state."),
												 FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ToggleLobbyReady), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs InviteCommand(TEXT("DD.Lobby.Invite"), TEXT("Open the Steam invite overlay for the active lobby."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Invite), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs CreateCommand(TEXT("DD.Lobby.Create"), TEXT("Create a lobby. Optional capacity: 2-6."),
												  FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Create), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs FindCommand(TEXT("DD.Lobby.Find"), TEXT("List public and friend sessions with join indices."),
												FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Find), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs JoinCommand(TEXT("DD.Lobby.Join"), TEXT("Join a session by its search result index."),
												FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Join), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs LeaveCommand(TEXT("DD.Lobby.Leave"), TEXT("Guest: leave the lobby and return to the main menu."),
												 FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Leave), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs CloseCommand(TEXT("DD.Lobby.Close"), TEXT("Host: close the lobby and return everyone to the main menu."),
												 FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Close), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs HideCommand(TEXT("DD.Lobby.Hide"), TEXT("Host: hide the lobby from public search. Invites and friends can still join."),
												FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hide), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs ShowCommand(TEXT("DD.Lobby.Show"), TEXT("Host: list the lobby in public search again."),
												FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Show), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs LockCommand(TEXT("DD.Lobby.Lock"), TEXT("Host: block every new join."),
												FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Lock), ECVF_Cheat);
FAutoConsoleCommandWithWorldAndArgs UnlockCommand(TEXT("DD.Lobby.Unlock"), TEXT("Host: allow new joins again."),
												  FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Unlock), ECVF_Cheat);
#endif
} // namespace

// Completion Callbacks
bool UDDLobbyConsoleCommands::ShouldCreateSubsystem(UObject* Outer) const
{
	return !UE_BUILD_SHIPPING && Super::ShouldCreateSubsystem(Outer);
}

void UDDLobbyConsoleCommands::OnCreate(bool bSuccess)
{
	GetGameInstance()->GetSubsystem<UDDMakeLobbySubsystem>()->OnLobbyCreateCompleted.RemoveAll(this);
	Report(GetWorld(), bSuccess ? TEXT("Create succeeded.") : TEXT("Create failed."), bSuccess ? FColor::Green : FColor::Red);
}

void UDDLobbyConsoleCommands::OnFind(bool bSuccess, const TArray<FBlueprintSessionResult>& Results)
{
	GetGameInstance()->GetSubsystem<UDDFindLobbySubsystem>()->OnLobbySearchCompleted.RemoveAll(this);
	Report(GetWorld(), FString::Printf(TEXT("Find %s. Results: %d"), bSuccess ? TEXT("succeeded") : TEXT("failed or incomplete"), Results.Num()), bSuccess ? FColor::Green : FColor::Red);
	for (int32 Index = 0; Index < Results.Num(); ++Index)
	{
		const auto& Result = Results[Index].OnlineResult;
		Report(GetWorld(), FString::Printf(TEXT("[%d] %s (session %s)"), Index, *Result.Session.OwningUserName, *Result.GetSessionIdStr()), FColor::Cyan);
	}
}

void UDDLobbyConsoleCommands::OnJoin(bool bSuccess)
{
	GetGameInstance()->GetSubsystem<UDDJoinLobbySubsystem>()->OnLobbyJoinCompleted.RemoveAll(this);
	Report(GetWorld(), bSuccess ? TEXT("Join succeeded.") : TEXT("Join failed."), bSuccess ? FColor::Green : FColor::Red);
}

void UDDLobbyConsoleCommands::OnLeave(bool bSuccess)
{
	GetGameInstance()->GetSubsystem<UDDQuitLobbySubsystem>()->OnLobbyLeaveCompleted.RemoveAll(this);
	Report(GetWorld(), bSuccess ? TEXT("Leave succeeded.") : TEXT("Leave failed."), bSuccess ? FColor::Green : FColor::Red);
}

void UDDLobbyConsoleCommands::OnClose(bool bSuccess)
{
	GetGameInstance()->GetSubsystem<UDDCloseLobbySubsystem>()->OnLobbyCloseCompleted.RemoveAll(this);
	Report(GetWorld(), bSuccess ? TEXT("Close succeeded.") : TEXT("Close failed."), bSuccess ? FColor::Green : FColor::Red);
}

void UDDLobbyConsoleCommands::OnHide(bool bSuccess, bool bHidden)
{
	GetGameInstance()->GetSubsystem<UDDHideLobbySubsystem>()->OnLobbyHideCompleted.RemoveAll(this);
	Report(GetWorld(), FString::Printf(TEXT("Visibility update %s. Lobby is %s."), bSuccess ? TEXT("succeeded") : TEXT("failed"),
		bHidden ? TEXT("hidden from search") : TEXT("listed in search")), bSuccess ? FColor::Green : FColor::Red);
}

void UDDLobbyConsoleCommands::OnLock(bool bSuccess, bool bLocked)
{
	GetGameInstance()->GetSubsystem<UDDLockLobbySubsystem>()->OnLobbyLockCompleted.RemoveAll(this);
	Report(GetWorld(), FString::Printf(TEXT("Lock update %s. Lobby is %s."), bSuccess ? TEXT("succeeded") : TEXT("failed"),
		bLocked ? TEXT("locked") : TEXT("unlocked")), bSuccess ? FColor::Green : FColor::Red);
}

void UDDLobbyConsoleCommands::OnLobbyRequestRejected(EDDLobbyRejectReason Reason)
{
	Report(GetWorld(), FString::Printf(TEXT("Lobby request rejected: %s"), *UEnum::GetDisplayValueAsText(Reason).ToString()), FColor::Red);
}
