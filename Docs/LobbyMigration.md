# System 로비 → Lobby 스택 전환 가이드 (송진호)

> 상태: Lobby 쪽 코드만 작성했다. 빌드와 PIE 검증은 아직 하지 않았다(이 PC에 UE 5.6이 없음).
> 태형님 범위(UI, `System/` 로비 클래스)와 서준님 범위(매치)는 수정하지 않았다. 전환은 아래 5장 순서대로, 담당자와 합의 후 진행한다.

## 1. 원칙

- **기능은 GameInstanceSubsystem에 둔다.** 세션, 장비/팀 전달, 설정을 GI 클래스가 아닌 서브시스템에 넣었다.
  - 그래서 지금의 `BP_DDGameInstance`(부모 `UDDGameInstance`) 아래에서도 그대로 생성되고 동작한다.
  - GI 클래스 교체는 마지막 단계로 미룰 수 있다.
- **이름과 시그니처를 System과 맞췄다.** UI 쪽 전환이 대부분 타입 이름 치환으로 끝나도록 했다.
  - 예: `IsLobbyReady`, `ServerSetLobbyReady`, `RequestSelectEquipment`, `OnEquipmentChanged`, `GetHostPlayerState`, `GetStartCountdownEndTime`, `RequestCreateSession`…
- **설정은 Project Settings > Game > DD Lobby**(`UDDLobbySettings`, `Config/DefaultGame.ini`)에 둔다. GI 블루프린트 기본값에 의존하지 않는다.

## 2. BP 연결 현황 (에셋 확인 결과)

| 에셋 | 부모 / 참조 | 내용 |
|---|---|---|
| `BP_DDGameInstance` (`DefaultEngine.ini`의 GameInstanceClass) | `UDDGameInstance` | 세션 처리가 **BP 그래프 안에** 있다. 이벤트 `On Request Create/Find/Join/Leave Session`에서 `CreateAdvancedSession`, `FindSessionsAdvanced`(Filters + `TEAM_KEY` 비교), `JoinSession`, `DestroySession`, `OpenLevel`을 호출하고 `Report*Result`로 C++에 결과를 보고한다. `OnSessionInviteAccepted`와 `HandleNetworkError` 이벤트도 구현돼 있다. |
| `BP_DDLobbyGameMode` | `ADDLobbyGameMode` | GameState `DDLobbyGameState`, PlayerState `DDLobbyPlayerState`, PC `BP_DDLobbyPlayerController`, Pawn `BP_DontDropCharacter` |
| `L_Lobby` (및 `L_Lobby_old`) | `DDLobbyGameMode` 참조 | World Settings의 GameMode Override |
| `BP_DDLobbyPlayerController` | `BP_DontDropPlayerController` → `ADontDropPlayerController` | |
| Lobby 폴더 클래스 | **참조하는 에셋 없음** | |

## 3. 새 Lobby 스택 구성

| System (현재) | Lobby (신규/수정) | 비고 |
|---|---|---|
| `UDDGameInstance` 세션 요청 `Request*` / `Report*` / `On*Complete` + BP 그래프 | `UDDLobbySessionSubsystem` | 같은 함수 이름과 델리게이트 시그니처. 내부는 Make/Find/Join/Quit/Close 서브시스템. 공개 검색과 친구 검색 결과의 중복을 제거한다. 접속 실패는 `OnConnectFailed(EFailConnect)`로 알린다. |
| `UDDGameInstance` 장비 저장 (`SaveLoadout`, `FindLoadout`, `ApplySavedLoadout`, `ApplyEquipment`, `IsValid*Id`, `Find*Row`) | `UDDLobbyHandoffSubsystem` | 키는 `UDDMatchTravelSubsystem::GetParticipantKey`(매치와 같은 키). **팀과 MatchType도 여기서 매치로 전달한다.** |
| `UDDGameInstance` 설정값 (`SessionFilterKey/Value`, `RoomNameKey`, `MaxPlayers`, `LobbyLevelName`, `MainMenuLevelName`, `WeaponTable`, `ArmorTable`, `Default*Id`) | `UDDLobbySettings` | `MaxPlayers`는 기획에 맞춰 **6**이다(System GI는 8). |
| `UDDGameInstance` (클래스) | `UDDLobbyInstance` (`UAdvancedFriendsGameInstance` 상속으로 변경) | 나중에 `BP_DDGameInstance`의 부모가 될 자리. 이 GI일 때만 `DDInviteLobbySubsystem`이 Steam 초대를 직접 처리한다(BP와 이중 참가 방지). |
| `ADDLobbyGameMode` | `ADDListenGameMode` | 호스트 지정, 정원(PreLogin), 준비 집계, 카운트다운, 개인/팀 규칙, 팀 배정, 매치 이동, 세션 인원 광고 |
| `ADDLobbyGameState` | `ADDListenGameState` (재작성) | 호스트, 카운트다운, `FLobbyData`(MatchType 추가), 시작 불가 사유 `EDDLobbyStartBlock`. `GetServerPlayerList()`는 PlayerArray에서 만든 스냅숏이다. `OnLobbyStateChanged` 하나로 목록 갱신이 가능해 폴링이 필요 없다. |
| `ADDLobbyPlayerState` | `ADDListenPlayerState` | 준비, 장비(FName), **팀**, Server RPC(`ServerSetLobbyReady`, `ServerSelectEquipment`, `ServerRequestTeam`, `ServerRequestMatchType`) |
| `EDDEquipRejectReason` | `EDDLobbyRejectReason` | 앞 5개 값은 같은 의미다. 팀/모드 사유가 추가됐다. |
| `FDDEquipmentLoadout` | `FDDLobbyLoadout` | |
| (없음) | `ETeam {Red=0, Blue=1, None=255}`, `DDLobbyTeam::ToMatchTeamId/GetColor` | `FPlayerMatchResult::TeamId`(0/1/`INDEX_NONE`)와 일치한다. |
| `DDSessionKeys` | 그대로 사용 | UI와 공용 |

**기존 Lobby 코드 변경점**
- `MakeLobby(Player, MaxPlayers, RoomName, bOpenListenLevel)`
  - 세션 추가 설정으로 `TEAM_KEY=DD`, `ROOM_NAME`(Base64), `DD_PLAYERS`를 올린다. System BP로 만든 방과 서로 검색된다.
  - 생성 후 현재 맵이 아니라 설정의 `LobbyLevel`을 연다.
- `FindAllSessions`: Steam 필터와 결과 재확인으로 DD 로비만 남긴다(앱 480 공용 대비).
- `ADDListenGameState`: 복제 배열 `ServerPlayerList`와 그 수정 함수(`InsertPlayerToList`, `OnReady`, `AssignTeam` 등)를 제거했다. 플레이어 데이터는 PlayerState가 갖는다.
- `FServerPlayerData`: Weapon/Armor가 int32에서 FName으로 바뀌었다. `bIsHost`를 추가하고 `TryTime`/`JoinedTime`/`JoinState`를 제거했다.
- `DDLobbyEnums.h`: CP949에서 UTF-8(BOM)으로 바꿨다. `EFailConnect`에 `LockedLobby`, `MatchStarted`를 추가했다.
- `DontDrop.Build.cs`: `DeveloperSettings` 모듈을 추가했다.

## 4. 팀전 규칙 (구현된 기본값, 회의에서 바꿀 수 있음)

- **모드 전환:** 호스트만 할 수 있다(`ServerRequestMatchType`).
  - 팀전으로 바꾸면 입장 순서대로 Red, Blue를 번갈아 배정한다.
  - 개인전으로 바꾸면 팀을 해제한다.
  - 어느 쪽이든 **전원의 준비가 해제된다.**
- **팀 변경:** 팀전에서, 준비 전에만, 정원(최대 인원의 절반, 올림) 안에서 할 수 있다. 성공하면 시작 조건을 다시 평가하고, 필요하면 카운트다운을 취소한다(F-01).
- **새 입장, 매치 후 복귀:** 이전 팀에 자리가 있으면 유지하고, 없으면 인원이 적은 팀으로 간다(F-04).
- **시작 조건:** 최소 인원 2명, 전원 준비. 팀전이면 추가로 다음이 필요하다.
  - 전원 배정
  - 양 팀 1명 이상
  - 균등 인원. `bRequireEvenTeams=false`이면 1명 차이까지 허용한다.
- **새 방 만들기, 참가:** 모드와 팀을 초기화한다(개인전). 장비 선택은 유지한다.

## 5. 전환 절차

### 5-0. 지금 바로 해 볼 수 있는 테스트 (다른 사람 코드 변경 없음)

1. 빌드한다.
2. 에디터에서 `BP_DDListenGameMode`를 만든다.
   - 부모: `ADDListenGameMode`
   - PlayerControllerClass: `BP_DDLobbyPlayerController`
3. Project Settings > DD Lobby > `ListenGameModeOverride`에 2에서 만든 BP를 지정한다.
4. `DD.Lobby.UI` 패널에서 Create, Find, Join, Solo/Team, Red/Blue, Ready를 확인한다. 콘솔 명령 `DD.Lobby.Mode`, `DD.Lobby.Team`, `DD.Lobby.Ready`도 있다.

한계:
- 이 설정은 Lobby 서브시스템으로 만든 방에만 적용된다.
- 매치 후 로비 복귀에는 적용되지 않는다.
- 이 상태에서 기존 로비 UI는 System 클래스를 캐스트하므로 비어 보인다. 디버그 패널로 확인한다.

### 5-1. 로비 GameMode 교체 (에셋)

다음 중 하나를 고른다.
- `L_Lobby`의 GameMode Override를 `BP_DDListenGameMode`로 바꾼다.
- `BP_DDLobbyGameMode`의 부모를 `ADDListenGameMode`로 바꾼다.

### 5-2. UI (김태형님 범위, 합의 후)

| 파일 | 줄 | 변경 |
|---|---|---|
| `Private/UI/DDLobbyWidget.cpp` | 36, 56, 200, 202, 208, 301, 319, 328 | `ADDLobbyGameState`를 `ADDListenGameState`로, `ADDLobbyPlayerState`를 `ADDListenPlayerState`로 바꾼다. `GameInstance->MaxPlayers`(38)는 `GetLobbyData().MaxPlayer`로 바꾼다. 행 생성 시 `Entry.PlayerColor = DDLobbyTeam::GetColor(PS->GetTeam())`을 채우면 기존 `Img_Color` 점이 팀 색으로 보인다. 0.1초 폴링 대신 `OnLobbyStateChanged` 구독도 가능하다. |
| `Public/UI/DDLobbyWidget.h` | 24, 112 | 전방 선언과 멤버 타입 |
| `Private/UI/DDUISubsystem.cpp` / `.h` | 29, 57, 142, 159, 168, 186, 304, 401, 404, 725, 744 / 12, 84 | `UDDGameInstance` 세션 호출을 `GetSubsystem<UDDLobbySessionSubsystem>()`로 바꾼다. 함수와 델리게이트 이름은 같다. `LobbyLevelName`(306)은 `UDDLobbySettings::Get().LobbyLevel`로 바꾼다. 준비(725, 744)는 `ADDListenPlayerState`. 주석 처리된 `HandleConnectResult(EFailConnect)`(h:70)는 `OnConnectFailed`에 연결한다. |
| `Private/UI/DDSessionListPopupWidget.cpp` / `.h` | 28 / 13, 65 | 세션 결과 구독을 세션 서브시스템으로 바꾼다. |
| `Private/UI/DDSessionRowWidget.cpp` | 95, 97 | `RoomNameKey`는 `UDDLobbySettings::Get().RoomNameKey`로 바꾼다. |
| `Private/UI/DDEquipmentPopupWidget.cpp` / `.h` | 178, 200, 216, 246, 310, 317, 373, 376, 424, 450~466 / 24, 25, 102, 114, 122 | PlayerState 타입, `EDDEquipRejectReason`을 `EDDLobbyRejectReason`으로 바꾼다. GI 장비 데이터는 `UDDLobbyHandoffSubsystem`(`IsValid*Id`, `Default*Id`)으로 바꾼다. |
| `Private/UI/DDEquipmentSelectWidget.cpp` | 27, 47, 108 | GI 테이블은 `UDDLobbySettings::Get().WeaponTable/ArmorTable` 또는 핸드오프 서브시스템으로 바꾼다. |
| `Private/UI/DDEquipmentUIHelper.cpp` / `.h` | 10, 21 / 10, 15, 16 | `FindWeaponRow`/`FindArmorRow`를 핸드오프 서브시스템으로 바꾼다. |

추가로 필요한 UI:
- 호스트용 개인/팀 토글 (`ServerRequestMatchType`)
- 팀 변경 입력 (`ServerRequestTeam`)
- 거절 안내 (`OnRequestRejected`)
- 시작 불가 사유 (`GetStartBlock()`)

### 5-3. PlayerController (`Character/DontDropPlayerController.cpp`)

- 92, 120: `ServerInitializeEquipment`/`ServerSelectLobbyWeapon`이 `ADDLobbyGameMode`를 캐스트한다.
  - 새 스택에서는 `NotInLobby`가 반환된다.
  - 장비 요청은 `ADDListenPlayerState::RequestSelectEquipment`로 일원화하거나, 같은 검증을 `ADDListenGameMode`에 추가한다.
- 219: `PollArenaState`가 로비 판정에 `GetDefaultGameMode<ADDLobbyGameMode>()`를 쓴다. `ADDListenGameMode`도 인식하도록 해야 한다.
  - `ClientEnterLobby`가 도착하기 전 짧은 구간이 문제다.
- h:71: `friend class ADDLobbyGameMode`
- `Private/Tests/DDLobbyWeaponTests.cpp`: 위 PC 경로 테스트. 경로를 정리하면 함께 고친다.

### 5-4. 매치 (이서준님 범위, 합의 후)

- `DDMatchGameMode.cpp:652`: `UDDGameInstance::ApplySavedLoadout`를 `GetSubsystem<UDDLobbyHandoffSubsystem>()->ApplySavedLoadout`로 바꾼다.
- `DDMatchGameMode.cpp:499`: `LobbyLevelName`을 `UDDLobbySettings::Get().GetLobbyLevelPackage()`로 바꾼다.
- 팀전:
  - `PlayerResults[i].TeamId = Handoff->GetMatchTeamId(PS)`
  - `MatchData.MatchType = Handoff->GetMatchType()`
  - `EvaluateTeamResult`

### 5-5. GameInstance 교체 (마지막)

1. `BP_DDGameInstance`의 부모를 `UDDLobbyInstance`로 바꾼다. 또는 새 BP를 만들고 `DefaultEngine.ini`의 GameInstanceClass를 교체한다.
2. BP 세션 그래프와 `OnSessionInviteAccepted`를 제거한다.
   - `DDInviteLobbySubsystem`이 초대를 맡는다.
   - `DDQuitLobbySubsystem`이 맵 로드 시 남은 세션을 정리한다.
3. `System/DDGameInstance`, `DDLobbyGameMode`, `DDLobbyGameState`, `DDLobbyPlayerState`의 참조가 없어지면 삭제한다.
   - `DDSessionKeys`, `DDMatchTravelSubsystem`, `DDUnlockSubsystem`, 매치 클래스는 유지한다.

## 6. 확인이 필요한 것

- [ ] 빌드 확인
  - UHT: `ETeam::None = 255`, `UFUNCTION` private 핸들러
  - 리플렉션 배열 복사(`SetStructArray`)
  - Unity 빌드 이름 충돌
- [ ] `CreateAdvancedSession`의 `ExtraSettings`와 `FindSessionsAdvanced`의 `Filters`가 리플렉션 파라미터로 정상 전달되는지 (Steam 2계정)
- [ ] PIE 2~4인
  - 생성, 검색, 참가
  - 정원 초과 거절(`DD_LOBBY_FULL` → `FullPlayer`)
  - 모드 전환과 자동 배정
  - 팀 변경 거절 사유
  - 불균형 시 시작 불가
  - 카운트다운 후 매치 이동
- [ ] 매치 복귀(5-1 이후): 팀과 모드 유지, 준비 해제, 장비 유지
- [ ] `MaxPlayers` 6과 System GI 8 중 회의에서 확정
