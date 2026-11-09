#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDLobbyPlayerSlotWidget.generated.h"

class UTextBlock;

UCLASS(Abstract)
class DONTDROP_API UDDLobbyPlayerSlotWidget : public UDDBaseWidget
{
	GENERATED_BODY()
	
public:
    void SetPlayer(const FString& PlayerName);   // 플레이어가 있는 칸
    void SetEmpty();                             // 빈 칸 "대기 중"

protected:
    virtual void NativeOnInitialized() override;   // 아직 안 쓰는 부분 숨기기

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> PlayerInfo;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerNameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EmptyText;

    // 아직 데이터가 없는 부분 (있으면 연결, 없어도 에러 아님)
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> HostIcon;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> ReadyStateText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> EquipmentText;
};