#pragma once

#include "CoreMinimal.h"
#include "UI/DDPopupWidget.h"
#include "UI/DDUITypes.h"
#include "Types/SlateEnums.h"
#include "DDNameInputPopupWidget.generated.h"

class UBorder;
class UTextBlock;
class UEditableTextBox;
class UDDButtonWidget;

// 정보 입력 팝업 (방 만들기 / 방 참가). 제목, 닫기 버튼, ESC, 바깥 클릭은 틀(Frame)이 처리한다.
UCLASS(Abstract)
class DONTDROP_API UDDNameInputPopupWidget : public UDDPopupWidget
{
    GENERATED_BODY()

public:
    void SetMode(EDDNameInputMode NewMode);   // 모드에 맞게 화면 구성

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativePreConstruct() override;   // 입력 칸 테두리 모양

    // 닉네임
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Name;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> NameInputBox;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameCountText;   // "3 / 10"
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameErrorText;   // "닉네임을 입력해 주세요"

    // 방 이름 (만들기 모드만)
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> RoomNameRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_RoomName;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> RoomNameInputBox;

    // 버튼
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> CancelButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDButtonWidget> ConfirmButton;

private:
    void ResetInputs();            // 입력 칸 초기화 (B 단계: 마지막 이름 채우기)
    void UpdateNameState();        // 글자 수, 에러 문구, 테두리 색 갱신
    FString GetTrimmedName() const;

    /** 입력 칸 둥근 테두리. 바탕은 어둡게, 외곽선 색으로 상태 표시 */
    void ApplyInputBorder(UBorder* InputBorder, const FLinearColor& OutlineColor) const;

    UFUNCTION()
    void HandleNameChanged(const FText& Text);

    /** Enter = 확인, ESC = 닫기 (입력 칸이 ESC를 먼저 받는 경우 대비) */
    UFUNCTION()
    void HandleTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);

    UFUNCTION()
    void HandleConfirmClicked();

    UFUNCTION()
    void HandleCancelClicked();

    EDDNameInputMode Mode = EDDNameInputMode::Create;
    bool bShowNameError = false;   // 확인을 눌렀는데 이름이 비었을 때만 에러 표시
    static constexpr int32 MaxNameLength = 10;
};