//#pragma once
//
//#include "CoreMinimal.h"
//#include "UI/DDBaseWidget.h"
//#include "DDResultTeamPanelWidget.generated.h"
//
//class UTextBlock;
//class UPanelWidget;
//class UDDResultPlayerRowWidget;
//
//UCLASS(Abstract)
//class DONTDROP_API UDDResultTeamPanelWidget : public UDDBaseWidget
//{
//	GENERATED_BODY()
//
//public:
//    void SetTeamResult(const FText& ResultText);                  // "팀1 - 승리" 등
//    void ClearPlayers();                                          // 줄 모두 지우기
//    void AddPlayer(int32 Rank, const FString& PlayerName, bool bDisconnected);// 줄 하나 추가
//
//protected:
//    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TeamResultText;
//    UPROPERTY(meta = (BindWidget)) TObjectPtr<UPanelWidget> PlayerListPanel;
//
//    // WBP의 Class Defaults에서 WBP_ResultPlayerRow 지정
//    UPROPERTY(EditDefaultsOnly, Category = "Result")
//    TSubclassOf<UDDResultPlayerRowWidget> PlayerRowClass;
//};