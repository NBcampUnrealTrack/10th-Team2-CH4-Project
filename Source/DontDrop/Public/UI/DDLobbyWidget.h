// DDLobbyWidget.h
// 로비 HUD. 캐릭터를 조작하는 화면 위에 정보만 얹는다.
//   왼쪽     : 플레이어 목록 (기존 UDDPlayerListWidget)
//   위 가운데 : 준비 인원 + 상태 문구
//   가운데    : 시작 카운트다운 (모두 준비하면)
//   아래 가운데: 키 안내 [F] 준비 [E] 장비 [ESC] 설정
//   오른쪽 아래: 내 장비

#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDLobbyWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;
class USoundBase;
class UVerticalBox;
class UDDPlayerListWidget;
class UDDKeyHintWidget;
class UDDUIStyle;
class ADDLobbyPlayerState;
class ADDListenPlayerState;
class ADDListenGameState;
enum class EDDLobbyRejectReason : uint8;

UCLASS(Abstract)
class DONTDROP_API UDDLobbyWidget : public UDDBaseWidget
{
    GENERATED_BODY()

public:
    /** F 입력 순간 키캡 눌림 연출. UI 서브시스템이 입력을 받으면 부른다 */
    void PlayReadyKeyFeedback();

protected:
    virtual void NativePreConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void BindData() override;
    virtual void UnbindData() override;

    // ───────── 설정 ─────────
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    float RefreshInterval = 0.1f;

    /** 테이블에 Icon이 비어 있을 때 (장비 팝업과 같은 임시 아이콘) */
    UPROPERTY(EditDefaultsOnly, Category = "Lobby|Equipment")
    TObjectPtr<UTexture2D> FallbackWeaponIcon;

    UPROPERTY(EditDefaultsOnly, Category = "Lobby|Equipment")
    TObjectPtr<UTexture2D> FallbackArmorIcon;

    /** 카운트다운 숫자가 바뀔 때마다 재생 (비워도 됨) */
    UPROPERTY(EditDefaultsOnly, Category = "Lobby|Countdown")
    TObjectPtr<USoundBase> CountdownTickSound;

    /** 숫자가 바뀔 때 이 크기에서 1.0으로 줄어든다 (스타일 가이드: 1.6 → 1.0, 0.25초) */
    UPROPERTY(EditDefaultsOnly, Category = "Lobby|Countdown", meta = (ClampMin = "1.0"))
    float CountdownPunchScale = 1.6f;

    UPROPERTY(EditDefaultsOnly, Category = "Lobby|Countdown", meta = (ClampMin = "0.01"))
    float CountdownPunchDuration = 0.25f;

    /** 디자이너에서 카운트다운 배치를 볼 때만 켠다 (런타임에는 영향 없음) */
    UPROPERTY(EditAnywhere, Category = "Lobby|Countdown")
    bool bPreviewCountdown = false;

    // ───────── 왼쪽: 플레이어 목록 ─────────
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDPlayerListWidget> PlayerList;

    // ───────── 위 가운데: 준비 현황 ─────────
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Status;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_ReadyCount;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_Status;

    // ───────── 가운데: 카운트다운 ─────────
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> VBox_Countdown;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Countdown;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_Countdown;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_CountdownLabel;

    // ───────── 아래 가운데: 키 안내 ─────────
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_Hints;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDKeyHintWidget> KeyHint_Ready;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDKeyHintWidget> KeyHint_Equipment;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UDDKeyHintWidget> KeyHint_Menu;

    // 팀전 로비 키 안내 (Lobby 스택). WBP에 없으면 그냥 건너뛴다. 키 글자는 WBP에서 T / M으로 지정
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UDDKeyHintWidget> KeyHint_Team;
    UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UDDKeyHintWidget> KeyHint_Mode;

    // ───────── 오른쪽 아래: 내 장비 ─────────
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_MyEquipment;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_WeaponIcon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_MyWeapon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_MyWeapon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Border_ArmorIcon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_MyArmor;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Txt_MyArmor;

private:
    void ApplyStyle();

    void RefreshLobby();   // TODO: 로비 GameState 알림 방식으로 변경
    void RefreshCountdown(float CountdownEndTime, float ServerTime);

    /** Lobby 스택(ADDListenGameState) 로비 갱신. 반환 false = Lobby 스택이 아님 → 기존 System 갱신 */
    bool RefreshListenLobby();
    static FText GetStartBlockText(const ADDListenGameState& GameState);

    /** 팀 / 모드 요청 거절 알림 (Lobby 스택) */
    void TryBindListenPlayerState();
    void HandleRequestRejected(EDDLobbyRejectReason Reason);

    /** 클라이언트는 PlayerState가 늦게 올 수 있다 → 찾을 때까지 RefreshLobby에서 다시 시도 */
    void TryBindPlayerState();
    void RefreshMyEquipment();
    void HandleEquipmentChanged();

    FTimerHandle RefreshTimerHandle;

    UPROPERTY(Transient)
    TObjectPtr<const UDDUIStyle> CachedStyle;

    TWeakObjectPtr<ADDLobbyPlayerState> BoundPlayerState;
    FDelegateHandle EquipmentChangedHandle;

    TWeakObjectPtr<ADDListenPlayerState> BoundListenPlayerState;
    FDelegateHandle RequestRejectedHandle;
    int32 AppliedEmptySlotCount = INDEX_NONE;

    int32 LastCountdownNumber = INDEX_NONE;
    float PunchElapsed = 0.f;
    bool bPunching = false;
};