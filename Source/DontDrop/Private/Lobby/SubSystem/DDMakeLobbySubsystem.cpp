// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDMakeLobbySubsystem.h"

// Controller include
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

// Level travel
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

// Session settings include
#include "AdvancedSessionsLibrary.h"
#include "BlueprintDataDefinitions.h"
#include "System/DDSessionKeys.h"

// Settings include
#include "Lobby/Settings/DDLobbySettings.h"

// BFL include
#include "Lobby/BlueprintFunctionLibrary/DDBFLGetProxy.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDLobbyMake, Log, All);

// Lobby Methods
//
// Make Lobby
bool UDDMakeLobbySubsystem::MakeLobby(APlayerController* Player, int32 MaxPlayers, const FString& RoomName, bool bOpenListenLevel)
{
	// PlayerController, duplicate request and capacity validation
	if (!IsValid(Player) || !Player->IsLocalController() || AdvancedSessionProxy || MaxPlayers < 2 || MaxPlayers > 6)
	{
		return false;
	}

	// Extra settings every DD lobby carries. The search filters on the first one.
	const UDDLobbySettings& Settings = UDDLobbySettings::Get();
	TArray<FSessionPropertyKeyPair> ExtraSettings;
	if (!Settings.SessionFilterKey.IsNone())
	{
		ExtraSettings.Add(UAdvancedSessionsLibrary::MakeLiteralSessionPropertyString(Settings.SessionFilterKey, Settings.SessionFilterValue));
	}
	if (!Settings.RoomNameKey.IsNone())
	{
		const FString Room = RoomName.IsEmpty() ? Player->PlayerState ? Player->PlayerState->GetPlayerName() : FString() : RoomName;
		ExtraSettings.Add(UAdvancedSessionsLibrary::MakeLiteralSessionPropertyString(Settings.RoomNameKey, DDSessionKeys::EncodeText(Room)));
	}
	ExtraSettings.Add(UAdvancedSessionsLibrary::MakeLiteralSessionPropertyInt(DDSessionKeys::PlayerCount, 1));

	bOpenAfterCreate = bOpenListenLevel;

	// Configure the lobby capacity and Steam join settings.
	return UDDBFLGetProxy::StartSessionProxy(
		TEXT("/Script/AdvancedSessions.CreateSessionCallbackProxyAdvanced"), TEXT("CreateAdvancedSession"), Player, this,
		GET_FUNCTION_NAME_CHECKED(UDDMakeLobbySubsystem, OnAdvancedSessionSuccess),
		GET_FUNCTION_NAME_CHECKED(UDDMakeLobbySubsystem, OnAdvancedSessionFailure), AdvancedSessionProxy,
		[MaxPlayers, &ExtraSettings](const FDDSessionProxyParams& Params)
		{
			return Params.SetStructArray(TEXT("ExtraSettings"), ExtraSettings) && Params.SetInt(TEXT("PublicConnections"), MaxPlayers) && Params.SetInt(TEXT("PrivateConnections"), 0) && Params.SetBool(TEXT("bUseLAN"), false) && Params.SetBool(TEXT("bAllowInvites"), true) && Params.SetBool(TEXT("bIsDedicatedServer"), false) && Params.SetBool(TEXT("bUseLobbiesIfAvailable"), true) && Params.SetBool(TEXT("bShouldAdvertise"), true) && Params.SetBool(TEXT("bStartAfterCreate"), true) && Params.SetBool(TEXT("bAllowJoinViaPresence"), true) && Params.SetBool(TEXT("bAllowJoinViaPresenceFriendsOnly"), false);
		});
}
//
// Open Listen Level
bool UDDMakeLobbySubsystem::OpenListenLevel()
{
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		UE_LOG(LogDDLobbyMake, Error, TEXT("Cannot open the listen level: game world is unavailable."));
		return false;
	}

	// Keep the full package path so maps with the same short name remain distinct.
	FString MapPackage = UDDLobbySettings::Get().GetLobbyLevelPackage();
	const FString CurrentPackage = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	if (MapPackage.IsEmpty())
	{
		MapPackage = CurrentPackage;
	}

	// Already listening on that level: reopening would drop the connected guests.
	if (World->GetNetMode() == NM_ListenServer && MapPackage == CurrentPackage)
	{
		return true;
	}
	FString Options = TEXT("listen");
	const FSoftClassPath& GameModeOverride = UDDLobbySettings::Get().ListenGameModeOverride;
	if (GameModeOverride.IsValid())
	{
		Options += FString::Printf(TEXT("?game=%s"), *GameModeOverride.ToString());
	}
	UE_LOG(LogDDLobbyMake, Display, TEXT("Opening listen level: %s?%s"), *MapPackage, *Options);
	UGameplayStatics::OpenLevel(World, FName(*MapPackage), true, Options);
	return true;
}

// Make Callback Methods
//
// Success Callback
void UDDMakeLobbySubsystem::OnAdvancedSessionSuccess()
{
	UE_LOG(LogDDLobbyMake, Display, TEXT("Advanced Session Creation Success"));

	AdvancedSessionProxy = nullptr;
	const bool bOpen = bOpenAfterCreate;
	bOpenAfterCreate = true;

	if (bOpen && !OpenListenLevel())
	{
		OnLobbyCreateCompleted.Broadcast(false);
		return;
	}
	OnLobbyCreateCompleted.Broadcast(true);
}

//
// Failure Callback
void UDDMakeLobbySubsystem::OnAdvancedSessionFailure()
{
	UE_LOG(LogDDLobbyMake, Error, TEXT("Advanced Session Creation Failed"));

	AdvancedSessionProxy = nullptr;
	bOpenAfterCreate = true;
	OnLobbyCreateCompleted.Broadcast(false);
}
