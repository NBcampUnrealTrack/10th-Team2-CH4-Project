#pragma once

#include "CoreMinimal.h"
#include "UI/DDPopupWidget.h"
#include "FindSessionsCallbackProxy.h"
#include "DDSessionListPopupWidget.generated.h"

class UTextBlock;
class UPanelWidget;
class UWidgetSwitcher;
class UDDButtonWidget;
class UDDSessionRowWidget;
class UDDLobbySessionSubsystem;

// 세션 목록 팝업. 상태 3가지를 Widget Switcher로 바꿔 보여준다
//   결과 있음 → Panel_Results / 찾는 중 → Panel_Searching / 없음·실패 → Panel_Message
UCLASS(Abstract)
class DONTDROP_API UDDSessionListPopupWidget : public UDDPopupWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;   // 버튼 연결
    virtual void BindData() override;              // 검색 결과 구독 + 첫 검색
    virtual void UnbindData() override;            // 구독 해제

    // 위: 상태 문구 + 새로고침
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StatusText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> RefreshButton;

    // 상태 전환
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidgetSwitcher> Switcher_State;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Panel_Results;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Panel_Searching;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> Panel_Message;

    // 결과 목록 (ScrollBox 추천)
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> SessionListPanel;

    // 없음 / 실패 안내
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MessageTitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MessageBodyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> MessageRefreshButton;

    // WBP의 Class Defaults에서 WBP_SessionRow 지정
    UPROPERTY(EditDefaultsOnly, Category = "SessionList")
    TSubclassOf<UDDSessionRowWidget> SessionRowClass;

    /** 줄 사이 간격 */
    UPROPERTY(EditDefaultsOnly, Category = "SessionList", meta = (ClampMin = "0"))
    float RowSpacing = 10.f;

private:
    void StartSearch();
    void ShowSearching();
    void ShowMessage(const FText& Status, const FText& Title, const FText& Body);
    void ShowResults(const TArray<FBlueprintSessionResult>& Results);
    void SetRefreshEnabled(bool bEnabled);

    void HandleFindSessionsComplete(bool bSuccess, const TArray<FBlueprintSessionResult>& Results);

    UFUNCTION()
    void HandleRefreshClicked();

    TWeakObjectPtr<UDDLobbySessionSubsystem> CachedGameInstance;   // 세션 요청 창구 (이름은 기존 유지)
    FDelegateHandle FindSessionsHandle;
};