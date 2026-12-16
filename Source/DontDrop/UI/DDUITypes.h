#pragma once

#include "CoreMinimal.h"
#include "DDUITypes.generated.h"

// 화면 레이어: 한 번에 하나만 열림
UENUM(BlueprintType)
enum class EDDScreen : uint8
{
    None        UMETA(DisplayName = "없음"),
    Main        UMETA(DisplayName = "메인"),
    Connecting  UMETA(DisplayName = "접속 대기"),
    Lobby       UMETA(DisplayName = "로비"),
    Waiting     UMETA(DisplayName = "도착 대기"),
    InGame      UMETA(DisplayName = "인게임 HUD"),
    Spectate    UMETA(DisplayName = "관전"),
    Result      UMETA(DisplayName = "결과"),
    FinalResult UMETA(DisplayName = "최종 결과")
};

// 팝업 레이어: 여러 개가 쌓일 수 있음
UENUM(BlueprintType)
enum class EDDPopup : uint8
{
    Notice      UMETA(DisplayName = "알림"),
    NameInput   UMETA(DisplayName = "정보 입력"),
    Settings    UMETA(DisplayName = "설정"),
    SessionList UMETA(DisplayName = "세션 목록"),
    Equipment   UMETA(DisplayName = "장비 변경") 
};

// 정보 입력 팝업 모드
UENUM()
enum class EDDNameInputMode : uint8
{
    Create,   // 방 만들기
    Join      // 참가
};

// 접속 / 연결 실패 사유 (메인으로 돌아온 뒤 알림에 사용)
UENUM()
enum class EDDConnectFailReason : uint8
{
    None,
    ConnectionLost,    // 호스트와 연결 끊김
    VersionMismatch,   // 빌드 / 버전이 다름
    ListenFailed,      // 방을 열지 못함 (호스트)
    ConnectFailed,     // 접속 실패, 거부
    TravelFailed,      // 레벨 이동 실패
    LobbyFull,         // 방 정원 초과 (Lobby GameMode 거절)
    LobbyLocked,       // 호스트가 방을 잠금
    MatchStarted,      // 이미 게임이 시작됨
    Unknown
};

// 공용 플레이어 목록의 한 줄 (로비, HUD, 관전 공통)
struct FDDPlayerListEntry
{
    FString PlayerName;
    bool bIsHost = false;
    FText StatusText;        // "준비", "대기", "탈락", "연결 끊김" 등 (비어 있으면 숨김)
    bool bStatusPositive = false;   // true: 하늘색 채운 배지 (준비) / false: 테두리만 있는 흐린 배지 (대기 등)
    bool bDimmed = false;    // 탈락, 연결 끊김은 흐리게
    bool bIsLocalPlayer = false;    // 나: 이름 뒤 "(나)" + 하늘색 테두리
    FLinearColor PlayerColor = FLinearColor::Transparent;   // 캐릭터 색 동그라미 (투명이면 숨김)
};

// 킬로그
struct FDDKillLogEntry
{
    FString KillerName;          // 비어 있으면 혼자 떨어짐
    FString VictimName;
    bool bDisconnected = false;
    double CreatedTime = 0.0;    // 이 PC의 월드 시간 (표시 시간 계산용)
};