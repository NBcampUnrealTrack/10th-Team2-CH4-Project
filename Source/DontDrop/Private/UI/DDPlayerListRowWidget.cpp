#include "UI/DDPlayerListRowWidget.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "DDPlayerListRow"

namespace
{
    FSlateFontInfo MakeBodyFont(const UDDUIStyle* Style, const UTextBlock* Text, int32 Size, bool bBold)
    {
        FSlateFontInfo Font = Style->BodyFont.HasValidFont() ? Style->BodyFont : Text->GetFont();
        if (Style->BodyFont.HasValidFont())
        {
            Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
        }
        Font.Size = Size;
        return Font;
    }

    // 빈 자리 테두리: 패널보다 조금 밝은 남색
    FLinearColor GetEmptyOutlineColor(const UDDUIStyle* Style)
    {
        return FMath::Lerp(Style->PanelRaised, FLinearColor::White, 0.1f);
    }
}

void UDDPlayerListRowWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    // 디자이너 미리보기: 준비한 호스트 한 줄
    if (IsDesignTime() && PlayerNameText)
    {
        FDDPlayerListEntry Preview;
        Preview.PlayerName = TEXT("Player");
        Preview.bIsHost = true;
        Preview.StatusText = LOCTEXT("PreviewReady", "준비");
        Preview.bStatusPositive = true;
        SetEntry(Preview);
    }
}

void UDDPlayerListRowWidget::SetEntry(const FDDPlayerListEntry& Entry)
{
    const UDDUIStyle* Style = UDDUIStyle::Get();

    // 이름: 나는 "(나)"를 붙인다
    FText Name = Entry.PlayerName.IsEmpty()
        ? LOCTEXT("Connecting", "접속 중...")
        : FText::FromString(Entry.PlayerName);
    if (Entry.bIsLocalPlayer)
    {
        Name = FText::Format(LOCTEXT("LocalPlayerName", "{0} (나)"), Name);
    }
    PlayerNameText->SetText(Name);
    PlayerNameText->SetFont(MakeBodyFont(Style, PlayerNameText, 16, true));
    PlayerNameText->SetColorAndOpacity(FSlateColor(Style->TextMain));
    PlayerNameText->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);

    // 색 동그라미: 색이 정해진 경우만
    if (Img_Color)
    {
        const bool bHasColor = Entry.PlayerColor.A > 0.f;
        Img_Color->SetBrush(Style->MakeRoundedBrush(Entry.PlayerColor, 11.f));
        Img_Color->SetDesiredSizeOverride(FVector2D(22.f, 22.f));
        Img_Color->SetVisibility(bHasColor ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (HostIcon)
    {
        HostIcon->SetVisibility(Entry.bIsHost ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    // 상태 배지: 줄을 재사용하므로 바탕과 글자 둘 다 매번 켜고 끈다
    // (SetEmpty가 숨긴 걸 여기서 다시 켜지 않으면, 빈 자리였던 줄은 배지가 계속 안 보인다)
    const bool bHasStatus = !Entry.StatusText.IsEmpty();
    const ESlateVisibility StatusVisibility = bHasStatus ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    if (StatusText)
    {
        StatusText->SetText(Entry.StatusText);
        StatusText->SetVisibility(StatusVisibility);
    }
    if (Border_Status)
    {
        Border_Status->SetVisibility(StatusVisibility);
    }
    ApplyStatusLook(Entry.bStatusPositive);

    ApplyRowLook(false, Entry.bIsLocalPlayer);
    SetRenderOpacity(Entry.bDimmed ? 0.5f : 1.f);
}

void UDDPlayerListRowWidget::SetEmpty()
{
    const UDDUIStyle* Style = UDDUIStyle::Get();

    PlayerNameText->SetText(LOCTEXT("EmptySlot", "빈 자리"));
    PlayerNameText->SetFont(MakeBodyFont(Style, PlayerNameText, 14, false));
    PlayerNameText->SetColorAndOpacity(FSlateColor(Style->TextSub));

    for (UWidget* Widget : { static_cast<UWidget*>(Img_Color.Get()), HostIcon.Get(),
        static_cast<UWidget*>(Border_Status.Get()), static_cast<UWidget*>(StatusText.Get()) })
    {
        if (Widget)
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    ApplyRowLook(true, false);
    SetRenderOpacity(1.f);
}

void UDDPlayerListRowWidget::ApplyRowLook(bool bEmpty, bool bLocalPlayer)
{
    if (!Border_Row)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();
    if (bEmpty)
    {
        // 빈 자리: 바탕 없이 흐린 테두리만
        Border_Row->SetBrush(Style->MakeOutlineBrush(GetEmptyOutlineColor(Style), 2.f, 12.f));
    }
    else
    {
        // 사람 있는 자리: 한 단계 밝은 칸, 나는 하늘색 테두리
        FSlateBrush Brush = Style->MakeRoundedBrush(Style->PanelRaised, 12.f);
        if (bLocalPlayer)
        {
            Brush.OutlineSettings.Color = FSlateColor(Style->Highlight);
        }
        Border_Row->SetBrush(Brush);
    }
    Border_Row->SetPadding(FMargin(10.f, 0.f));
}

void UDDPlayerListRowWidget::ApplyStatusLook(bool bPositive)
{
    const UDDUIStyle* Style = UDDUIStyle::Get();

    if (StatusText)
    {
        StatusText->SetFont(MakeBodyFont(Style, StatusText, 12, true));
        StatusText->SetColorAndOpacity(FSlateColor(bPositive ? Style->Background : Style->TextSub));
    }

    if (Border_Status)
    {
        // 준비: 하늘색 채움 / 대기 등: 흐린 테두리만
        Border_Status->SetBrush(bPositive
            ? Style->MakeRoundedBrush(Style->Highlight, 11.f)
            : Style->MakeOutlineBrush(Style->TextSub, 2.f, 11.f));
        Border_Status->SetPadding(FMargin(10.f, 1.f));
    }
}

#undef LOCTEXT_NAMESPACE