// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDMakeLobbySubsystem.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLobbyCreateCompleted, bool, bSuccess);

UCLASS()
class DONTDROP_API UDDMakeLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methtods
public:

	// Lobby Methods
	// 
	// Make Lobby
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	bool MakeLobby(APlayerController* Player, int32 MaxPlayers = 6);

	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session")
	FOnLobbyCreateCompleted OnLobbyCreateCompleted;

protected:

	// Make Callback Methods
	//
	// Success Callback
	UFUNCTION()
	void OnAdvancedSessionSuccess();
	//
	// Failure Callback
	UFUNCTION()
	void OnAdvancedSessionFailure();

	// Properties
public:

protected:

	// Advanced Sessions Proxy
	UPROPERTY()
	TObjectPtr<UObject> AdvancedSessionProxy;

};
