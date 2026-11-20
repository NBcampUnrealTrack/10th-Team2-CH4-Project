#include "System/DDGameInstance.h"
#include "System/DDMatchTravelSubsystem.h"   
#include "Combat/DDCombatTypes.h"
#include "Combat/CombatEquipmentInterface.h"
#include "Combat/CombatComponent.h"
#include "Combat/ArmorComponent.h"
#include "GameFramework/PlayerState.h"
#include "Engine/DataTable.h"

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


const FDDWeaponRow* UDDGameInstance::FindWeaponRow(FName WeaponId) const 
{
    const UDataTable* Table = WeaponTable.LoadSynchronous();
    return Table ? Table->FindRow<FDDWeaponRow>(WeaponId, TEXT("FindWeaponRow"), false) : nullptr;
}

const FDDArmorRow* UDDGameInstance::FindArmorRow(FName ArmorId) const
{
    const UDataTable* Table = ArmorTable.LoadSynchronous();
    return Table ? Table->FindRow<FDDArmorRow>(ArmorId, TEXT("FindArmorRow"), false) : nullptr;
}

FString UDDGameInstance::GetLoadoutKey(const APlayerState* PlayerState) const
{
    // 서준님 키와 같은 규칙 사용 (함수가 static이면 UDDMatchTravelSubsystem::GetParticipantKey로 바로)
    const UDDMatchTravelSubsystem* Travel = GetSubsystem<UDDMatchTravelSubsystem>();
    return Travel ? Travel->GetParticipantKey(PlayerState) : FString();
}

void UDDGameInstance::SaveLoadout(const APlayerState* PlayerState, FName WeaponId, FName ArmorId)
{
    const FString Key = GetLoadoutKey(PlayerState);
    if (Key.IsEmpty())
    {
        return;
    }

    FDDEquipmentLoadout& Loadout = SavedLoadouts.FindOrAdd(Key);
    Loadout.WeaponId = WeaponId;
    Loadout.ArmorId = ArmorId;
}

bool UDDGameInstance::FindLoadout(const APlayerState* PlayerState, FDDEquipmentLoadout& OutLoadout) const
{
    const FDDEquipmentLoadout* Found = SavedLoadouts.Find(GetLoadoutKey(PlayerState));
    if (!Found)
    {
        return false;
    }

    OutLoadout = *Found;
    return true;
}

bool UDDGameInstance::ApplySavedLoadout(APawn* Pawn) const
{
    if (!Pawn || !Pawn->HasAuthority())
    {
        return false;
    }

    FDDEquipmentLoadout Loadout;
    if (!FindLoadout(Pawn->GetPlayerState(), Loadout))
    {
        Loadout.WeaponId = DefaultWeaponId;
        Loadout.ArmorId = DefaultArmorId;
    }

    return ApplyEquipment(Pawn, Loadout.WeaponId, Loadout.ArmorId);
}

bool UDDGameInstance::ApplyEquipment(APawn* Pawn, FName WeaponId, FName ArmorId)
{
    if (!Pawn || !Pawn->HasAuthority())
    {
        return false;
    }

    if (!Pawn || !Pawn->Implements<UCombatEquipmentInterface>())
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDGameInstance] %s 는 장비 인터페이스가 없습니다"), *GetNameSafe(Pawn));
        return false;
    }

    //const bool bApplied = ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Pawn, WeaponId, ArmorId);
    //if (!bApplied)
    //{
    //    UE_LOG(LogTemp, Warning, TEXT("[DDGameInstance] 장비 적용 실패 Weapon=%s Armor=%s"),
    //        *WeaponId.ToString(), *ArmorId.ToString());
    //}
    
    if (!Pawn->HasActorBegunPlay())
    {
        TWeakObjectPtr<APawn> WeakPawn(Pawn);
        Pawn->GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateLambda([WeakPawn, WeaponId, ArmorId]()
        {
            if (APawn* ValidPawn = WeakPawn.Get())
            {
                ApplyEquipment(ValidPawn, WeaponId, ArmorId);
            }
        }));
        UE_LOG(LogTemp, Log, TEXT("[DDGameInstance] %s BeginPlay 전 → 다음 틱에 적용"), *GetNameSafe(Pawn));
        return true;
    }

    const bool bApplied = ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Pawn, WeaponId, ArmorId);
    UE_LOG(LogTemp, Log, TEXT("[DDGameInstance] 장비 적용 %s: %s Weapon=%s Armor=%s"),
        bApplied ? TEXT("성공") : TEXT("실패"), *GetNameSafe(Pawn), *WeaponId.ToString(), *ArmorId.ToString());
    return bApplied;
}

bool UDDGameInstance::IsValidWeaponId(FName WeaponId) const
{
    const FDDWeaponRow* Row = FindWeaponRow(WeaponId);
    return Row && UCombatComponent::ValidateWeapon(*Row);
}

bool UDDGameInstance::IsValidArmorId(FName ArmorId) const
{
    const FDDArmorRow* Row = FindArmorRow(ArmorId);
    return Row && UArmorComponent::ValidateArmor(*Row);
}