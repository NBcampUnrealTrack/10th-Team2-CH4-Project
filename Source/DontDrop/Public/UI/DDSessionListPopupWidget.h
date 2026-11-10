#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "FindSessionsCallbackProxy.h"
#include "DDSessionListPopupWidget.generated.h"

class UButton;
class UTextBlock;
class UPanelWidget;
class UDDSessionRowWidget;
class UDDGameInstance;

UCLASS(Abstract)
class DONTDROP_API UDDSessionListPopupWidget : public UDDBaseWidget
{
	GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 버튼 연결
    virtual void BindData() override;              // 검색 결과 구독 + 첫 검색
    virtual void UnbindData() override;            // 구독 해제

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RefreshButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> SessionListPanel;

    // WBP의 Class Defaults에서 WBP_SessionRow 지정
    UPROPERTY(EditDefaultsOnly, Category = "SessionList")
    TSubclassOf<UDDSessionRowWidget> SessionRowClass;

private:
    void StartSearch();
    void ShowStatus(const FText& Message);   // 상태 문구 보이기 (목록 대신)
    void HandleFindSessionsComplete(bool bSuccess, const TArray<FBlueprintSessionResult>& Results);

    UFUNCTION()
    void HandleRefreshClicked();

    UFUNCTION()
    void HandleCloseClicked();

    TWeakObjectPtr<UDDGameInstance> CachedGameInstance;
    FDelegateHandle FindSessionsHandle;
};
