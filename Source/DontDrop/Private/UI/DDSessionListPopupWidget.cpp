#include "UI/DDSessionListPopupWidget.h"
#include "UI/DDSessionRowWidget.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDUISubsystem.h"
#include "Lobby/SubSystem/DDLobbySessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "Components/TextBlock.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"

#define LOCTEXT_NAMESPACE "DDSessionListPopup"

void UDDSessionListPopupWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();   // Frame 닫기 연결 (UDDPopupWidget)

    RefreshButton->OnClicked.AddDynamic(this, &UDDSessionListPopupWidget::HandleRefreshClicked);
    MessageRefreshButton->OnClicked.AddDynamic(this, &UDDSessionListPopupWidget::HandleRefreshClicked);

    SessionListPanel->ClearChildren();   // 디자이너 미리보기 줄 제거
}

void UDDSessionListPopupWidget::BindData()
{
    Super::BindData();

    UGameInstance* OwningInstance = GetGameInstance();
    UDDLobbySessionSubsystem* GameInstance = OwningInstance ? OwningInstance->GetSubsystem<UDDLobbySessionSubsystem>() : nullptr;
    if (!GameInstance)
    {
        ShowMessage(LOCTEXT("NoGameInstanceStatus", "검색할 수 없어요"),
            LOCTEXT("NoGameInstanceTitle", "방을 찾을 수 없어요"),
            LOCTEXT("NoGameInstanceBody", "게임 인스턴스 설정을 확인해 주세요"));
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

    ShowSearching();
    CachedGameInstance->RequestFindSessions();
}

void UDDSessionListPopupWidget::SetRefreshEnabled(bool bEnabled)
{
    // 검색 중 중복 요청 막기 (위 버튼, 안내 칸 버튼 둘 다)
    RefreshButton->SetButtonEnabled(bEnabled);
    MessageRefreshButton->SetButtonEnabled(bEnabled);
}

void UDDSessionListPopupWidget::ShowSearching()
{
    SessionListPanel->ClearChildren();
    StatusText->SetText(LOCTEXT("SearchingStatus", "Steam에서 방을 찾고 있어요"));
    Switcher_State->SetActiveWidget(Panel_Searching);
    SetRefreshEnabled(false);
}

void UDDSessionListPopupWidget::ShowMessage(const FText& Status, const FText& Title, const FText& Body)
{
    SessionListPanel->ClearChildren();
    StatusText->SetText(Status);
    MessageTitleText->SetText(Title);
    MessageBodyText->SetText(Body);
    Switcher_State->SetActiveWidget(Panel_Message);
    SetRefreshEnabled(true);
}

void UDDSessionListPopupWidget::ShowResults(const TArray<FBlueprintSessionResult>& Results)
{
    // 들어갈 수 있는 방을 위로, 가득 찬 방은 아래로 (같은 그룹 안에서는 검색 순서 유지)
    TArray<FBlueprintSessionResult> SortedResults = Results;
    SortedResults.StableSort([](const FBlueprintSessionResult& A, const FBlueprintSessionResult& B)
    {
        return !UDDSessionRowWidget::IsSessionFull(A) && UDDSessionRowWidget::IsSessionFull(B);
    });

    SessionListPanel->ClearChildren();
    if (!SessionRowClass)
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDSessionListPopupWidget::ShowResults] SessionRowClass not set"));
    }

    for (int32 Index = 0; Index < SortedResults.Num(); ++Index)
    {
        UDDSessionRowWidget* Row = SessionRowClass ? CreateWidget<UDDSessionRowWidget>(this, SessionRowClass) : nullptr;
        if (!Row)
        {
            continue;
        }

        Row->SetSession(SortedResults[Index]);
        UPanelSlot* RowSlot = SessionListPanel->AddChild(Row);

        // 줄 사이 간격 (목록 칸이 ScrollBox든 VerticalBox든)
        const FMargin RowPadding(0.f, Index > 0 ? RowSpacing : 0.f, 0.f, 0.f);
        if (UScrollBoxSlot* ScrollSlot = Cast<UScrollBoxSlot>(RowSlot))
        {
            ScrollSlot->SetPadding(RowPadding);
        }
        else if (UVerticalBoxSlot* VerticalSlot = Cast<UVerticalBoxSlot>(RowSlot))
        {
            VerticalSlot->SetPadding(RowPadding);
        }
    }

    StatusText->SetText(FText::Format(LOCTEXT("ResultStatus", "방 {0}개를 찾았어요"), FText::AsNumber(SortedResults.Num())));
    Switcher_State->SetActiveWidget(Panel_Results);
    SetRefreshEnabled(true);
}

void UDDSessionListPopupWidget::HandleFindSessionsComplete(bool bSuccess, const TArray<FBlueprintSessionResult>& Results)
{
    if (!bSuccess)
    {
        ShowMessage(LOCTEXT("FailedStatus", "검색에 실패했어요"),
            LOCTEXT("FailedTitle", "방을 찾지 못했어요"),
            LOCTEXT("FailedBody", "Steam 연결을 확인하고 다시 시도해 주세요"));
        return;
    }
    if (Results.IsEmpty())
    {
        ShowMessage(LOCTEXT("EmptyStatus", "검색 결과 0개"),
            LOCTEXT("EmptyTitle", "열린 방이 없어요"),
            LOCTEXT("EmptyBody", "새로고침하거나 메인에서 직접 방을 만들어 보세요"));
        return;
    }

    ShowResults(Results);
}

void UDDSessionListPopupWidget::HandleRefreshClicked()
{
    StartSearch();
}

#undef LOCTEXT_NAMESPACE