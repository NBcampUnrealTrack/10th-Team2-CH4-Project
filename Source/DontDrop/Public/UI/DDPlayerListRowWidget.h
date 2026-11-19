#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDUITypes.h"
#include "DDPlayerListRowWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;

// 플레이어 목록 한 줄: 색 동그라미 | 이름 | 호스트 왕관 | 상태 배지. 빈 자리 표시도 가능.
// 로비, HUD, 관전에서 같이 쓰므로 이름 칸 외에는 모두 선택(Optional) — WBP마다 필요한 것만 놓는다.
UCLASS(Abstract)
class DONTDROP_API UDDPlayerListRowWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    void SetEntry(const FDDPlayerListEntry& Entry);
    void SetEmpty();   // "빈 자리"

protected:
    virtual void NativePreConstruct() override;   // 글꼴, 미리보기

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerNameText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UWidget> HostIcon;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> StatusText;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Row;      // 줄 바탕
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UImage> Img_Color;        // 색 동그라미
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Status;   // 상태 배지 바탕

private:
    void ApplyRowLook(bool bEmpty, bool bLocalPlayer);
    void ApplyStatusLook(bool bPositive);
};