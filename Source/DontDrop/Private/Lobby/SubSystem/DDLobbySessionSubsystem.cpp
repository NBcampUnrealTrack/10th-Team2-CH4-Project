// 26/12/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDLobbySessionSubsystem.h"

// Subsystem include
#include "Lobby/SubSystem/DDCloseLobbySubsystem.h"
#include "Lobby/SubSystem/DDFindLobbySubsystem.h"
#include "Lobby/SubSystem/DDJoinLobbySubsystem.h"
#include "Lobby/SubSystem/DDMakeLobbySubsystem.h"
#include "Lobby/SubSystem/DDLobbyHandoffSubsystem.h"
#include "Lobby/SubSystem/DDQuitLobbySubsystem.h"

// Settings include
#include "Lobby/Settings/DDLobbySettings.h"

// Fallback include (bUseLobbySessions = false). Remove with the System GameInstance.
#include "System/DDGameInstance.h"

// Engine include
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbySession, Log, All);

// Subsystem Methods
//
// Initialize
void UDDLobbySessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UDDMakeLobbySubsystem>();
	Collection.InitializeDependency<UDDFindLobbySubsystem>();
	Collection.InitializeDependency<UDDJoinLobbySubsystem>();
	Collection.InitializeDependency<UDDQuitLobbySubsystem>();
	Collection.InitializeDependency<UDDCloseLobbySubsystem>();

	UGameInstance* Instance = GetGameInstance();
	Instance->GetSubsystem<UDDMakeLobbySubsystem>()->OnLobbyCreateCompleted.AddDynamic(this, &ThisClass::HandleCreateCompleted);
	Instance->GetSubsystem<UDDFindLobbySubsystem>()->OnLobbySearchCompleted.AddDynamic(this, &ThisClass::HandleFindCompleted);
	Instance->GetSubsystem<UDDJoinLobbySubsystem>()->OnLobbyJoinCompleted.AddDynamic(this, &ThisClass::HandleJoinCompleted);

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &ThisClass::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ThisClass::HandleTravelFailure);
	}

	// Relay the System GameInstance results, so the UI listens here in both modes.
	if (UDDGameInstance* SystemInstance = Cast<UDDGameInstance>(Instance))
	{
		SystemCreateHandle = SystemInstance->OnCreateSessionComplete.AddWeakLambda(this, [this](bool bSuccess) { OnCreateSessionComplete.Broadcast(bSuccess); });
		SystemFindHandle = SystemInstance->OnFindSessionsComplete.AddWeakLambda(this,
			[this](bool bSuccess, const TArray<FBlueprintSessionResult>& Results) { OnFindSessionsComplete.Broadcast(bSuccess, Results); });
		SystemJoinHandle = SystemInstance->OnJoinSessionComplete.AddWeakLambda(this, [this](bool bSuccess) { OnJoinSessionComplete.Broadcast(bSuccess); });
	}
}
//
// Deinitialize
void UDDLobbySessionSubsystem::Deinitialize()
{
	if (UDDGameInstance* SystemInstance = Cast<UDDGameInstance>(GetGameInstance()))
	{
		SystemInstance->OnCreateSessionComplete.Remove(SystemCreateHandle);
		SystemInstance->OnFindSessionsComplete.Remove(SystemFindHandle);
		SystemInstance->OnJoinSessionComplete.Remove(SystemJoinHandle);
	}
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	Super::Deinitialize();
}

// Request Methods
//
// Create
bool UDDLobbySessionSubsystem::RequestCreateSession(const FString& RoomName)
{
	// A new lobby does not inherit the previous lobby's mode or teams.
	GetGameInstance()->GetSubsystem<UDDLobbyHandoffSubsystem>()->ResetMatchSetup();
	if (UDDGameInstance* SystemInstance = GetSystemGameInstance())
	{
		SystemInstance->RequestCreateSession(RoomName);
		return true;
	}

	APlayerController* Player = GetLocalPlayerController();
	UGameInstance* Instance = GetGameInstance();
	if (!Player || bCreatePending || Instance->GetSubsystem<UDDCloseLobbySubsystem>()->IsHostingSession())
	{
		OnCreateSessionComplete.Broadcast(false);
		return false;
	}

	bRequestCancelled = false;
	bCreatePending = true;

	// The level opens in HandleCreateCompleted, after the cancel check.
	if (!Instance->GetSubsystem<UDDMakeLobbySubsystem>()->MakeLobby(Player, UDDLobbySettings::Get().MaxPlayers, RoomName, false))
	{
		bCreatePending = false;
		OnCreateSessionComplete.Broadcast(false);
		return false;
	}
	return true;
}
//
// Find
bool UDDLobbySessionSubsystem::RequestFindSessions()
{
	if (UDDGameInstance* SystemInstance = GetSystemGameInstance())
	{
		SystemInstance->RequestFindSessions();
		return true;
	}

	APlayerController* Player = GetLocalPlayerController();
	if (!Player || bFindPending)
	{
		OnFindSessionsComplete.Broadcast(false, TArray<FBlueprintSessionResult>());
		return false;
	}

	bRequestCancelled = false;
	bFindPending = true;
	if (!GetGameInstance()->GetSubsystem<UDDFindLobbySubsystem>()->FindAllSessions(Player))
	{
		bFindPending = false;
		OnFindSessionsComplete.Broadcast(false, TArray<FBlueprintSessionResult>());
		return false;
	}
	return true;
}
//
// Join
bool UDDLobbySessionSubsystem::RequestJoinSession(const FBlueprintSessionResult& SessionResult)
{
	GetGameInstance()->GetSubsystem<UDDLobbyHandoffSubsystem>()->ResetMatchSetup();
	if (UDDGameInstance* SystemInstance = GetSystemGameInstance())
	{
		SystemInstance->RequestJoinSession(SessionResult);
		return true;
	}

	APlayerController* Player = GetLocalPlayerController();
	if (!Player || bJoinPending)
	{
		OnJoinSessionComplete.Broadcast(false);
		return false;
	}

	bRequestCancelled = false;
	bJoinPending = true;
	if (!GetGameInstance()->GetSubsystem<UDDJoinLobbySubsystem>()->JoinSessionResult(Player, SessionResult))
	{
		bJoinPending = false;
		OnJoinSessionComplete.Broadcast(false);
		return false;
	}
	return true;
}
//
// Leave
bool UDDLobbySessionSubsystem::RequestLeaveSession()
{
	// Results of a create or join still in flight are ignored from here on.
	bRequestCancelled = true;
	if (UDDGameInstance* SystemInstance = GetSystemGameInstance())
	{
		SystemInstance->RequestLeaveSession();
		return true;
	}

	APlayerController* Player = GetLocalPlayerController();
	UGameInstance* Instance = GetGameInstance();
	UDDCloseLobbySubsystem* Close = Instance->GetSubsystem<UDDCloseLobbySubsystem>();
	if (Player && Close->IsHostingSession() && Close->CloseSession(Player, true))
	{
		return true;
	}
	if (Player && Instance->GetSubsystem<UDDQuitLobbySubsystem>()->LeaveSession(Player, true))
	{
		return true;
	}

	// No session to release (e.g. offline test): just go back to the main menu.
	const FString MainMenu = UDDLobbySettings::Get().GetMainMenuLevelPackage();
	if (UWorld* World = GetWorld(); World && !MainMenu.IsEmpty())
	{
		UE_LOG(LogDDLobbySession, Display, TEXT("No session to leave. Opening %s."), *MainMenu);
		UGameplayStatics::OpenLevel(World, FName(*MainMenu));
		return true;
	}
	return false;
}
//
// Cancel
void UDDLobbySessionSubsystem::CancelPendingRequest()
{
	bRequestCancelled = true;
	if (UDDGameInstance* SystemInstance = GetSystemGameInstance())
	{
		SystemInstance->CancelPendingRequest();
	}
}

// Subsystem Callbacks
//
// Create Completed
void UDDLobbySessionSubsystem::HandleCreateCompleted(bool bSuccess)
{
	if (!bCreatePending)
	{
		return;
	}
	bCreatePending = false;

	// Cancelled while Steam was creating the lobby: release it and stay on the menu.
	if (bRequestCancelled)
	{
		UE_LOG(LogDDLobbySession, Display, TEXT("Create finished after cancel. Closing the lobby."));
		if (APlayerController* Player = GetLocalPlayerController(); bSuccess && Player)
		{
			GetGameInstance()->GetSubsystem<UDDCloseLobbySubsystem>()->CloseSession(Player, false);
		}
		return;
	}

	if (bSuccess && !GetGameInstance()->GetSubsystem<UDDMakeLobbySubsystem>()->OpenListenLevel())
	{
		bSuccess = false;
	}
	OnCreateSessionComplete.Broadcast(bSuccess);
}
//
// Find Completed
void UDDLobbySessionSubsystem::HandleFindCompleted(bool bSuccess, const TArray<FBlueprintSessionResult>& Results)
{
	if (!bFindPending)
	{
		return;
	}
	bFindPending = false;
	if (bRequestCancelled)
	{
		return;
	}

	// A friend's public lobby is found by both searches. Keep the first.
	TArray<FBlueprintSessionResult> Unique;
	TSet<FString> SeenIds;
	for (const FBlueprintSessionResult& Result : Results)
	{
		bool bAlreadySeen = false;
		SeenIds.Add(Result.OnlineResult.GetSessionIdStr(), &bAlreadySeen);
		if (!bAlreadySeen)
		{
			Unique.Add(Result);
		}
	}

	// A partial search (e.g. friend list failed) still shows what was found.
	OnFindSessionsComplete.Broadcast(bSuccess || !Unique.IsEmpty(), Unique);
}
//
// Join Completed
void UDDLobbySessionSubsystem::HandleJoinCompleted(bool bSuccess)
{
	if (!bJoinPending)
	{
		return;
	}
	bJoinPending = false;
	if (bRequestCancelled)
	{
		return;
	}
	OnJoinSessionComplete.Broadcast(bSuccess);
}

// Engine Callbacks
//
// Network Failure
void UDDLobbySessionSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (!IsOwnWorld(World))
	{
		return;
	}

	EFailConnect Reason = EFailConnect::FailConnect;
	if (ErrorString.Contains(DDLobbyError::Full))
	{
		Reason = EFailConnect::FullPlayer;
	}
	else if (ErrorString.Contains(DDLobbyError::MatchStarted))
	{
		Reason = EFailConnect::MatchStarted;
	}
	else if (ErrorString.Contains(TEXT("locked")))
	{
		Reason = EFailConnect::LockedLobby;
	}
	else if (FailureType == ENetworkFailure::ConnectionTimeout)
	{
		Reason = EFailConnect::TimeOut;
	}
	else if (FailureType == ENetworkFailure::ConnectionLost || FailureType == ENetworkFailure::NetDriverListenFailure)
	{
		Reason = EFailConnect::LostConnect;
	}

	UE_LOG(LogDDLobbySession, Warning, TEXT("Network failure %s (%s) -> %s"), ENetworkFailure::ToString(FailureType), *ErrorString,
		*UEnum::GetValueAsString(Reason));
	OnConnectFailed.Broadcast(Reason);
}
//
// Travel Failure
void UDDLobbySessionSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (World && !IsOwnWorld(World))
	{
		return;
	}

	const EFailConnect Reason = FailureType == ETravelFailure::NoLevel ? EFailConnect::InvalidSession : EFailConnect::FailConnect;
	UE_LOG(LogDDLobbySession, Warning, TEXT("Travel failure %s (%s) -> %s"), ETravelFailure::ToString(FailureType), *ErrorString,
		*UEnum::GetValueAsString(Reason));
	OnConnectFailed.Broadcast(Reason);
}

// Helpers
//
// System GameInstance when the fallback is on
UDDGameInstance* UDDLobbySessionSubsystem::GetSystemGameInstance() const
{
	return UDDLobbySettings::Get().bUseLobbySessions ? nullptr : Cast<UDDGameInstance>(GetGameInstance());
}
//
// Local Player Controller
APlayerController* UDDLobbySessionSubsystem::GetLocalPlayerController() const
{
	UGameInstance* Instance = GetGameInstance();
	APlayerController* Player = Instance ? Instance->GetFirstLocalPlayerController(GetWorld()) : nullptr;
	return IsValid(Player) && Player->IsLocalController() ? Player : nullptr;
}
//
// PIE runs several game instances in one process. Engine events carry the world they belong to.
bool UDDLobbySessionSubsystem::IsOwnWorld(const UWorld* World) const
{
	return World && World->GetGameInstance() == GetGameInstance();
}
