#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "UI/DDUITypes.h"
#include "DDPlayerListWidget.generated.h"

class UBorder;
class UPanelWidget;
class UDDPlayerListRowWidget;

// 플레이어 목록 (로비, HUD, 관전 공통). 줄은 재사용하고, 필요하면 빈 자리 줄도 채운다.
UCLASS(Abstract)
class DONTDROP_API UDDPlayerListWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    void SetEntries(const TArray<FDDPlayerListEntry>& Entries);

    /** 사람 수가 이보다 적으면 나머지를 "빈 자리"로 채운다 (로비: 최대 인원, 0이면 빈 자리 없음) */
    void SetEmptySlotCount(int32 InCount) { EmptySlotCount = FMath::Max(0, InCount); }

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativePreConstruct() override;   // 바탕 판 모양

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> RowPanel;

    /** 목록 전체 바탕 판 (선택). 로비처럼 게임 화면 위에 얹을 때 */
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_List;

    // WBP의 Class Defaults에서 WBP_PlayerListRow 지정
    UPROPERTY(EditDefaultsOnly, Category = "PlayerList")
    TSubclassOf<UDDPlayerListRowWidget> RowClass;

    /** 줄 사이 간격 */
    UPROPERTY(EditDefaultsOnly, Category = "PlayerList", meta = (ClampMin = "0"))
    float RowSpacing = 8.f;

    UPROPERTY(EditAnywhere, Category = "PlayerList", meta = (ClampMin = "0"))
    int32 EmptySlotCount = 0;

private:
    UPROPERTY()
    TArray<TObjectPtr<UDDPlayerListRowWidget>> Rows;
};