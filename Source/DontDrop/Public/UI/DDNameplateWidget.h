// DDNameplateWidget.h
// 캐릭터 머리 위 이름표 (WBP_Nameplate의 부모). UDDNameplateComponent가 만들고 값을 넣는다.
//   다른 플레이어: 반투명 판 + 이름
//   내 캐릭터   : 이름 대신 노란 삼각형 표시 (8명 사이에서 내 캐릭터 찾기용)

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDNameplateWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;

UCLASS(Abstract)
class DONTDROP_API UDDNameplateWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetPlayerName(const FString& InName);

	/** true: 내 캐릭터 → 삼각형만 / false: 이름표 */
	void SetLocalMode(bool bInLocal);

protected:
	virtual void NativePreConstruct() override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Plate;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_Name;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> Img_LocalMarker;

private:
	bool bLocalMode = false;
};