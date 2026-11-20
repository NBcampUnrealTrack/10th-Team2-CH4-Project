#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "FindSessionsCallbackProxy.h"
#include "DDSessionRowWidget.generated.h"

class UBorder;
class UTextBlock;
class UDDButtonWidget;

// 세션 목록 한 줄: 방 이름 | 호스트 | 인원 | 참가 버튼. 가득 찬 방은 버튼 비활성
UCLASS(Abstract)
class DONTDROP_API UDDSessionRowWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    void SetSession(const FBlueprintSessionResult& InSessionResult);   // 줄 내용 채우기

    /** 빈 자리가 없는 방인지 (목록 정렬에도 사용) */
    static int32 GetCurrentPlayers(const FBlueprintSessionResult& InSessionResult);
    static bool IsSessionFull(const FBlueprintSessionResult& InSessionResult);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativePreConstruct() override;   // 줄 모양, 글꼴

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Row;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RoomNameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HostNameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerCountText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> JoinButton;

private:
    UFUNCTION()
    void HandleJoinClicked();

    FBlueprintSessionResult SessionResult;   // 참가 버튼을 누르면 이 세션에 참가
    bool bFull = false;
};