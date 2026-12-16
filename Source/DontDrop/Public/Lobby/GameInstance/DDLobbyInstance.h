// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "AdvancedFriendsGameInstance.h"

// UHT include
#include "DDLobbyInstance.generated.h"


// Future parent of BP_DDGameInstance. Lobby logic lives in GameInstanceSubsystems (Lobby/SubSystem),
// so it already runs under the System GameInstance; this class only takes over Steam invites (see DDInviteLobbySubsystem).
UCLASS()
class DONTDROP_API UDDLobbyInstance : public UAdvancedFriendsGameInstance
{
	GENERATED_BODY()

	// Methtods
public:
	// Life cycle Methtod
	virtual void Init() override;
	virtual void Shutdown() override;

protected:


	// Properties
public:

protected:

};
