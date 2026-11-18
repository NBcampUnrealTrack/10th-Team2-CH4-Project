// DDEquipmentUIHelper.h
// 장비 ID → 화면에 보여줄 이름 / 아이콘. 장비 팝업과 로비 HUD가 같이 쓴다.
// 이름이 비면 ID(행 이름), 아이콘이 비면 FallbackIcon을 쓴다.

#pragma once

#include "CoreMinimal.h"
#include "UI/DDItemCardWidget.h"

class UDDGameInstance;
class UTexture2D;

namespace DDEquipmentUI
{
	DONTDROP_API FDDItemCardData MakeWeaponData(const UDDGameInstance* GameInstance, FName WeaponId, UTexture2D* FallbackIcon);
	DONTDROP_API FDDItemCardData MakeArmorData(const UDDGameInstance* GameInstance, FName ArmorId, UTexture2D* FallbackIcon);
}