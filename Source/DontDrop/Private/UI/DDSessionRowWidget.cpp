#include "UI/DDSessionRowWidget.h"
#include "UI/DDUISubsystem.h"
#include "System/DDGameInstance.h"
#include "OnlineSessionSettings.h"
#include "FindSessionsCallbackProxy.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDSessionRow"

void UDDSessionRowWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    RowButton->OnClicked.AddDynamic(this, &UDDSessionRowWidget::HandleRowClicked);
}

void UDDSessionRowWidget::SetSession(const FBlueprintSessionResult& InSessionResult)
{
    SessionResult = InSessionResult;
    const FOnlineSession& Session = SessionResult.OnlineResult.Session;

    // 방 이름: 생성 때 Extra Settings에 넣은 값
    FString RoomName;
    if (const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>())
    {
        Session.SessionSettings.Get(GameInstance->RoomNameKey, RoomName);
    }
    RoomNameText->SetText(RoomName.IsEmpty() ? LOCTEXT("NoRoomName", "이름 없는 방") : FText::FromString(RoomName));

    // 호스트 이름(Steam 닉네임)과 인원
    const int32 MaxPlayers = Session.SessionSettings.NumPublicConnections;
    const int32 CurrentPlayers = MaxPlayers - Session.NumOpenPublicConnections;

    HostNameText->SetText(FText::FromString(Session.OwningUserName));
    PlayerCountText->SetText(FText::Format(LOCTEXT("PlayerCount", "{0} / {1}"),
        FText::AsNumber(CurrentPlayers),
        FText::AsNumber(MaxPlayers)));
}

void UDDSessionRowWidget::HandleRowClicked()
{
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->StartJoinSession(SessionResult);
    }
}

#undef LOCTEXT_NAMESPACE