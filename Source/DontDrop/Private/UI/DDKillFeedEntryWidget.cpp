#include "UI/DDKillFeedEntryWidget.h"
#include "UI/DDUITypes.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

#define LOCTEXT_NAMESPACE "DDKillFeed"

void UDDKillFeedEntryWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!Border_Entry || !VictimText)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();

    // 줄 바탕: HUD 반투명 판
    FLinearColor HudFill = Style->Background;
    HudFill.A = 0.9f;
    Border_Entry->SetBrush(Style->MakeRoundedBrush(HudFill, 12.f));
    Border_Entry->SetPadding(FMargin(12.f, 6.f));

    FSlateFontInfo NameFont = Style->BodyFont.HasValidFont() ? Style->BodyFont : VictimText->GetFont();
    if (Style->BodyFont.HasValidFont())
    {
        NameFont.TypefaceFontName = FName(TEXT("Bold"));
    }
    NameFont.Size = 15;

    for (UTextBlock* Text : { VictimText.Get(), KillerText.Get() })
    {
        if (Text)
        {
            Text->SetFont(NameFont);
            Text->SetColorAndOpacity(FSlateColor(Style->TextMain));
        }
    }

    if (ArrowText)
    {
        // 화살표 문자는 제목 글꼴(Black Han Sans)에 없을 수 있어 본문 글꼴 사용
        FSlateFontInfo ArrowFont = NameFont;
        ArrowFont.Size = 16;
        ArrowText->SetFont(ArrowFont);
        ArrowText->SetColorAndOpacity(FSlateColor(Style->Accent));
        ArrowText->SetText(FText::FromString(TEXT("→")));
    }

    if (TagText)
    {
        FSlateFontInfo TagFont = NameFont;
        TagFont.Size = 12;
        TagText->SetFont(TagFont);
    }
    if (Border_Tag)
    {
        Border_Tag->SetPadding(FMargin(8.f, 0.f));
    }

    if (IsDesignTime())
    {
        FDDKillLogEntry Preview;
        Preview.KillerName = TEXT("Killer");
        Preview.VictimName = TEXT("Victim");
        SetEntry(Preview);
    }
}

FLinearColor UDDKillFeedEntryWidget::GetNameColor(const FString& Name) const
{
    const UDDUIStyle* Style = UDDUIStyle::Get();
    const APlayerController* PlayerController = GetOwningPlayer();
    const APlayerState* PlayerState = PlayerController ? PlayerController->PlayerState.Get() : nullptr;
    const bool bIsMe = PlayerState && !Name.IsEmpty() && PlayerState->GetPlayerName() == Name;
    return bIsMe ? Style->Highlight : Style->TextMain;
}

void UDDKillFeedEntryWidget::SetEntry(const FDDKillLogEntry& Entry)
{
    const UDDUIStyle* Style = UDDUIStyle::Get();
    const bool bHasKiller = !Entry.bDisconnected && !Entry.KillerName.IsEmpty();

    VictimText->SetText(FText::FromString(Entry.VictimName));
    VictimText->SetColorAndOpacity(FSlateColor(GetNameColor(Entry.VictimName)));

    // 떨어뜨린 사람과 화살표는 있을 때만
    if (KillerText)
    {
        KillerText->SetText(FText::FromString(Entry.KillerName));
        KillerText->SetColorAndOpacity(FSlateColor(GetNameColor(Entry.KillerName)));
        KillerText->SetVisibility(bHasKiller ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (ArrowText)
    {
        ArrowText->SetVisibility(bHasKiller ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    // 태그: 낙사 = 코랄 채움 / 연결 끊김 = 흐린 테두리
    if (TagText)
    {
        TagText->SetText(Entry.bDisconnected ? LOCTEXT("TagDisconnected", "연결 끊김") : LOCTEXT("TagFall", "낙사"));
        TagText->SetColorAndOpacity(FSlateColor(Entry.bDisconnected ? Style->TextSub : Style->Background));
    }
    if (Border_Tag)
    {
        const FDDButtonColors* Danger = Style->ButtonColors.Find(EDDButtonStyle::Danger);
        Border_Tag->SetBrush(Entry.bDisconnected
            ? Style->MakeOutlineBrush(Style->TextSub, 2.f, 10.f)
            : Style->MakeRoundedBrush(Danger ? Danger->Fill : Style->Accent, 10.f));
    }
}

#undef LOCTEXT_NAMESPACE