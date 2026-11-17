#pragma once

#include "CoreMinimal.h"
#include "AdvancedFriendsGameInstance.h"
#include "FindSessionsCallbackProxy.h"
#include "DDGameInstance.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDCreateSessionComplete, bool /*bSuccess*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnDDFindSessionsComplete, bool /*bSuccess*/, const TArray<FBlueprintSessionResult>& /*Results*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDDJoinSessionComplete, bool /*bSuccess*/);

struct FDDWeaponRow;
struct FDDArmorRow;
class UDataTable;

USTRUCT()
struct FDDEquipmentLoadout
{
    GENERATED_BODY()

    UPROPERTY() FName WeaponId;
    UPROPERTY() FName ArmorId;
};


UCLASS()
class DONTDROP_API UDDGameInstance : public UAdvancedFriendsGameInstance
{
	GENERATED_BODY()
	
public:
    // ---------- UI가 부르는 요청 ----------
    void RequestCreateSession(const FString& RoomName);
    void RequestFindSessions();
    void RequestJoinSession(const FBlueprintSessionResult& SessionResult);
    void CancelPendingRequest();   // 취소: 이후 도착하는 결과 무시

    // ---------- BP가 부르는 결과 보고 ----------
    // 반환값이 false면 취소된 요청 → BP는 로비로 가지 말고 Destroy Session
    UFUNCTION(BlueprintCallable, Category = "DD|Session")
    bool ReportCreateSessionResult(bool bSuccess);

    UFUNCTION(BlueprintCallable, Category = "DD|Session")
    void ReportFindSessionsResult(bool bSuccess, const TArray<FBlueprintSessionResult>& Results);

    UFUNCTION(BlueprintCallable, Category = "DD|Session")
    void ReportJoinSessionResult(bool bSuccess);

    // ---------- UI가 구독하는 결과 알림 ----------
    FOnDDCreateSessionComplete OnCreateSessionComplete;
    FOnDDFindSessionsComplete OnFindSessionsComplete;
    FOnDDJoinSessionComplete OnJoinSessionComplete;

    // ---------- 세션 설정값 (BP에서 읽기 전용) ----------
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Session")
    FName SessionFilterKey = TEXT("TEAM_KEY");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Session")
    FString SessionFilterValue = TEXT("DD");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Session")
    FName RoomNameKey = TEXT("ROOM_NAME");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Session")
    int32 MaxPlayers = 8;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Session")
    FName LobbyLevelName = TEXT("L_Lobby");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Session")
    FName GameLevelName = TEXT("Lvl_ThirdPerson");

public:
    void RequestLeaveSession();   // 세션 정리 후 메인 레벨로

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Session")
    FName MainMenuLevelName = TEXT("L_MainMenu"); 

public:
    // ---------- 장비 (규동님 데이터 테이블) ----------
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Equipment")
    TSoftObjectPtr<UDataTable> WeaponTable;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Equipment")
    TSoftObjectPtr<UDataTable> ArmorTable;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Equipment")
    FName DefaultWeaponId = TEXT("Bat");

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "DD|Equipment")
    FName DefaultArmorId = TEXT("Medium");

    const FDDWeaponRow* FindWeaponRow(FName WeaponId) const;   // 없으면 nullptr
    const FDDArmorRow* FindArmorRow(FName ArmorId) const;

public:
    // 서버 전용. 참가자 키 기준으로 장비 저장, 조회
    void SaveLoadout(const APlayerState* PlayerState, FName WeaponId, FName ArmorId);
    bool FindLoadout(const APlayerState* PlayerState, FDDEquipmentLoadout& OutLoadout) const;

    // 게임 레벨에서 서준님이 부를 함수. 저장된 장비(없으면 기본 장비)를 입힘
    bool ApplySavedLoadout(APawn* Pawn) const;

    // 인터페이스 호출 공용 함수 (로비 PlayerState도 이걸 씀)
    static bool ApplyEquipment(APawn* Pawn, FName WeaponId, FName ArmorId);

    bool IsValidWeaponId(FName WeaponId) const;
    bool IsValidArmorId(FName ArmorId) const;

protected:
    // ---------- BP에서 세션 노드로 채울 이벤트 ----------
    UFUNCTION(BlueprintImplementableEvent, Category = "DD|Session", meta = (DisplayName = "On Request Create Session"))
    void BP_RequestCreateSession(const FString& RoomName);

    UFUNCTION(BlueprintImplementableEvent, Category = "DD|Session", meta = (DisplayName = "On Request Find Sessions"))
    void BP_RequestFindSessions();

    UFUNCTION(BlueprintImplementableEvent, Category = "DD|Session", meta = (DisplayName = "On Request Join Session"))
    void BP_RequestJoinSession(const FBlueprintSessionResult& SessionResult);

    UFUNCTION(BlueprintImplementableEvent, Category = "DD|Session", meta = (DisplayName = "On Request Leave Session"))
    void BP_RequestLeaveSession();

private:
    bool bRequestCancelled = false;

    FString GetLoadoutKey(const APlayerState* PlayerState) const;

    UPROPERTY()
    TMap<FString, FDDEquipmentLoadout> SavedLoadouts;
};
