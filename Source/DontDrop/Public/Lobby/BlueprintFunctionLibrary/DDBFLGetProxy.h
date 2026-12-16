// 26/12/07 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Kismet/BlueprintFunctionLibrary.h"

// UHT include
#include "DDBFLGetProxy.generated.h"

// Forward Declare
class APlayerController;
class FStructOnScope;

// Writes operation-specific factory arguments into Unreal's reflected parameter storage.
class DONTDROP_API FDDSessionProxyParams
{
  public:
	// Factory Parameter Methods
	bool SetInt(FName Name, int32 Value) const;
	bool SetBool(FName Name, bool Value) const;
	// Accepts both enum class properties and legacy TEnumAsByte (byte) properties.
	bool SetEnum(FName Name, int64 Value) const;

	// Match the reflected struct type before copying a session result or friend ID.
	template <typename T>
	bool SetStruct(FName Name, const T& Value) const
	{
		return CopyStruct(Name, T::StaticStruct(), &Value);
	}

	// Copy an array of reflected structs, e.g. ExtraSettings or search Filters.
	template <typename T>
	bool SetStructArray(FName Name, const TArray<T>& Value) const
	{
		return CopyStructArray(Name, T::StaticStruct(), &Value);
	}

  private:
	friend class UDDBFLGetProxy;
	explicit FDDSessionProxyParams(FStructOnScope& InParams)
		: Params(InParams)
	{
	}
	bool CopyStruct(FName Name, const UScriptStruct* Type, const void* Value) const;
	bool CopyStructArray(FName Name, const UScriptStruct* Type, const void* Value) const;
	FStructOnScope& Params;
};

UCLASS()
class DONTDROP_API UDDBFLGetProxy : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

  public:
	// Returns true once activated. The proxy reports the outcome through the callbacks.
	static bool StartSessionProxy(const TCHAR* ClassPath, FName FactoryName, APlayerController* Player, UObject* Receiver, FName SuccessCallback, FName FailureCallback, TObjectPtr<UObject>& ActiveProxy, TFunctionRef<bool(const FDDSessionProxyParams&)> Configure = [](const FDDSessionProxyParams&)
																																																		   { return true; });
};
