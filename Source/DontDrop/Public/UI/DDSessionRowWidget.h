#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "FindSessionsCallbackProxy.h"
#include "DDSessionRowWidget.generated.h"

class UButton;
class UTextBlock;

UCLASS(Abstract)
class DONTDROP_API UDDSessionRowWidget : public UDDBaseWidget
{
	GENERATED_BODY()

public:
    void SetSession(const FBlueprintSessionResult& InSessionResult);   // 줄 내용 채우기

protected:
    virtual void NativeOnInitialized() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RowButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RoomNameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HostNameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerCountText;

private:
    UFUNCTION()
    void HandleRowClicked();

    FBlueprintSessionResult SessionResult;   // 클릭하면 이 세션에 참가
};
