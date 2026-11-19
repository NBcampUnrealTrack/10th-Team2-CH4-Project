#include "UI/DDSessionRowWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUIStyle.h"
#include "UI/DDButtonWidget.h"
#include "System/DDGameInstance.h"
#include "OnlineSessionSettings.h"
#include "FindSessionsCallbackProxy.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDSessionRow"

namespace
{
    FLinearColor GetDangerTextColor(const UDDUIStyle* Style)
    {
        const FDDButtonColors* Danger = Style->ButtonColors.Find(EDDButtonStyle::Danger);
        const FLinearColor Fill = Danger ? Danger->Fill : FLinearColor::Red;
        return FMath::Lerp(Fill, FLinearColor::White, 0.25f);   // 어두운 바탕에서 읽히도록 조금 밝게
    }
}

void UDDSessionRowWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    JoinButton->OnClicked.AddDynamic(this, &UDDSessionRowWidget::HandleJoinClicked);
}

void UDDSessionRowWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!Border_Row || !RoomNameText || !HostNameText || !PlayerCountText)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();

    // 줄 바탕: 패널보다 한 단계 밝은 칸
    Border_Row->SetBrush(Style->MakeRoundedBrush(Style->PanelRaised, 14.f));
    Border_Row->SetPadding(FMargin(16.f, 8.f, 10.f, 8.f));

    auto MakeFont = [](const FSlateFontInfo& StyleFont, const UTextBlock* Text, int32 Size, bool bBold)
    {
        FSlateFontInfo Font = StyleFont.HasValidFont() ? StyleFont : Text->GetFont();
        if (bBold && StyleFont.HasValidFont())
        {
            Font.TypefaceFontName = FName(TEXT("Bold"));
        }
        Font.Size = Size;
        return Font;
    };

    RoomNameText->SetFont(MakeFont(Style->BodyFont, RoomNameText, 18, true));
    RoomNameText->SetColorAndOpacity(FSlateColor(Style->TextMain));
    RoomNameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);   // 긴 방 이름은 "..."

    HostNameText->SetFont(MakeFont(Style->BodyFont, HostNameText, 15, false));
    HostNameText->SetColorAndOpacity(FSlateColor(Style->TextSub));
    HostNameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);

    PlayerCountText->SetFont(MakeFont(Style->TitleFont, PlayerCountText, 18, false));
    PlayerCountText->SetColorAndOpacity(FSlateColor(bFull ? GetDangerTextColor(Style) : Style->TextMain));
}

bool UDDSessionRowWidget::IsSessionFull(const FBlueprintSessionResult& InSessionResult)
{
    return InSessionResult.OnlineResult.Session.NumOpenPublicConnections <= 0;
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
    PlayerCountText->SetText(FText::Format(LOCTEXT("PlayerCount", "{0}/{1}"),
        FText::AsNumber(CurrentPlayers),
        FText::AsNumber(MaxPlayers)));

    // 가득 찬 방: 인원 코랄 + 버튼 비활성 "가득 참"
    bFull = IsSessionFull(SessionResult);
    const UDDUIStyle* Style = UDDUIStyle::Get();
    PlayerCountText->SetColorAndOpacity(FSlateColor(bFull ? GetDangerTextColor(Style) : Style->TextMain));
    JoinButton->SetLabel(bFull ? LOCTEXT("Full", "가득 참") : LOCTEXT("Join", "참가"));
    JoinButton->SetButtonEnabled(!bFull);
}

void UDDSessionRowWidget::HandleJoinClicked()
{
    if (bFull)
    {
        return;
    }

    JoinButton->SetButtonEnabled(false);   // 중복 클릭 방지
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->StartJoinSession(SessionResult);
    }
}

#undef LOCTEXT_NAMESPACE