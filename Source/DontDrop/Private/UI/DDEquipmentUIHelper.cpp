// DDEquipmentUIHelper.cpp

#include "UI/DDEquipmentUIHelper.h"
#include "System/DDGameInstance.h"
#include "Combat/DDCombatTypes.h"
#include "Engine/Texture2D.h"

namespace DDEquipmentUI
{
	FDDItemCardData MakeWeaponData(const UDDGameInstance* GameInstance, FName WeaponId, UTexture2D* FallbackIcon)
	{
		const FDDWeaponRow* Row = GameInstance ? GameInstance->FindWeaponRow(WeaponId) : nullptr;

		FDDItemCardData Data;
		Data.ItemId = WeaponId;
		Data.DisplayName = (Row && !Row->DisplayName.IsEmpty()) ? Row->DisplayName : FText::FromName(WeaponId);
		Data.Icon = (Row && Row->Icon) ? Row->Icon.Get() : FallbackIcon;
		return Data;
	}

	FDDItemCardData MakeArmorData(const UDDGameInstance* GameInstance, FName ArmorId, UTexture2D* FallbackIcon)
	{
		const FDDArmorRow* Row = GameInstance ? GameInstance->FindArmorRow(ArmorId) : nullptr;

		FDDItemCardData Data;
		Data.ItemId = ArmorId;
		Data.DisplayName = (Row && !Row->DisplayName.IsEmpty()) ? Row->DisplayName : FText::FromName(ArmorId);
		Data.Icon = (Row && Row->Icon) ? Row->Icon.Get() : FallbackIcon;
		return Data;
	}
}