// 26/11/13 Copyright Jinho Song

#pragma once

 // Core include
#include "CoreMinimal.h"

 // Base include
#include "Subsystems/GameInstanceSubsystem.h"

 // UHT include
#include "DDJoinLobbySubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnLobbyJoinCompleted,
	bool,
	bSuccess
);

UCLASS()
class DONTDROP_API UDDJoinLobbySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
	// Methtods
public:

	// Join Lobby
	UFUNCTION(BlueprintCallable, Category = "Lobby|Session")
	bool JoinFoundSession(APlayerController* Player, int32 SessionIndex);

	UPROPERTY(BlueprintAssignable, Category = "Lobby|Session")
	FOnLobbyJoinCompleted OnLobbyJoinCompleted;

protected:

	// Join Callback Methods
	//
	// Success
	UFUNCTION()
	void OnJoinSessionSuccess();
	//
	// Failure
	UFUNCTION()
	void OnJoinSessionFailure();

	// Properties
public:

protected:

	// Join Proxy
	UPROPERTY()
	TObjectPtr<UObject> JoinSessionProxy;
};
