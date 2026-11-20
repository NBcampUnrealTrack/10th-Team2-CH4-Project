#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDResultPlayerRowWidget.generated.h"

class UBorder;
class UTextBlock;

// 결과 순위 한 줄: [순위] [이름] [킬] [순위 점수] [합계]
//   라운드 결과: 다섯 칸 모두 / 최종 결과: 순위 · 이름 · 합계 (점수 칸에 INDEX_NONE을 넘기면 그 칸을 접음)
// 1위는 노랑, 나는 하늘 테두리, 연결 끊김은 흐리게.
UCLASS(Abstract)
class DONTDROP_API UDDResultPlayerRowWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    void SetPlayer(int32 Rank, const FString& PlayerName, bool bDisconnected, bool bIsLocalPlayer);

    /** INDEX_NONE인 칸은 숨긴다 (SizeBox로 감싸 두었으면 SizeBox째 접어서 열이 어긋나지 않게) */
    void SetScores(int32 KillScore, int32 RoundScore, int32 TotalScore);

protected:
    virtual void NativePreConstruct() override;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Row;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RankText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PlayerNameText;

    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> KillScoreText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> RoundScoreText;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> TotalScoreText;

private:
    static void SetScoreColumn(UTextBlock* Text, int32 Value);
};