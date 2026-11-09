#include "UI/DDSessionListPopupWidget.h"
#include "UI/DDSessionRowWidget.h"
#include "UI/DDUISubsystem.h"
#include "System/DDGameInstance.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/PanelWidget.h"

#define LOCTEXT_NAMESPACE "DDSessionListPopup"

void UDDSessionListPopupWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    RefreshButton->OnClicked.AddDynamic(this, &UDDSessionListPopupWidget::HandleRefreshClicked);
    CloseButton->OnClicked.AddDynamic(this, &UDDSessionListPopupWidget::HandleCloseClicked);
}

void UDDSessionListPopupWidget::BindData()
{
    Super::BindData();

    UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    if (!GameInstance)
    {
        ShowStatus(LOCTEXT("NoGameInstance", "검색할 수 없어요"));
        return;
    }

    CachedGameInstance = GameInstance;
    FindSessionsHandle = GameInstance->OnFindSessionsComplete.AddUObject(
        this, &UDDSessionListPopupWidget::HandleFindSessionsComplete);

    StartSearch();   // 팝업이 열리자마자 검색
}

void UDDSessionListPopupWidget::UnbindData()
{
    if (CachedGameInstance.IsValid())
    {
        CachedGameInstance->OnFindSessionsComplete.Remove(FindSessionsHandle);
    }
    Super::UnbindData();
}

void UDDSessionListPopupWidget::StartSearch()
{
    if (!CachedGameInstance.IsValid())
    {
        return;
    }

    ShowStatus(LOCTEXT("Searching", "방을 찾는 중..."));
    RefreshButton->SetIsEnabled(false);   // 검색 중 중복 요청 막기
    CachedGameInstance->RequestFindSessions();
}

void UDDSessionListPopupWidget::ShowStatus(const FText& Message)
{
    SessionListPanel->ClearChildren();
    StatusText->SetText(Message);
    StatusText->SetVisibility(ESlateVisibility::Visible);
}

void UDDSessionListPopupWidget::HandleFindSessionsComplete(bool bSuccess, const TArray<FBlueprintSessionResult>& Results)
{
    RefreshButton->SetIsEnabled(true);

    if (!bSuccess)
    {
        ShowStatus(LOCTEXT("SearchFailed", "검색에 실패했어요. 새로고침을 눌러 주세요"));
        return;
    }
    if (Results.IsEmpty())
    {
        ShowStatus(LOCTEXT("NoSessions", "열린 방이 없어요"));
        return;
    }

    StatusText->SetVisibility(ESlateVisibility::Collapsed);
    SessionListPanel->ClearChildren();

    for (const FBlueprintSessionResult& Result : Results)
    {
        if (UDDSessionRowWidget* Row = CreateWidget<UDDSessionRowWidget>(this, SessionRowClass))
        {
            Row->SetSession(Result);
            SessionListPanel->AddChild(Row);
        }
    }
}

void UDDSessionListPopupWidget::HandleRefreshClicked()
{
    StartSearch();
}

void UDDSessionListPopupWidget::HandleCloseClicked()
{
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->CloseTopPopup();
    }
}

#undef LOCTEXT_NAMESPACE