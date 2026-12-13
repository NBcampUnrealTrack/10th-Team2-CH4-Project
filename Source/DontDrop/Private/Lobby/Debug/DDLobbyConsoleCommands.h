// 26/12/07 Copyright Jinho Song

#pragma once

#include "BlueprintDataDefinitions.h"

#include "Subsystems/GameInstanceSubsystem.h"

#include "Lobby/Enums/DDLobbyEnums.h"

#include "DDLobbyConsoleCommands.generated.h"

// Each PIE game instance receives only its own console request callbacks.
UCLASS(Transient)
class UDDLobbyConsoleCommands : public UGameInstanceSubsystem
{
	GENERATED_BODY()

  public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION()
	void OnCreate(bool bSuccess);

	UFUNCTION()
	void OnFind(bool bSuccess, const TArray<FBlueprintSessionResult>& Results);

	UFUNCTION()
	void OnJoin(bool bSuccess);

	UFUNCTION()
	void OnLeave(bool bSuccess);

	UFUNCTION()
	void OnClose(bool bSuccess);

	UFUNCTION()
	void OnHide(bool bSuccess, bool bHidden);

	UFUNCTION()
	void OnLock(bool bSuccess, bool bLocked);

	// Server refused a Mode / Team request from this instance's lobby player.
	void OnLobbyRequestRejected(EDDLobbyRejectReason Reason);
};
