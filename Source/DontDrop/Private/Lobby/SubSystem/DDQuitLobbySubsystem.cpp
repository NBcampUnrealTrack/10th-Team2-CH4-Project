// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDQuitLobbySubsystem.h"

// Controller include
#include "GameFramework/PlayerController.h"

// Advanced Sessions include
#include "Kismet/BlueprintAsyncActionBase.h"

// UObject include
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

bool UDDQuitLobbySubsystem::LeaveSession(APlayerController* Player)
{
	// PlayerController validation
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return false;
	}

	// Check existing leave request
	if (LeaveSessionProxy)
	{
		return false;
	}

	// Find DestroySession proxy class
	UClass* ProxyClass = FindObject<UClass>(
		nullptr,
		TEXT("/Script/OnlineSubsystemUtils.DestroySessionCallbackProxy")
	);

	if (!ProxyClass)
	{
		return false;
	}

	// Find DestroySession function
	UFunction* DestroyFunction = ProxyClass->FindFunctionByName(
		TEXT("DestroySession")
	);

	if (!DestroyFunction)
	{
		return false;
	}

	// Prepare function parameters
	FStructOnScope Params(DestroyFunction);

	FObjectProperty* WorldContextProperty =
		FindFProperty<FObjectProperty>(DestroyFunction, TEXT("WorldContextObject"));

	FObjectProperty* PlayerControllerProperty =
		FindFProperty<FObjectProperty>(DestroyFunction, TEXT("PlayerController"));

	if (!WorldContextProperty || !PlayerControllerProperty)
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

	// Create proxy
	UObject* ProxyCDO = ProxyClass->GetDefaultObject();

	ProxyCDO->ProcessEvent(
		DestroyFunction,
		Params.GetStructMemory()
	);

	FObjectProperty* ReturnProperty =
		FindFProperty<FObjectProperty>(DestroyFunction, TEXT("ReturnValue"));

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

	LeaveSessionProxy = ProxyObject;

	// Bind success callback
	FMulticastDelegateProperty* SuccessProperty =
		FindFProperty<FMulticastDelegateProperty>(ProxyClass, TEXT("OnSuccess"));

	if (SuccessProperty)
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(UDDQuitLobbySubsystem, OnLeaveSessionSuccess)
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
			GET_FUNCTION_NAME_CHECKED(UDDQuitLobbySubsystem, OnLeaveSessionFailure)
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


	LeaveSessionProxy = nullptr;
	return false;
}


void UDDQuitLobbySubsystem::OnLeaveSessionSuccess()
{
	LeaveSessionProxy = nullptr;
	OnLobbyLeaveCompleted.Broadcast(true);
}


void UDDQuitLobbySubsystem::OnLeaveSessionFailure()
{
	LeaveSessionProxy = nullptr;
	OnLobbyLeaveCompleted.Broadcast(false);
}