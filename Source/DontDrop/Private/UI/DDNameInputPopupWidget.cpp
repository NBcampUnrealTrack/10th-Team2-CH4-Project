#include "UI/DDNameInputPopupWidget.h"
#include "UI/DDUISubsystem.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"

#define LOCTEXT_NAMESPACE "DDNameInputPopup"

void UDDNameInputPopupWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    NameInputBox->OnTextChanged.AddDynamic(this, &UDDNameInputPopupWidget::HandleNameChanged);
    ConfirmButton->OnClicked.AddDynamic(this, &UDDNameInputPopupWidget::HandleConfirmClicked);
    CloseButton->OnClicked.AddDynamic(this, &UDDNameInputPopupWidget::HandleCloseClicked);
}
 
void UDDNameInputPopupWidget::SetMode(EDDNameInputMode NewMode)
{
    Mode = NewMode;
    const bool bIsCreate = (Mode == EDDNameInputMode::Create);

    TitleText->SetText(bIsCreate ? LOCTEXT("CreateTitle", "게임 생성") : LOCTEXT("JoinTitle", "게임 참가"));
    ConfirmText->SetText(bIsCreate ? LOCTEXT("CreateConfirm", "게임 만들기") : LOCTEXT("JoinConfirm", "게임 참가"));

    RoomNameRow->SetVisibility(bIsCreate ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    //IpRow->SetVisibility(bIsCreate ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);

    ResetInputs();
}

void UDDNameInputPopupWidget::ResetInputs()
{
    RoomNameInputBox->SetText(FText::GetEmpty());
    //IpInputBox->SetText(FText::GetEmpty());
    NameInputBox->SetText(FText::GetEmpty());   // B 단계: 여기서 마지막으로 쓴 이름을 넣음
    UpdateConfirmButton();
}

void UDDNameInputPopupWidget::UpdateConfirmButton()
{
    const FString Name = NameInputBox->GetText().ToString().TrimStartAndEnd();
    ConfirmButton->SetIsEnabled(!Name.IsEmpty());
}

void UDDNameInputPopupWidget::HandleNameChanged(const FText& Text)
{
    const FString Name = Text.ToString();
    if (Name.Len() > MaxNameLength)
    {
        NameInputBox->SetText(FText::FromString(Name.Left(MaxNameLength)));
    }
    UpdateConfirmButton();
}

void UDDNameInputPopupWidget::HandleConfirmClicked()
{
    UDDUISubsystem* UISubsystem = GetUISubsystem();
    if (!UISubsystem)
    {
        return;
    }

    // 지금은 Steam 이름을 사용 (나중에 Server RPC로 이 이름 적용)
    const FString PlayerName = NameInputBox->GetText().ToString().TrimStartAndEnd();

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

    //UE_LOG(LogTemp, Log, TEXT("[NameInputPopup::Confirm] Join (TODO: session list)"));
    UISubsystem->CloseTopPopup();
    UISubsystem->ShowPopup(EDDPopup::SessionList);
}

void UDDNameInputPopupWidget::HandleCloseClicked()
{
    if (UDDUISubsystem* UISubsystem = GetUISubsystem())
    {
        UISubsystem->CloseTopPopup();
    }
}

//bool UDDNameInputPopupWidget::IsValidIPv4(const FString& Address)
//{
//    // "192.168.0.10" 또는 "192.168.0.10:7777"
//    FString Host = Address;
//    FString Port;
//    if (Address.Split(TEXT(":"), &Host, &Port))
//    {
//        if (Port.IsEmpty() || Port.Len() > 5)
//        {
//            return false;
//        }
//        for (const TCHAR Character : Port)
//        {
//            if (!FChar::IsDigit(Character))
//            {
//                return false;
//            }
//        }
//        if (FCString::Atoi(*Port) > 65535)
//        {
//            return false;
//        }
//    }
//
//    TArray<FString> Parts;
//    Host.ParseIntoArray(Parts, TEXT("."), false);
//    if (Parts.Num() != 4)
//    {
//        return false;
//    }
//
//    for (const FString& Part : Parts)
//    {
//        if (Part.IsEmpty() || Part.Len() > 3)
//        {
//            return false;
//        }
//        for (const TCHAR Character : Part)
//        {
//            if (!FChar::IsDigit(Character))
//            {
//                return false;
//            }
//        }
//        if (FCString::Atoi(*Part) > 255)
//        {
//            return false;
//        }
//    }
//    return true;
//}

#undef LOCTEXT_NAMESPACE