// 26/12/07 Copyright Jinho Song

// Base include
#include "Lobby/BlueprintFunctionLibrary/DDBFLGetProxy.h"

// Controller include
#include "GameFramework/PlayerController.h"

// Async action include
#include "Kismet/BlueprintAsyncActionBase.h"

// Reflection include
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

// Factory Parameter Methods
bool FDDSessionProxyParams::SetInt(FName Name, int32 Value) const
{
	const auto* Property = FindFProperty<FIntProperty>(Params.GetStruct(), Name);
	if (!Property)
	{
		return false;
	}
	Property->SetPropertyValue_InContainer(Params.GetStructMemory(), Value);
	return true;
}

bool FDDSessionProxyParams::SetBool(FName Name, bool Value) const
{
	const auto* Property = FindFProperty<FBoolProperty>(Params.GetStruct(), Name);
	if (!Property)
	{
		return false;
	}
	Property->SetPropertyValue_InContainer(Params.GetStructMemory(), Value);
	return true;
}

bool FDDSessionProxyParams::SetEnum(FName Name, int64 Value) const
{
	const FProperty* Property = FindFProperty<FProperty>(Params.GetStruct(), Name);
	if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
	{
		EnumProperty->GetUnderlyingProperty()->SetIntPropertyValue(EnumProperty->ContainerPtrToValuePtr<void>(Params.GetStructMemory()), Value);
		return true;
	}
	if (const FByteProperty* ByteProperty = CastField<FByteProperty>(Property))
	{
		ByteProperty->SetPropertyValue_InContainer(Params.GetStructMemory(), static_cast<uint8>(Value));
		return true;
	}
	return false;
}

bool FDDSessionProxyParams::CopyStruct(FName Name, const UScriptStruct* Type, const void* Value) const
{
	const auto* Property = FindFProperty<FStructProperty>(Params.GetStruct(), Name);
	if (!Property || Property->Struct != Type)
	{
		return false;
	}
	Property->CopyCompleteValue(Property->ContainerPtrToValuePtr<void>(Params.GetStructMemory()), Value);
	return true;
}

bool FDDSessionProxyParams::CopyStructArray(FName Name, const UScriptStruct* Type, const void* Value) const
{
	const auto* Property = FindFProperty<FArrayProperty>(Params.GetStruct(), Name);
	const auto* Inner = Property ? CastField<FStructProperty>(Property->Inner) : nullptr;
	if (!Inner || Inner->Struct != Type)
	{
		return false;
	}
	// TArray<T> shares FScriptArray's layout, so the reflected array copy accepts it.
	Property->CopyCompleteValue(Property->ContainerPtrToValuePtr<void>(Params.GetStructMemory()), Value);
	return true;
}

// Session Proxy Methods
bool UDDBFLGetProxy::StartSessionProxy(const TCHAR* ClassPath, FName FactoryName,
									 APlayerController* Player, UObject* Receiver, FName SuccessCallback, FName FailureCallback,
									 TObjectPtr<UObject>& ActiveProxy, TFunctionRef<bool(const FDDSessionProxyParams&)> Configure)
{
	// Check the local player, callback receiver and pending request.
	if (ActiveProxy || !IsValid(Player) || !Player->IsLocalController() || !IsValid(Receiver))
	{
		return false;
	}

	// Find the static factory on the requested proxy class.
	UClass* ProxyClass = FindObject<UClass>(nullptr, ClassPath);
	UFunction* Factory = ProxyClass ? ProxyClass->FindFunctionByName(FactoryName) : nullptr;
	if (!Factory || !Factory->HasAnyFunctionFlags(FUNC_Static))
	{
		return false;
	}

	// Locate the shared factory arguments and the returned proxy.
	const auto* WorldParam = FindFProperty<FObjectPropertyBase>(Factory, TEXT("WorldContextObject"));
	const auto* PlayerParam = FindFProperty<FObjectPropertyBase>(Factory, TEXT("PlayerController"));
	const auto* ReturnParam = CastField<FObjectPropertyBase>(Factory->GetReturnProperty());

	// Match both proxy delegates to the subsystem callbacks before starting the request.
	auto* Success = FindFProperty<FMulticastDelegateProperty>(ProxyClass, TEXT("OnSuccess"));
	auto* Failure = FindFProperty<FMulticastDelegateProperty>(ProxyClass, TEXT("OnFailure"));

	UFunction* OnSuccess = Receiver->FindFunction(SuccessCallback);
	UFunction* OnFailure = Receiver->FindFunction(FailureCallback);

	if (!WorldParam || !PlayerParam || !ReturnParam || !Success || !Failure || !OnSuccess || !OnFailure ||
		!Success->SignatureFunction->IsSignatureCompatibleWith(OnSuccess) ||
		!Failure->SignatureFunction->IsSignatureCompatibleWith(OnFailure))
	{
		return false;
	}

	// Use the local player as the world context for this request.
	FStructOnScope Params(Factory);
	void* Data = Params.GetStructMemory();
	WorldParam->SetObjectPropertyValue_InContainer(Data, Player);
	PlayerParam->SetObjectPropertyValue_InContainer(Data, Player);
	// Fill in the factory arguments specific to this operation.
	if (!Configure(FDDSessionProxyParams(Params)))
	{
		return false;
	}

	// Invoke the static factory on the class default object and read its return value.
	ProxyClass->GetDefaultObject()->ProcessEvent(Factory, Data);
	auto* Action = Cast<UBlueprintAsyncActionBase>(ReturnParam->GetObjectPropertyValue_InContainer(Data));
	if (!IsValid(Action) || !Action->IsA(ProxyClass))
	{
		return false;
	}

	// Bind both callbacks before activation so immediate completion is handled.
	FScriptDelegate Callback;
	Callback.BindUFunction(Receiver, SuccessCallback);
	Success->AddDelegate(Callback, Action);
	Callback.BindUFunction(Receiver, FailureCallback);
	Failure->AddDelegate(Callback, Action);

	// Activate can complete synchronously and clear ActiveProxy inside the callback.
	ActiveProxy = Action;
	Action->Activate();
	return true;
}
