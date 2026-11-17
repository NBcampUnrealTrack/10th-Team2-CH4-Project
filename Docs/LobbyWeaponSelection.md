# 로비 장비 선택·확정 API

UI 위젯의 Get Owning Player를 DontDropPlayerController로 캐스팅합니다.

```cpp
UFUNCTION(BlueprintCallable, Category="Lobby|Equipment")
void InitializeEquipment(FName WeaponID, FName ArmorID);
```

## 버튼 연결

1. 창을 열 때 GetSelectedLobbyWeaponID / GetSelectedLobbyArmorID로 현재 선택을 읽습니다. None이면 테이블의 기본 후보를 UI에서 선택합니다.
2. 무기 버튼 클릭: 위젯의 PendingWeaponID만 변경합니다.
3. 방어구 버튼 클릭: 위젯의 PendingArmorID만 변경합니다.
4. 완료 버튼 클릭: InitializeEquipment(PendingWeaponID, PendingArmorID)를 한 번 호출합니다. 결과 대기 중에는 완료 버튼을 잠시 비활성화합니다.
5. OnInitializeEquipmentResult(WeaponID, ArmorID, Result)를 미리 바인딩합니다. Success일 때 확정 표시 및 창 닫기를 수행합니다. 실패하면 기존 장비가 유지되므로 오류를 표시하고 버튼을 다시 활성화합니다.
6. 닫기/취소는 함수를 호출하지 않습니다. 다시 열 때 임시 선택값을 확정값으로 초기화합니다.

ID는 표시 이름이 아니라 데이터 테이블 Row Name입니다.
- 무기: Bat, WoodHammer, ToyHammer
- 방어구: Light, Medium, Heavy

DisplayName(FText)은 Set Text, Icon(Texture2D)은 Image의 Set Brush From Texture에 연결합니다. Icon이 None이면 숨기거나 UI 기본 이미지를 사용합니다.

## 서버 처리

서버가 로비 상태, 무기 행, 방어구 행을 모두 검증합니다. 캐릭터가 있으면 ICombatEquipmentInterface.InitializeCombatEquipment(WeaponID, ArmorID)를 호출합니다. 캐릭터는 CombatComponent.InitializeEquipment(WeaponID, ArmorID)에 전달만 하고, 컴포넌트가 실제 테이블 조회·장착을 처리합니다. 두 컴포넌트의 행 유효성을 먼저 확인하므로 한쪽이 잘못된 경우 다른 장비만 바뀌지 않습니다. UI가 보낸 수치나 전체 행 구조체를 신뢰하지 않고 서버의 데이터 테이블에서 조회합니다.

로비에 캐릭터가 없으면 두 ID를 확정·보관하고 캐릭터 생성 후 적용합니다. Success는 이 경우 '선택 저장 성공'입니다. 심리스 이동과 이후 재스폰에서도 선택을 적용합니다. 재접속 또는 비심리스 이동 저장은 지원하지 않습니다.

서버 로비 코드의 직접 호출:
```cpp
EDDLobbyWeaponResult ADDLobbyGameMode::TryInitializeEquipment(
    ADontDropPlayerController* Player, FName WeaponID, FName ArmorID);
```
직접 서버 호출은 UI 결과 이벤트를 보내지 않습니다. 위젯은 PlayerController의 InitializeEquipment를 사용합니다.

결과: Success / NotInLobby / InvalidPlayer / InvalidWeaponID / InvalidArmorID / EquipmentUnavailable.
InitializeEquipment는 비동기 void 함수이므로 반환값으로 성공을 판단하지 않습니다.

양쪽 맵의 PlayerController는 DontDropPlayerController 또는 그 BP 자식이어야 합니다. 기존 RequestLobbyWeaponSelection은 호환성을 위해 남겨두었지만 새 완료 버튼 흐름에서는 사용하지 않습니다.

실제 UI 위젯의 노드 연결과 별도 미리보기 캐릭터 연출은 UI 파트에서 연결합니다.
자동 테스트: Automation RunTests DontDrop.Lobby.WeaponSelection

## 캐릭터/전투 컴포넌트 시그니처

```cpp
// 캐릭터 인터페이스: 서버에서 호출, 성공 여부 반환
bool ICombatEquipmentInterface::InitializeCombatEquipment(FName WeaponID, FName ArmorID);
// C++ 인터페이스 호출
ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Character, WeaponID, ArmorID);
// 캐릭터 구현: 전달만 수행
bool ADontDropCharacter::InitializeCombatEquipment_Implementation(FName WeaponID, FName ArmorID)
{
    return CombatComponent && CombatComponent->InitializeEquipment(WeaponID, ArmorID);
}
// 전투 컴포넌트: 검증, 테이블 데이터 적용, 무기/방어구 초기화
bool UCombatComponent::InitializeEquipment(FName WeaponID, FName ArmorID);
```

클라이언트 UI에서 캐릭터 인터페이스를 직접 호출해도 서버 RPC가 자동으로 발생하지 않습니다. 완료 버튼은 Owning PlayerController.InitializeEquipment(WeaponID, ArmorID)를 호출하고, 서버가 캐릭터 인터페이스를 호출하게 합니다. 인터페이스는 서버 전용 진입점이며 UI 요청 함수는 비동기 창구입니다.
