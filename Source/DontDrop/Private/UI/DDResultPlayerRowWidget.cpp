// DDResultPlayerRowWidget.cpp
#include "UI/DDResultPlayerRowWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDResultPlayerRow"

void UDDResultPlayerRowWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    if (KillCountText)
    {
        KillCountText->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UDDResultPlayerRowWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    if (!PlayerNameText)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();

    if (RankText)
    {
        FSlateFontInfo RankFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : RankText->GetFont();
        RankFont.Size = 22;
        RankText->SetFont(RankFont);
    }

    FSlateFontInfo NameFont = Style->BodyFont.HasValidFont() ? Style->BodyFont : PlayerNameText->GetFont();
    if (Style->BodyFont.HasValidFont())
    {
        NameFont.TypefaceFontName = FName(TEXT("Bold"));
    }
    NameFont.Size = 17;
    PlayerNameText->SetFont(NameFont);
    PlayerNameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);

    if (IsDesignTime())
    {
        SetPlayer(1, TEXT("Player"), false, false);
    }
}

void UDDResultPlayerRowWidget::SetPlayer(int32 Rank, const FString& PlayerName, bool bDisconnected, bool bIsLocalPlayer)
{
    const UDDUIStyle* Style = UDDUIStyle::Get();

    // 순위: 1위만 노랑
    if (RankText)
    {
        RankText->SetText(Rank == INDEX_NONE
            ? LOCTEXT("NoRank", "-")
            : FText::AsNumber(Rank));
        RankText->SetColorAndOpacity(FSlateColor(Rank == 1 ? Style->Accent : Style->TextSub));
    }

    // 이름: 나는 "(나)", 연결 끊김은 표시
    FText NameText = FText::FromString(PlayerName);
    if (bIsLocalPlayer)
    {
        NameText = FText::Format(LOCTEXT("LocalPlayer", "{0} (나)"), NameText);
    }
    if (bDisconnected)
    {
        NameText = FText::Format(LOCTEXT("Disconnected", "{0} (연결 끊김)"), NameText);
    }
    PlayerNameText->SetText(NameText);
    PlayerNameText->SetColorAndOpacity(FSlateColor(Style->TextMain));

    // 줄 바탕: 나는 하늘 테두리
    if (Border_Row)
    {
        FSlateBrush Brush = Style->MakeRoundedBrush(Style->PanelRaised, 12.f);
        if (bIsLocalPlayer)
        {
            Brush.OutlineSettings.Color = FSlateColor(Style->Highlight);
        }
        Border_Row->SetBrush(Brush);
        Border_Row->SetPadding(FMargin(14.f, 0.f));
    }

    SetRenderOpacity(bDisconnected ? 0.5f : 1.f);
}

#undef LOCTEXT_NAMESPACE