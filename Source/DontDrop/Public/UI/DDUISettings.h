#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UI/DDUITypes.h"
#include "DDUISettings.generated.h"

class UDDBaseWidget;
class UInputMappingContext;
class UInputAction;
class UDDUIStyle;
class UDDNameplateWidget; 
//class UDDEventBannerWidjet;


UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "DD UI"))
class DONTDROP_API UDDUISettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UDDUISettings();

    // 화면별 WBP
    UPROPERTY(Config, EditAnywhere, Category = "Widget")
    TMap<EDDScreen, TSoftClassPtr<UDDBaseWidget>> ScreenWidgetClasses;

    // 팝업별 WBP
    UPROPERTY(Config, EditAnywhere, Category = "Widget")
    TMap<EDDPopup, TSoftClassPtr<UDDBaseWidget>> PopupWidgetClasses;

    UPROPERTY(Config, EditAnywhere, Category = "Style")
    TSoftObjectPtr<UDDUIStyle> UIStyle;

    // 알림 배너 WBP (추후 구현 후 주석 해제 예정)
    // UPROPERTY(Config, EditAnywhere, Category = "Widget")
    // TSoftClassPtr<UDDEventBannerWidget> EventBannerClass;

    UPROPERTY(Config, EditAnywhere, Category = "ZOrder")
    int32 HUDZOrder = 0;

    UPROPERTY(Config, EditAnywhere, Category = "ZOrder")
    int32 ScreenZOrder = 10;

    UPROPERTY(Config, EditAnywhere, Category = "ZOrder")
    int32 OverlayZOrder = 20;

    UPROPERTY(Config, EditAnywhere, Category = "ZOrder")
    int32 BannerZOrder = 30;

    UPROPERTY(Config, EditAnywhere, Category = "ZOrder")
    int32 PopupZOrder = 40;

    // 메인 레벨
    UPROPERTY(Config, EditAnywhere, Category = "Level")
    TSoftObjectPtr<UWorld> MainMenuLevel;

    // UI 전용 입력
    UPROPERTY(Config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputMappingContext> UIMappingContext;

    UPROPERTY(Config, EditAnywhere, Category = "Input")
    int32 UIMappingPriority = 1;   // 팀 IMC(0)보다 높게

    UPROPERTY(Config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> MenuAction;

    UPROPERTY(Config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> EquipmentAction;

    UPROPERTY(Config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> ReadyAction;

    // 캐릭터 머리 위 이름표 WBP (UDDNameplateComponent가 사용)
    UPROPERTY(Config, EditAnywhere, Category = "Widget")
    TSoftClassPtr<UDDNameplateWidget> NameplateWidgetClass;

};