// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// UHT include
#include "DDQuitLobbySubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnLobbyLeaveCompleted,
	bool,
	bSuccess
);

UCLASS()
class DONTDROP_API UDDQuitLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	// Methtods
public:

	// Leave Lobby
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session")
	bool LeaveSession(APlayerController* Player);

	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session")
	FOnLobbyLeaveCompleted OnLobbyLeaveCompleted;

protected:

	// Leave Callback Methods
	//
	// Success
	UFUNCTION()
	void OnLeaveSessionSuccess();
	//
	// Failure
	UFUNCTION()
	void OnLeaveSessionFailure();

	// Properties
public:

protected:

	// Leave Proxy
	UPROPERTY()
	TObjectPtr<UObject> LeaveSessionProxy;

};
