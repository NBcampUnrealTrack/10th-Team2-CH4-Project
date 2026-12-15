# 팀전(Red vs Blue) 작업 준비 — 송진호 파트

> 근거: Notion 기획 문서(기획서, 기능 목록, 클래스 분담, 송진호 A/B 명세, 이서준 F-01·F-02·F-04·Interface, 김태형 G-01·G-03·인터페이스, 김규동 D-02), 다이어그램 2종(Server & Client Data Move Map, Lobby Data Move Map), `dev`(6acca1e) 기준 코드.
> 상태: 준비 문서. 아직 코드는 바꾸지 않았다.

## 1. 기획 문서에서 확정된 팀전 규칙

| 항목 | 내용 | 출처 |
|---|---|---|
| 담당 | B-06 개인전/팀전 선택, 팀 배정 = 송진호 (P1) / F-03 팀전 승패 판정 = 이서준 (P1) / G-02·G-03 팀전 표시 = 김태형 (P1) | 기능 목록 |
| 승리 | 마지막까지 생존자가 남은 팀 승리, 팀원 전원 탈락 시 패배 | 기획서 3-1 |
| 무승부 | 마지막 생존자들이 동시에 탈락 | F-02, 서준 공통 기준 |
| 인원 | 팀전은 초기 기준 2·4·6인 균등 배정 | 서준 공통 기준 |
| 시작 조건 | 팀 배정이 유효하고 양 팀에 참가자가 있어야 시작. 팀 변경 시 카운트다운 취소 | F-01 |
| 팀킬 | 팀원에게도 적과 같은 공격 규칙 적용 (아군 공격 허용) | 기획서 3-3, D-02 |
| 리스폰 | 라운드 중 없음, 탈락자는 관전 | 서준 공통 기준 |
| 로비 복귀 | 팀 배정은 가능하면 유지, 이탈로 구성이 바뀌면 B-06에서 재검증. 준비는 항상 해제 | F-04 |
| 표시 | HUD 팀 생존 인원(G-02), 결과창 팀전 결과(G-03) | G-02, G-03 |

**아직 비어 있는 것:** F-03 팀전 승패 판정 페이지가 템플릿만 있다. B-06은 개요 수준이고(Notion에서 보관 처리됨), 팀 배정 방식은 정해지지 않았다.

## 2. 현재 코드 상태 (핵심)

### 2-1. 실제로 돌아가는 로비는 `System/` 스택이다

| 역할 | 클래스 | 주 작성자 |
|---|---|---|
| 로비 GameMode | `ADDLobbyGameMode` (준비 집계, 3초 카운트다운, `StartGame` → `ServerTravel`) | 김태형, 이서준 |
| 로비 GameState | `ADDLobbyGameState` (호스트, 카운트다운 종료 시각만 복제) | 김태형 |
| 로비 PlayerState | `ADDLobbyPlayerState` (`bLobbyReady`, `WeaponId`/`ArmorId`, Server RPC) | 김태형, 이서준 |
| GameInstance | `UDDGameInstance` (세션 요청은 BP로 위임, 장비 저장 `SavedLoadouts`) | 김태형 |
| 매치 | `ADDMatchGameMode` / `ADDGameState` / `UDDMatchTravelSubsystem` (3라운드 시리즈) | 이서준 |
| UI | `UDDUISubsystem`, `UDDLobbyWidget`(0.1초 폴링), `UDDPlayerListWidget` 등 | 김태형 |

`Lobby/` 폴더(`ADDListenGameState`, `FServerPlayerData`, `FLobbyData`, `ETeam`, `EGameMode`, 세션 서브시스템)는 **게임 흐름에 연결되어 있지 않다.** 비배포 빌드의 디버그 패널(`DD.Lobby.*`)에서만 생성된다.

### 2-2. 팀 관련으로 이미 있는 자리 (모두 미사용)

- `Types/DDMatchTypes.h`
  - `EMatchType { Solo, Team }`
  - `FPlayerMatchResult::TeamId` (int32, 기본 `INDEX_NONE`)
  - `FMatchResult::WinnerTeamId`
  - `FMatchStateData::MatchType` / `AliveTeamCount`
- `ADDMatchGameMode::EvaluateTeamResult()`: 빈 함수. [DDMatchGameMode.cpp:434](../Source/DontDrop/Private/System/DDMatchGameMode.cpp:434)
- `BeginRound`에서 `MatchType = EMatchType::Solo`로 고정. [DDMatchGameMode.cpp:198](../Source/DontDrop/Private/System/DDMatchGameMode.cpp:198)
- `UDDResultTeamPanelWidget`: 코드 전체가 주석 처리. `WBP_ResultTeamPanel` 에셋은 남아 있다.
- `FDDPlayerListEntry::PlayerColor` 와 행의 `Img_Color` 동그라미: 값을 넣는 곳이 없어 항상 숨김. 팀 색 표시에 바로 쓸 수 있다. [DDUITypes.h:62](../Source/DontDrop/UI/DDUITypes.h:62), [DDPlayerListRowWidget.cpp:65](../Source/DontDrop/Private/UI/DDPlayerListRowWidget.cpp:65)
- `Lobby/` 폴더: `ETeam {Red, Blue}`, `FServerPlayerData::Team`, `ADDListenGameState::AssignTeam` (미사용)

### 2-3. 로비 → 매치 데이터 전달 경로

- 매치 이동 방식: Seamless travel.
- 참가자 정보: `UDDMatchTravelSubsystem::PrepareMatchFromLobby(PlayerStates)`가 `ParticipantKey` 목록을 저장한다.
- 장비: `UDDGameInstance::SavedLoadouts[ParticipantKey]`에 저장되고, 매치의 `RestartPlayer`에서 적용된다.
- `ADDLobbyPlayerState`의 값은 매치로 넘어가지 않는다. `CopyProperties` 재정의가 없다.

→ **팀 정보도 `ParticipantKey` 기준으로 GameInstance 쪽에 실어 보내야 한다.**

## 3. 작업 시작 전 필요 작업

### 3-1. 결정이 필요한 것 (회의/본인 결정)

| # | 결정 | 제안 |
|---|---|---|
| D1 | 팀전을 어느 로비 스택 위에 만들지 | **`System/` 스택 위에 만든다.** UI가 이미 여기에 붙어 있다. `Lobby/`의 `ADDListenGameState`/`FServerPlayerData`는 팀전에 쓰지 않는다. 세션 서브시스템만 별도 과제로 남긴다. |
| D2 | 팀 값의 형태 | 복제·전달 데이터는 **`int32 TeamId`(0=Red, 1=Blue, `INDEX_NONE`=미배정)** 로 통일한다. `FPlayerMatchResult`가 이미 int32다. `ETeam`은 표시용 변환에만 쓰거나 `Types/`로 옮겨 None을 추가한다. |
| D3 | 개인전/팀전 축 | `EMatchType {Solo, Team}`을 사용한다. `Lobby/`의 `EGameMode {Original, Flag, Quest}`는 맵 규칙 축(점령/작전, P2)이므로 따로 둔다. |
| D4 | 팀 배정 방식 | 제안: 팀전 전환 시 **입장 순서 자동 균등 배정 + 본인 팀 변경 요청**(준비 전, 정원 초과 시 거절). 호스트 강제 이동은 P2. |
| D5 | 홀수 인원 | 서준 기준(2·4·6 균등)을 따르면 **홀수면 시작 불가**로 표시한다. 1명 차이 허용 여부를 회의에서 확정한다. |
| D6 | 최대 인원 | GI `MaxPlayers=8`, 기획 2~6, `MakeLobby` 2~6이 충돌한다. 팀전 상한 6(3:3)으로 맞출지 확정한다. |
| D7 | 시리즈 점수 | 3라운드 시리즈에서 팀전 점수 방식. 예: 라운드 승리 팀 전원 +N, 처치 점수 유지, 최종은 팀 합계 또는 승리 라운드 수. 서준님과 확정한다. |
| D8 | 팀킬 처치 점수 | `ResolveKillCredit`에 팀 검사가 없다. 팀원을 떨어뜨린 경우 점수 0 / 감점 / 허용 중 선택한다. G-03의 회의 안건과 같은 내용이다. |
| D9 | 스폰 위치 | 현재 엔진 기본 PlayerStart다. 팀별 시작 지점(`PlayerStartTag = Red/Blue`)이 필요한지 서준님(맵)과 확정한다. |

### 3-2. 협업 정리 (클래스 분담 기준)

클래스 분담 문서 기준 담당은 다음과 같다.
- GameMode: 로비 = 진호, 전투 = 서준
- GameState: 서준
- PlayerState: 규동
- GameInstance: 진호

그런데 실제 `ADDLobbyGameMode`/`ADDLobbyPlayerState`/`UDDGameInstance`는 태형님이 작성했다. 그래서 **수정 전에 다음을 확인한다.**
- **태형님:**
  - `ADDLobbyGameMode`/`ADDLobbyGameState`/`ADDLobbyPlayerState`/`UDDGameInstance`에 팀 필드와 RPC를 추가해도 되는지
  - 로비 UI 팀 표시와 팀 변경 입력을 누가 붙일지
- **서준님:**
  - F-03 명세 작성(또는 진호 작성 후 리뷰)
  - `UDDMatchTravelSubsystem`/`ADDMatchGameMode` 수정 범위
  - `origin/Spectating-bug-fix`가 `DDMatchGameMode.cpp`와 `DDUISubsystem.cpp`를 수정 중이므로 머지 순서
- **규동님:** 팀킬 처치 점수 규칙(D8)

### 3-3. 저장소 정리

1. 현재 브랜치 `feat/Server-Code`의 정리:
   - 이전 작업(zip 서버 코드 → `Lobby/` 이식)이 **커밋되지 않은 상태**다. 먼저 빌드 확인 후 커밋할지 결정한다.
   - 팀전은 별도 브랜치(예: `feat/TeamBattle`)에서 진행한다.
2. 기준 브랜치:
   - `main`은 `dev`보다 43커밋 뒤처져 있다. 팀 작업 기준은 **`dev`** 로 보인다. PR 대상을 확인한다.
3. 빌드 환경: 이 PC에서는 UE 5.6 설치 경로를 찾지 못했다. 빌드와 PIE 검증이 가능한 환경을 준비한다.
4. Notion 갱신:
   - B-06·STRUCT/ENUM·Interfacee는 보관 상태이고, 내용이 현재 코드(System 스택)와 다르다.
   - G-01의 "진호님께 확인" 항목은 이미 코드에 답이 있다.
     - 호스트: `ADDLobbyGameState::HostPlayerState`
     - 준비: `ADDLobbyPlayerState::bLobbyReady`
     - 장비: `ADDLobbyPlayerState::WeaponId/ArmorId`

## 4. 현재 UI와 연결하는 방법

UI의 원칙은 "서버가 확정한 값만 표시하고, 요청은 Server RPC로 보낸다"이다. 현재 UI가 데이터를 읽는 방식은 다음 세 가지다.
- 로비: `UDDLobbyWidget`이 0.1초마다 `PlayerArray`를 폴링해 `ADDLobbyPlayerState`를 읽는다.
- 매치: `ADDGameState::OnMatchStateChanged`를 구독한다.
- 리슨 서버 호스트: 서버가 값을 바꾼 뒤 OnRep을 직접 호출해 화면을 갱신한다.

팀전도 같은 방식으로 붙인다.

### 4-1. 로비 (진호 → 태형 UI)

| 데이터/요청 | 서버 쪽 (제안) | UI 연결 |
|---|---|---|
| 모드(개인/팀) | `ADDLobbyGameState`: `UPROPERTY(ReplicatedUsing=OnRep_MatchType) EMatchType MatchType` + `OnLobbySettingsChanged` | 호스트만 토글 버튼 표시(`GetHostPlayerState()==내 PS`). 로비 상단에 모드 표시 |
| 모드 변경 요청 | `ADDLobbyPlayerState::ServerRequestMatchType(EMatchType)` → GameMode가 호스트·로비 단계 검증 후 설정, 자동 균등 배정 | 버튼 클릭 시 호출. 연타 방지 |
| 플레이어 팀 | `ADDLobbyPlayerState`: `UPROPERTY(ReplicatedUsing=OnRep_Team) int32 TeamId` + `OnTeamChanged` | `RefreshLobby`에서 `Entry.PlayerColor = 팀 색`으로 채우면 **기존 `Img_Color` 동그라미가 그대로 표시된다** (위젯 수정 최소). 팀별 정렬/구분선은 선택 |
| 팀 변경 요청 | `ADDLobbyPlayerState::ServerRequestTeam(int32)` → 준비 상태·정원·모드 검증 후 설정 → `HandleLobbyReadyChanged()` 재평가(카운트다운 취소) | 기존 E(장비)·F(준비)처럼 키(예: T) 또는 버튼. 거절 사유는 `ClientEquipmentRejected` 패턴으로 Client RPC |
| 시작 가능 여부 | `ADDLobbyGameMode::HandleLobbyReadyChanged`에 팀전 조건 추가(양 팀 ≥1, 균등 규칙) | "준비 n/m" 옆에 "팀 인원 불균형" 등 사유 표시가 필요하면 GameState에 사유 enum 복제 |

### 4-2. 로비 → 매치 전달 (진호, 서준 협의)

- `StartGame`에서 `PrepareMatchFromLobby`를 호출할 때 `MatchType`과 `TMap<FString ParticipantKey, int32 TeamId>`도 함께 저장한다.
  - 후보 1: `UDDMatchTravelSubsystem`에 추가. 서준 파트이지만 시리즈 정보와 같은 곳에 있어 자연스럽다.
  - 후보 2: `UDDGameInstance`에 `SavedLoadouts`처럼 추가. 진호 파트.
- 매치는 다음 두 함수로 값을 받는다.
  - `GetMatchType()`
  - `GetTeamIdForParticipant(Key)`

### 4-3. 매치 (서준 쪽 작업, 진호가 데이터 제공)

- `RequestStartRound`:
  - `PlayerResults[i].TeamId`를 채운다.
  - `BeginRound`에서 `MatchData.MatchType`을 전달받은 값으로 설정한다.
- `ProcessPendingEliminations` 후 분기: Team이면 `EvaluateTeamResult()`를 호출한다.
  - 생존 팀 수가 1이면 `WinnerTeamId`를 기록한다.
  - 생존 팀 수가 0이면 무승부다.
  - 계산한 값은 `AliveTeamCount`에 반영한다.
- 시리즈 점수(D7), 팀킬 처치 점수(D8), 팀 스폰(D9)을 반영한다.
- 매치 UI:
  - `FMatchStateData`에 이미 있는 다음 필드를 읽으면 된다. 서버가 값만 채우면 기존 `OnMatchStateChanged` 구독으로 갱신된다.
    - `AliveTeamCount`
    - `Result.WinnerTeamId`
    - `Players[].TeamId`
  - 결과창은 주석 처리된 `UDDResultTeamPanelWidget`을 복구한다.
  - 승/패 문구는 내 `TeamId == WinnerTeamId`로 판단한다.

### 4-4. 세션 서브시스템(Lobby/)과 UI — 팀전과 별개, 참고

UI의 세션 흐름은 다음과 같다.
- 요청: `UDDGameInstance::Request*` → BP(AdvancedSessions 노드)
- 결과: BP → `Report*` 로 C++에 보고

`Lobby/`의 Make/Find/Join/Quit 서브시스템으로 바꾸려면 `BP_Request*` 대신 서브시스템을 호출하고, 그 델리게이트를 `Report*`에 연결하면 된다. 다만 다음 차이 때문에 바로 교체할 수는 없다.
- `MakeLobby`가 `L_Lobby`가 아닌 현재 맵을 `?listen`으로 연다.
- 세션 추가 설정 `TEAM_KEY`/`ROOM_NAME`/`DD_PLAYERS`가 없다.
- 최대 인원 값이 서로 다르다.

팀전 이후 과제로 둔다.

## 5. 진호 작업 순서 (제안, D1~D6 확정 후)

1. 공용 타입:
   - `Types/`에 팀 상수와 색을 정의한다. 예: `DDTeamTypes.h`에 `TeamRed=0`, `TeamBlue=1`, `GetTeamColor()`
   - `ETeam` 정리 방향을 확정한다.
2. 로비 서버 로직:
   - `ADDLobbyGameState`: `MatchType`
   - `ADDLobbyPlayerState`: `TeamId` + Server RPC 2개
   - `ADDLobbyGameMode`: 자동 균등 배정, 입장·퇴장 시 재배정, 시작 조건
3. 매치 전달: `StartGame` → 팀 정보 저장 → 매치에서 조회하는 함수를 연다.
4. 디버그 명령:
   - `DD.Lobby.Mode solo|team`, `DD.Lobby.Team <0|1>`
   - 디버그 패널에 팀 상태를 표시한다. UI가 붙기 전에도 검증할 수 있다.
5. 인터페이스 문서화:
   - 이 문서 4장을 `Docs/`에 확정본으로 정리한다.
   - 태형님(UI)과 서준님(매치)에게 전달한다.
6. 검증(PIE 2~4인, 리슨 서버):
   - 모드 전환과 자동 배정
   - 팀 변경 시 카운트다운 취소
   - 불균형 시 시작 불가
   - 매치에서 `TeamId` 수신
   - 로비 복귀 후 팀 유지
