#include "UI/DDNameInputPopupWidget.h"
#include "UI/DDPopupFrameWidget.h"
#include "UI/DDButtonWidget.h"
#include "UI/DDUISubsystem.h"
#include "UI/DDUIStyle.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/EditableTextBox.h"

#define LOCTEXT_NAMESPACE "DDNameInputPopup"

void UDDNameInputPopupWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();   // Frame 닫기 연결 (UDDPopupWidget)

    NameInputBox->OnTextChanged.AddDynamic(this, &UDDNameInputPopupWidget::HandleNameChanged);
    NameInputBox->OnTextCommitted.AddDynamic(this, &UDDNameInputPopupWidget::HandleTextCommitted);
    RoomNameInputBox->OnTextCommitted.AddDynamic(this, &UDDNameInputPopupWidget::HandleTextCommitted);
    ConfirmButton->OnClicked.AddDynamic(this, &UDDNameInputPopupWidget::HandleConfirmClicked);
    CancelButton->OnClicked.AddDynamic(this, &UDDNameInputPopupWidget::HandleCancelClicked);

    // 열리면 바로 닉네임을 칠 수 있게
    if (Frame)
    {
        Frame->SetInitialFocusTarget(NameInputBox);
    }
}

void UDDNameInputPopupWidget::NativePreConstruct()
{
    Super::NativePreConstruct();

    // 디자이너 미리보기에서도 테두리가 보이도록
    if (Border_RoomName)
    {
        const UDDUIStyle* Style = UDDUIStyle::Get();
        ApplyInputBorder(Border_RoomName, FMath::Lerp(Style->PanelRaised, FLinearColor::White, 0.1f));
    }
    if (NameInputBox && NameCountText && NameErrorText && Border_Name)
    {
        UpdateNameState();
    }
}

void UDDNameInputPopupWidget::SetMode(EDDNameInputMode NewMode)
{
    Mode = NewMode;
    const bool bIsCreate = (Mode == EDDNameInputMode::Create);

    if (Frame)
    {
        Frame->SetTitle(bIsCreate ? LOCTEXT("CreateTitle", "방 만들기") : LOCTEXT("JoinTitle", "방 참가"));
    }
    ConfirmButton->SetLabel(bIsCreate ? LOCTEXT("CreateConfirm", "만들기") : LOCTEXT("JoinConfirm", "방 찾기"));

    RoomNameRow->SetVisibility(bIsCreate ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    ResetInputs();
}

void UDDNameInputPopupWidget::ResetInputs()
{
    RoomNameInputBox->SetText(FText::GetEmpty());
    NameInputBox->SetText(FText::GetEmpty());   // B 단계: 여기서 마지막으로 쓴 이름을 넣음
    bShowNameError = false;
    UpdateNameState();
}

FString UDDNameInputPopupWidget::GetTrimmedName() const
{
    return NameInputBox->GetText().ToString().TrimStartAndEnd();
}

void UDDNameInputPopupWidget::UpdateNameState()
{
    const UDDUIStyle* Style = UDDUIStyle::Get();
    const int32 Length = NameInputBox->GetText().ToString().Len();
    const bool bHasName = !GetTrimmedName().IsEmpty();

    // 이름을 다시 쓰기 시작하면 에러는 사라진다
    if (bHasName)
    {
        bShowNameError = false;
    }

    // 글자 수: 꽉 차면 노랑
    NameCountText->SetText(FText::Format(LOCTEXT("NameCount", "{0} / {1}"),
        FText::AsNumber(Length), FText::AsNumber(MaxNameLength)));
    NameCountText->SetColorAndOpacity(FSlateColor(Length >= MaxNameLength ? Style->Accent : Style->TextSub));

    // 에러 문구: 코랄을 조금 밝게 (어두운 패널 위에서 읽히도록)
    const FDDButtonColors* DangerColors = Style->ButtonColors.Find(EDDButtonStyle::Danger);
    const FLinearColor Danger = DangerColors ? DangerColors->Fill : FLinearColor::Red;
    NameErrorText->SetColorAndOpacity(FSlateColor(FMath::Lerp(Danger, FLinearColor::White, 0.25f)));
    NameErrorText->SetVisibility(bShowNameError ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

    // 테두리: 에러 = 코랄, 입력됨 = 하늘, 비어 있음 = 흐린 남색
    FLinearColor Outline = FMath::Lerp(Style->PanelRaised, FLinearColor::White, 0.1f);
    if (bShowNameError)
    {
        Outline = Danger;
    }
    else if (bHasName)
    {
        Outline = Style->Highlight;
    }
    ApplyInputBorder(Border_Name, Outline);
}

void UDDNameInputPopupWidget::ApplyInputBorder(UBorder* InputBorder, const FLinearColor& OutlineColor) const
{
    if (!InputBorder)
    {
        return;
    }

    const UDDUIStyle* Style = UDDUIStyle::Get();
    FSlateBrush Brush = Style->MakeRoundedBrush(Style->Background, 14.f);
    Brush.OutlineSettings.Color = FSlateColor(OutlineColor);
    InputBorder->SetBrush(Brush);
    InputBorder->SetPadding(FMargin(4.f));
}

void UDDNameInputPopupWidget::HandleNameChanged(const FText& Text)
{
    const FString Name = Text.ToString();
    if (Name.Len() > MaxNameLength)
    {
        NameInputBox->SetText(FText::FromString(Name.Left(MaxNameLength)));
    }
    UpdateNameState();
}

void UDDNameInputPopupWidget::HandleTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
    if (CommitMethod == ETextCommit::OnEnter)
    {
        HandleConfirmClicked();
    }
    else if (CommitMethod == ETextCommit::OnCleared)
    {
        // 입력 칸에 포커스가 있을 때 ESC는 입력 칸이 먼저 받는다 → 여기서 닫기
        RequestClose();
    }
}

void UDDNameInputPopupWidget::HandleConfirmClicked()
{
    UDDUISubsystem* UISubsystem = GetUISubsystem();
    if (!UISubsystem)
    {
        return;
    }

    // 버튼을 막아 두는 대신, 누르면 이유를 보여준다
    const FString PlayerName = GetTrimmedName();
    if (PlayerName.IsEmpty())
    {
        bShowNameError = true;
        UpdateNameState();
        NameInputBox->SetKeyboardFocus();
        return;
    }

    // 지금은 Steam 이름을 사용 (나중에 Server RPC로 이 이름 적용)
    if (Mode == EDDNameInputMode::Create)
    {
        FString RoomName = RoomNameInputBox->GetText().ToString().TrimStartAndEnd();
        if (RoomName.IsEmpty())
        {
            RoomName = FString::Printf(TEXT("%s의 방"), *PlayerName);
        }

        UISubsystem->CloseTopPopup();
        UISubsystem->StartCreateSession(RoomName);
        return;
    }

    UISubsystem->CloseTopPopup();
    UISubsystem->ShowPopup(EDDPopup::SessionList);
}

void UDDNameInputPopupWidget::HandleCancelClicked()
{
    RequestClose();
}

#undef LOCTEXT_NAMESPACE