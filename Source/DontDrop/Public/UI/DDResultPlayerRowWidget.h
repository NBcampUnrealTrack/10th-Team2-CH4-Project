#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDResultPlayerRowWidget.generated.h"

class UBorder;
class UTextBlock;

// 결과 순위 한 줄: [순위] [이름]. 1위는 노랑, 나는 하늘 테두리, 연결 끊김은 흐리게.
UCLASS(Abstract)
class DONTDROP_API UDDResultPlayerRowWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    void SetPlayer(int32 Rank, const FString& PlayerName, bool bDisconnected, bool bIsLocalPlayer);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativePreConstruct() override;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Row;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RankText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerNameText;

    // 처치 수는 데이터가 없어서 숨김 (데이터가 생기면 사용)
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> KillCountText;
};