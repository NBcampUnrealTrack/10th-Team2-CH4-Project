// 26/12/14 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// AdvancedSessions data include (FSessionPropertyKeyPair, FSessionsSearchSetting)
#include "BlueprintDataDefinitions.h"

// UAdvancedSessionsLibrary has no ADVANCEDSESSIONS_API, so its static functions do not link from C++
// (Blueprint calls them through reflection). These do the same work inside this module.
namespace DDSessionProperty
{
// Same as UAdvancedSessionsLibrary::MakeLiteralSessionPropertyString
inline FSessionPropertyKeyPair MakeString(FName Key, const FString& Value)
{
	FSessionPropertyKeyPair Property;
	Property.Key = Key;
	Property.Data.SetValue(Value);
	return Property;
}

// Same as UAdvancedSessionsLibrary::MakeLiteralSessionPropertyInt
inline FSessionPropertyKeyPair MakeInt(FName Key, int32 Value)
{
	FSessionPropertyKeyPair Property;
	Property.Key = Key;
	Property.Data.SetValue(Value);
	return Property;
}

// Same as UAdvancedSessionsLibrary::MakeLiteralSessionSearchProperty
inline FSessionsSearchSetting MakeSearch(const FSessionPropertyKeyPair& Property, EOnlineComparisonOpRedux ComparisonOp)
{
	FSessionsSearchSetting Setting;
	Setting.PropertyKeyPair = Property;
	Setting.ComparisonOp = ComparisonOp;
	return Setting;
}
} // namespace DDSessionProperty
