// 26/11/13 Copyright Jinho Song

// Base include
#include "Lobby/SubSystem/DDMakeLobbySubsystem.h"

// Advanced Sessions include
#include "Kismet/BlueprintAsyncActionBase.h"

// UObject include
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

bool UDDMakeLobbySubsystem::MakeLobby(APlayerController* Player, int32 MaxPlayers)
{
	//PlayerController Check
	if (!IsValid(Player) || !Player->IsLocalController() || AdvancedSessionProxy || MaxPlayers < 2 || MaxPlayers > 6)
	{
		return false;
	}

	//Plugin Check
	UClass* ProxyClass = FindObject<UClass>(nullptr,
		TEXT("/Script/AdvancedSessions.CreateSessionCallbackProxyAdvanced"));

	if (!ProxyClass)
	{
		return false;
	}

	UFunction* CreateFunction = ProxyClass->FindFunctionByName(TEXT("CreateAdvancedSession"));

	if (!CreateFunction)
	{
		return false;
	}

	FStructOnScope Params(CreateFunction);
	void* ParamData = Params.GetStructMemory();

	// Lamda
	//
	// Object
	auto SetObjectParam = [&](const TCHAR* Name, UObject* Value)
		{
			if (FObjectPropertyBase* Property =
				FindFProperty<FObjectPropertyBase>(CreateFunction, FName(Name)))
			{
				Property->SetObjectPropertyValue_InContainer(ParamData, Value);
			}

		};
	//
	// Int
	auto SetIntParam = [&](const TCHAR* Name, int32 Value)
		{
			if (FIntProperty* Property =
				FindFProperty<FIntProperty>(CreateFunction, FName(Name)))
			{
				Property->SetPropertyValue_InContainer(ParamData, Value);
			}
		};
	//
	// Bool
	auto SetBoolParam = [&](const TCHAR* Name, bool Value)
		{
			if (FBoolProperty* Property =
				FindFProperty<FBoolProperty>(CreateFunction, FName(Name)))
			{
				Property->SetPropertyValue_InContainer(ParamData, Value);
			}
		};

	// Object Set
	SetObjectParam(TEXT("WorldContextObject"), Player);
	SetObjectParam(TEXT("PlayerController"), Player);

	// Int Set
	SetIntParam(TEXT("PublicConnections"), MaxPlayers);
	SetIntParam(TEXT("PrivateConnections"), 0);

	// Bool Set
	SetBoolParam(TEXT("bUseLAN"), false);
	SetBoolParam(TEXT("bAllowInvites"), true);
	SetBoolParam(TEXT("bIsDedicatedServer"), false);
	SetBoolParam(TEXT("bUseLobbiesIfAvailable"), true);
	SetBoolParam(TEXT("bShouldAdvertise"), true);
	SetBoolParam(TEXT("bStartAfterCreate"), true);
	SetBoolParam(TEXT("bUsePresence"), true);
	SetBoolParam(TEXT("bAllowJoinViaPresence"), true);
	SetBoolParam(TEXT("bAllowJoinViaPresenceFriendsOnly"), true);

	// Stable Function
	UObject* ClassDefalutObject = ProxyClass->GetDefaultObject();

	ClassDefalutObject->ProcessEvent(CreateFunction, ParamData);

	FObjectPropertyBase* ReturnProperty =
		FindFProperty<FObjectPropertyBase>(CreateFunction, FName(TEXT("ReturnValue")));

	if (!ReturnProperty)
	{
		return false;
	}

	UObject* ProxyObject = ReturnProperty->GetObjectPropertyValue_InContainer(ParamData);

	if (!ProxyObject)
	{
		return false;
	}

	AdvancedSessionProxy = ProxyObject;

	if (FMulticastDelegateProperty* SuccessProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnSuccess"))
		))
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDMakeLobbySubsystem,
				OnAdvancedSessionSuccess
			)
		);

		SuccessProperty->AddDelegate(Delegate, ProxyObject);

	}

	if (FMulticastDelegateProperty* FailureProperty =
		FindFProperty<FMulticastDelegateProperty>(
			ProxyClass,
			FName(TEXT("OnFailure"))
		))
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(
			this,
			GET_FUNCTION_NAME_CHECKED(
				UDDMakeLobbySubsystem,
				OnAdvancedSessionFailure
			)
		);

		FailureProperty->AddDelegate(Delegate, ProxyObject);

	}

	if (UBlueprintAsyncActionBase* AsyncAction =
		Cast<UBlueprintAsyncActionBase>(ProxyObject))
	{
		AsyncAction->Activate();
		return true;
	}

	AdvancedSessionProxy = nullptr;
	return false;
}

void UDDMakeLobbySubsystem::OnAdvancedSessionSuccess()
{
	UE_LOG(LogTemp, Warning, TEXT("Advanced Session Creation Success"));

	AdvancedSessionProxy = nullptr;
	OnLobbyCreateCompleted.Broadcast(true);
}

void UDDMakeLobbySubsystem::OnAdvancedSessionFailure()
{
	UE_LOG(LogTemp, Error, TEXT("Advanced Session Creation Failed"));

	AdvancedSessionProxy = nullptr;
	OnLobbyCreateCompleted.Broadcast(false);
}
