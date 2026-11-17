// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDResultWidget.generated.h"

class UTextBlock;
class UDDResultTeamPanelWidget;
class ADDGameState;
struct FMatchStateData;

UCLASS(Abstract)
class DONTDROP_API UDDResultWidget : public UDDBaseWidget
{
	GENERATED_BODY()
	
protected:
    virtual void BindData() override;     // 결과 표시 + 갱신 구독 + 카운트다운 시작
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDResultTeamPanelWidget> Team1Panel;   // 개인전: 순위 패널
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDResultTeamPanelWidget> Team2Panel;   // 개인전: 숨김
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CountdownText;

private:
    void ApplyResult(const FMatchStateData& MatchData);
    void HandleMatchStateChanged(const FMatchStateData& MatchData);
    void UpdateCountdown();

    TWeakObjectPtr<ADDGameState> CachedGameState;
    FDelegateHandle MatchStateHandle;
    FTimerHandle CountdownTimerHandle;
};
