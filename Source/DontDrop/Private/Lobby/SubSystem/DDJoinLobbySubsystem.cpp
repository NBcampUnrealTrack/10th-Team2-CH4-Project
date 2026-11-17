// 26/11/13 Copyright Jinho Song

 // Base include
#include "Lobby/SubSystem/DDJoinLobbySubsystem.h"

 // SubSystem include
#include "Lobby/SubSystem/DDFindLobbySubsystem.h"

 // Controller include
#include "GameFramework/PlayerController.h"

// Advanced Sessions include
#include "Kismet/BlueprintAsyncActionBase.h"

// UObject include
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"


bool UDDJoinLobbySubsystem::JoinFoundSession(
	APlayerController* Player,
	int32 SessionIndex)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Find subsystem validation
	UDDFindLobbySubsystem* FindSubsystem =
		GetGameInstance()->GetSubsystem<UDDFindLobbySubsystem>();

	if (!IsValid(FindSubsystem))
	{
		return false;
	}

	// Get session results
	const TArray<FBlueprintSessionResult> SessionList =
		FindSubsystem->GetSessions();

	// Session index validation
	if (!SessionList.IsValidIndex(SessionIndex))
	{
		return false;
	}

	// Check existing join request
	if (JoinSessionProxy)
	{
		return false;
	}

	// Find JoinSession proxy class
	UClass* ProxyClass = FindObject<UClass>(
		nullptr,
		TEXT("/Script/OnlineSubsystemUtils.JoinSessionCallbackProxy")
	);

	if (!ProxyClass)
	{
		return false;
	}

	// Find JoinSession function
	UFunction* JoinFunction = ProxyClass->FindFunctionByName(
		TEXT("JoinSession")
	);

	if (!JoinFunction)
	{
		return false;
	}

	// Prepare function parameters
	FStructOnScope Params(JoinFunction);

	FObjectProperty* WorldContextProperty =
		FindFProperty<FObjectProperty>(JoinFunction, TEXT("WorldContextObject"));

	FObjectProperty* PlayerControllerProperty =
		FindFProperty<FObjectProperty>(JoinFunction, TEXT("PlayerController"));

	FStructProperty* SearchResultProperty =
		FindFProperty<FStructProperty>(JoinFunction, TEXT("SearchResult"));

	if (!WorldContextProperty ||
		!PlayerControllerProperty ||
		!SearchResultProperty)
	{
		return false;
	}

	// Set function parameters
	WorldContextProperty->SetObjectPropertyValue_InContainer(
		Params.GetStructMemory(),
		Player->GetWorld()
	);

	PlayerControllerProperty->SetObjectPropertyValue_InContainer(
		Params.GetStructMemory(),
		Player
	);

	SearchResultProperty->CopyCompleteValue(
		SearchResultProperty->ContainerPtrToValuePtr<void>(Params.GetStructMemory()),
		&SessionList[SessionIndex]
	);

	// Create proxy
	UObject* ProxyCDO = ProxyClass->GetDefaultObject();

	ProxyCDO->ProcessEvent(
		JoinFunction,
		Params.GetStructMemory()
	);

	FObjectProperty* ReturnProperty =
		FindFProperty<FObjectProperty>(JoinFunction, TEXT("ReturnValue"));

	if (!ReturnProperty)
	{
		return false;
	}

	UObject* ProxyObject =
		ReturnProperty->GetObjectPropertyValue_InContainer(
			Params.GetStructMemory()
		);

	if (!ProxyObject)
	{
		return false;
	}

	JoinSessionProxy = ProxyObject;

	// Bind success callback
	FMulticastDelegateProperty* SuccessProperty =
		FindFProperty<FMulticastDelegateProperty>(ProxyClass, TEXT("OnSuccess"));

	if (SuccessProperty)
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(UDDJoinLobbySubsystem, OnJoinSessionSuccess)
		);

		SuccessProperty->AddDelegate(Delegate, ProxyObject);
	}

	// Bind failure callback
	FMulticastDelegateProperty* FailureProperty =
		FindFProperty<FMulticastDelegateProperty>(ProxyClass, TEXT("OnFailure"));

	if (FailureProperty)
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(UDDJoinLobbySubsystem, OnJoinSessionFailure)
		);

		FailureProperty->AddDelegate(Delegate, ProxyObject);
	}

	// Activate async action
	if (UBlueprintAsyncActionBase* AsyncAction =
		Cast<UBlueprintAsyncActionBase>(ProxyObject))
	{
		AsyncAction->Activate();
		return true;
	}

	JoinSessionProxy = nullptr;
	return false;
}


void UDDJoinLobbySubsystem::OnJoinSessionSuccess()
{
	JoinSessionProxy = nullptr;
	OnLobbyJoinCompleted.Broadcast(true);
}


void UDDJoinLobbySubsystem::OnJoinSessionFailure()
{
	JoinSessionProxy = nullptr;
	OnLobbyJoinCompleted.Broadcast(false);
}