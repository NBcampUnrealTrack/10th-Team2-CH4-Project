#include "System/DDGameInstance.h"

void UDDGameInstance::RequestCreateSession(const FString& RoomName)
{
    bRequestCancelled = false;
    BP_RequestCreateSession(RoomName);
}

void UDDGameInstance::RequestFindSessions()
{
    bRequestCancelled = false;
    BP_RequestFindSessions();
}

void UDDGameInstance::RequestJoinSession(const FBlueprintSessionResult& SessionResult)
{
    bRequestCancelled = false;
    BP_RequestJoinSession(SessionResult);
}

void UDDGameInstance::CancelPendingRequest()
{
    bRequestCancelled = true;
}

bool UDDGameInstance::ReportCreateSessionResult(bool bSuccess)
{
    if (bRequestCancelled)
    {
        UE_LOG(LogTemp, Log, TEXT("[DDGameInstance::ReportCreateSessionResult] Ignored (cancelled)"));
        return false;
    }

    OnCreateSessionComplete.Broadcast(bSuccess);
    return bSuccess;
}

void UDDGameInstance::ReportFindSessionsResult(bool bSuccess, const TArray<FBlueprintSessionResult>& Results)
{
    if (bRequestCancelled)
    {
        return;
    }
    OnFindSessionsComplete.Broadcast(bSuccess, Results);
}

void UDDGameInstance::ReportJoinSessionResult(bool bSuccess)
{
    if (bRequestCancelled)
    {
        return;
    }
    OnJoinSessionComplete.Broadcast(bSuccess);
}

void UDDGameInstance::RequestLeaveSession()
{
    bRequestCancelled = true;   // 진행 중이던 생성 / 참가 결과는 무시
    BP_RequestLeaveSession();
}
