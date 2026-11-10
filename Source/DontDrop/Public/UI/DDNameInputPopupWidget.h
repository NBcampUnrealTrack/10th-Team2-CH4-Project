#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDUITypes.h"
#include "DDNameInputPopupWidget.generated.h"

class UTextBlock;
class UButton;
class UEditableTextBox;

UCLASS(Abstract)
class DONTDROP_API UDDNameInputPopupWidget : public UDDBaseWidget
{
	GENERATED_BODY()
	

public:
    void SetMode(EDDNameInputMode NewMode);   // 모드에 맞게 화면 구성

protected:
    virtual void NativeOnInitialized() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> CloseButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> RoomNameRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> RoomNameInputBox;
    //UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> IpRow;
    //UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> IpInputBox;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> NameInputBox;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> ConfirmButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ConfirmText;

private:
    void ResetInputs();            // 입력 칸 초기화 (B 단계: 마지막 이름 채우기)
    void UpdateConfirmButton();    // 이름이 유효할 때만 확인 활성화
    //static bool IsValidIPv4(const FString& Address);

    UFUNCTION()
    void HandleNameChanged(const FText& Text);

    UFUNCTION()
    void HandleConfirmClicked();

    UFUNCTION()
    void HandleCloseClicked();

    EDDNameInputMode Mode = EDDNameInputMode::Create;
    static constexpr int32 MaxNameLength = 10;
};
