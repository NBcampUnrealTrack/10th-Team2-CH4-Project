// DDResultPlayerRowWidget.cpp
#include "UI/DDResultPlayerRowWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDResultPlayerRow"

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

    // 점수 칸: 킬 · 순위 점수는 본문, 합계는 제목 글꼴로 강조
    FSlateFontInfo ScoreFont = NameFont;
    ScoreFont.Size = 16;
    for (UTextBlock* Text : { KillScoreText.Get(), RoundScoreText.Get() })
    {
        if (Text)
        {
            Text->SetFont(ScoreFont);
            Text->SetColorAndOpacity(FSlateColor(Style->TextSub));
            Text->SetJustification(ETextJustify::Center);
        }
    }
    if (TotalScoreText)
    {
        FSlateFontInfo TotalFont = Style->TitleFont.HasValidFont() ? Style->TitleFont : TotalScoreText->GetFont();
        TotalFont.Size = 20;
        TotalScoreText->SetFont(TotalFont);
        TotalScoreText->SetColorAndOpacity(FSlateColor(Style->TextMain));
        TotalScoreText->SetJustification(ETextJustify::Center);
    }

    if (IsDesignTime())
    {
        SetPlayer(1, TEXT("Player"), false, false);
        SetScores(2, 5, 12);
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

void UDDResultPlayerRowWidget::SetScores(int32 KillScore, int32 RoundScore, int32 TotalScore)
{
    SetScoreColumn(KillScoreText, KillScore);
    SetScoreColumn(RoundScoreText, RoundScore);
    SetScoreColumn(TotalScoreText, TotalScore);
}

void UDDResultPlayerRowWidget::SetScoreColumn(UTextBlock* Text, int32 Value)
{
    if (!Text)
    {
        return;
    }

    // 칸 전체(SizeBox)를 접어야 머리줄과 열이 어긋나지 않는다
    UWidget* Column = Text;
    if (USizeBox* ColumnBox = Cast<USizeBox>(Text->GetParent()))
    {
        Column = ColumnBox;
    }

    if (Value == INDEX_NONE)
    {
        Column->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    Column->SetVisibility(ESlateVisibility::HitTestInvisible);
    Text->SetText(FText::AsNumber(Value));
}

#undef LOCTEXT_NAMESPACE