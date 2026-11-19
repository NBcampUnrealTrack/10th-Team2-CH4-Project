#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDHUDWidget.generated.h"

class UBorder;
class UTextBlock;
class UDDPlayerListWidget;
class ADDGameState;
struct FMatchStateData;
struct FDDKillLogEntry;

// 인게임 HUD: 플레이어 목록 + 위 가운데 생존자 수 + 탈락 배너.
// 낙사 알림(킬피드)은 WBP_KillFeed를 같은 화면에 놓으면 스스로 구독한다.
UCLASS(Abstract)
class DONTDROP_API UDDHUDWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativePreConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void BindData() override;
    virtual void UnbindData() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UDDPlayerListWidget> PlayerList;

    // 위 가운데: "생존 5 / 8"
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Alive;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> AliveCountText;

    // 탈락 배너: "구름빵 탈락!" (다른 사람이 떨어질 때)
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UBorder> Border_Banner;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> BannerText;

    /** 배너가 보이는 시간 (마지막 BannerFadeDuration 동안 사라짐) */
    UPROPERTY(EditDefaultsOnly, Category = "HUD|Banner", meta = (ClampMin = "0.3", Units = "s"))
    float BannerDuration = 1.6f;

    UPROPERTY(EditDefaultsOnly, Category = "HUD|Banner", meta = (ClampMin = "0.0", Units = "s"))
    float BannerFadeDuration = 0.3f;

    /** 등장할 때 이 크기에서 1.0으로 (0.2초) */
    UPROPERTY(EditDefaultsOnly, Category = "HUD|Banner", meta = (ClampMin = "1.0"))
    float BannerPunchScale = 1.4f;

private:
    void HandleMatchStateChanged(const FMatchStateData& MatchData);
    void RefreshPlayers(const FMatchStateData& MatchData);
    void HandleKillLogAdded(const FDDKillLogEntry& Entry);
    void ShowBanner(const FText& Message);
    int32 GetLocalPlayerId() const;

    TWeakObjectPtr<ADDGameState> CachedGameState;
    FDelegateHandle MatchStateHandle;
    FDelegateHandle KillLogHandle;

    float BannerElapsed = 0.f;
    bool bBannerActive = false;
};