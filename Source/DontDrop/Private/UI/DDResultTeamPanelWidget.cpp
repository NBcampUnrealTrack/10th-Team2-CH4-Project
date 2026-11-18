//#include "UI/DDResultTeamPanelWidget.h"
//#include "UI/DDResultPlayerRowWidget.h"
//#include "Components/TextBlock.h"
//#include "Components/PanelWidget.h"
//
//void UDDResultTeamPanelWidget::SetTeamResult(const FText& ResultText)
//{
//    TeamResultText->SetText(ResultText);
//}
//
//void UDDResultTeamPanelWidget::ClearPlayers()
//{
//    PlayerListPanel->ClearChildren();   // 디자이너 미리보기 줄도 함께 제거
//}
//
//void UDDResultTeamPanelWidget::AddPlayer(int32 Rank, const FString& PlayerName, bool bDisconnected)
//{
//    UDDResultPlayerRowWidget* Row = CreateWidget<UDDResultPlayerRowWidget>(this, PlayerRowClass);
//    if (!Row)
//    {
//        UE_LOG(LogTemp, Warning, TEXT("[ResultTeamPanel::AddPlayer] PlayerRowClass not set"));
//        return;
//    }
//
//    Row->SetPlayer(Rank, PlayerName, bDisconnected);
//    PlayerListPanel->AddChild(Row);
//}