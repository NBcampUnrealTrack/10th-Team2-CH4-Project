#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDResultPlayerRowWidget.generated.h"

class UTextBlock;

UCLASS(Abstract)

class DONTDROP_API UDDResultPlayerRowWidget : public UDDBaseWidget
{
	GENERATED_BODY()

public:
    void SetPlayer(int32 Rank, const FString& PlayerName, bool bDisconnected);

protected:
    virtual void NativeOnInitialized() override;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RankText;   // 추가


    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerNameText;

    // 처치 수는 데이터가 없어서 숨김 (데이터가 생기면 사용)
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> KillCountText;
};
