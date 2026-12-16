#include "UI/DDLobbyWidget.h"
#include "UI/DDPlayerListWidget.h"
#include "UI/DDKeyHintWidget.h"
#include "UI/DDUIStyle.h"
#include "UI/DDEquipmentUIHelper.h"
#include "System/DDLobbyGameState.h"
#include "System/DDLobbyPlayerState.h"
#include "System/DDGameInstance.h"
#include "UI/DDUISubsystem.h"
#include "Lobby/Enums/DDLobbyEnums.h"
#include "Lobby/GameState/DDListenGameState.h"
#include "Lobby/PlayerState/DDListenPlayerState.h"
#include "Lobby/Settings/DDLobbySettings.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "DDLobby"

// ───────── 생명주기 ─────────

void UDDLobbyWidget::NativePreConstruct()
{
    Super::NativePreConstruct();
    ApplyStyle();
}

void UDDLobbyWidget::BindData()
{
    Super::BindData();

    LastCountdownNumber = INDEX_NONE;
    bPunching = false;
    AppliedEmptySlotCount = INDEX_NONE;

    // 빈 자리 수 = 최대 인원 (세션 최대 인원과 같은 값, 설정은 한 곳에)
    // Lobby 스택이면 RefreshListenLobby가 방 정원(LobbyData.MaxPlayer)으로 다시 맞춘다
    if (const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>())
    {
        PlayerList->SetEmptySlotCount(GameInstance->MaxPlayers);
    }
    else
    {
        PlayerList->SetEmptySlotCount(UDDLobbySettings::Get().MaxPlayers);
    }

    TryBindPlayerState();
    RefreshMyEquipment();   // PlayerState가 아직 없어도 기본 장비로 먼저 표시
    RefreshLobby();

    GetWorld()->GetTimerManager().SetTimer(
        RefreshTimerHandle, this, &UDDLobbyWidget::RefreshLobby, RefreshInterval, true);
}

void UDDLobbyWidget::UnbindData()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RefreshTimerHandle);
    }

    if (ADDLobbyPlayerState* LobbyPlayerState = BoundPlayerState.Get())
    {
        LobbyPlayerState->OnEquipmentChanged.Remove(EquipmentChangedHandle);
    }
    BoundPlayerState.Reset();
    EquipmentChangedHandle.Reset();

    if (ADDListenPlayerState* ListenPlayerState = BoundListenPlayerState.Get())
    {
        ListenPlayerState->OnRequestRejected.Remove(RequestRejectedHandle);
    }
    BoundListenPlayerState.Reset();
    RequestRejectedHandle.Reset();

    Super::UnbindData();
}

void UDDLobbyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // 카운트다운 숫자 "툭": 크게 나타났다가 1.0으로 줄어든다
    if (bPunching && Border_Countdown)
    {
        PunchElapsed += InDeltaTime;
        const float Alpha = FMath::Clamp(PunchElapsed / CountdownPunchDuration, 0.f, 1.f);
        const float Eased = 1.f - FMath::Pow(1.f - Alpha, 3.f);   // EaseOutCubic
        const float Scale = FMath::Lerp(CountdownPunchScale, 1.f, Eased);
        Border_Countdown->SetRenderScale(FVector2D(Scale, Scale));
        bPunching = Alpha < 1.f;
    }
}

void UDDLobbyWidget::PlayReadyKeyFeedback()
{
    if (KeyHint_Ready)
    {
        KeyHint_Ready->PlayPressFeedback();
    }
}

// ───────── 모양 ─────────

void UDDLobbyWidget::ApplyStyle()
{
    if (!Border_Status || !Txt_ReadyCount || !Txt_Status
        || !VBox_Countdown || !Border_Countdown || !Txt_Countdown || !Txt_CountdownLabel
        || !Border_Hints || !Border_MyEquipment || !Border_WeaponIcon || !Img_MyWeapon || !Txt_MyWeapon
        || !Border_ArmorIcon || !Img_MyArmor || !Txt_MyArmor)
    {
        return;
    }

    CachedStyle = UDDUIStyle::Get();
    if (!CachedStyle)
    {
        return;
    }

    // HUD 판: 배경색을 살짝 비치게 (게임 화면 위에 얹으므로)
    FLinearColor HudFill = CachedStyle->Background;
    HudFill.A = 0.9f;

    Border_Status->SetBrush(CachedStyle->MakeRoundedBrush(HudFill, 26.f));
    Border_Status->SetPadding(FMargin(24.f, 10.f));

    Border_Hints->SetBrush(CachedStyle->MakeRoundedBrush(HudFill, 18.f));
    Border_Hints->SetPadding(FMargin(24.f, 12.f));

    Border_MyEquipment->SetBrush(CachedStyle->MakeRoundedBrush(HudFill, 18.f));
    Border_MyEquipment->SetPadding(FMargin(14.f, 12.f));

    // 카운트다운 원: SizeBox(220 x 220) 안에서 반지름 110 → 원
    FLinearColor CountdownFill = CachedStyle->Background;
    CountdownFill.A = 0.85f;
    Border_Countdown->SetBrush(CachedStyle->MakeRoundedBrush(CountdownFill, 110.f));
    Border_Countdown->SetHorizontalAlignment(HAlign_Center);
    Border_Countdown->SetVerticalAlignment(VAlign_Center);
    Border_Countdown->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

    // 장비 아이콘 칸
    for (UBorder* IconBorder : { Border_WeaponIcon.Get(), Border_ArmorIcon.Get() })
    {
        IconBorder->SetBrush(CachedStyle->MakeRoundedBrush(CachedStyle->PanelRaised, 12.f));
        IconBorder->SetPadding(FMargin(10.f));
        IconBorder->SetHorizontalAlignment(HAlign_Center);
        IconBorder->SetVerticalAlignment(VAlign_Center);
    }
    for (UImage* Icon : { Img_MyWeapon.Get(), Img_MyArmor.Get() })
    {
        Icon->SetDesiredSizeOverride(FVector2D(28.f, 28.f));
        Icon->SetColorAndOpacity(CachedStyle->TextMain);
    }

    // 글자: 스타일 에셋에 글꼴이 없으면 WBP 글꼴 유지
    auto MakeFont = [](const FSlateFontInfo& StyleFont, const UTextBlock* Text, int32 Size, bool bBold)
    {
        FSlateFontInfo Font = StyleFont.HasValidFont() ? StyleFont : Text->GetFont();
        if (bBold && StyleFont.HasValidFont())
        {
            Font.TypefaceFontName = FName(TEXT("Bold"));
        }
        Font.Size = Size;
        return Font;
    };

    Txt_ReadyCount->SetFont(MakeFont(CachedStyle->TitleFont, Txt_ReadyCount, 24, false));
    Txt_ReadyCount->SetColorAndOpacity(FSlateColor(CachedStyle->Highlight));

    Txt_Status->SetFont(MakeFont(CachedStyle->BodyFont, Txt_Status, 15, false));
    Txt_Status->SetColorAndOpacity(FSlateColor(CachedStyle->TextSub));

    // 큰 숫자와 "곧 시작해요!"는 글꼴 외곽선으로 두꺼운 테두리
    FSlateFontInfo CountdownFont = MakeFont(CachedStyle->TitleFont, Txt_Countdown, 140, false);
    CountdownFont.OutlineSettings.OutlineSize = 6;
    CountdownFont.OutlineSettings.OutlineColor = CachedStyle->Outline;
    Txt_Countdown->SetFont(CountdownFont);
    Txt_Countdown->SetColorAndOpacity(FSlateColor(CachedStyle->Accent));

    FSlateFontInfo LabelFont = MakeFont(CachedStyle->TitleFont, Txt_CountdownLabel, 30, false);
    LabelFont.OutlineSettings.OutlineSize = 5;
    LabelFont.OutlineSettings.OutlineColor = CachedStyle->Outline;
    Txt_CountdownLabel->SetFont(LabelFont);
    Txt_CountdownLabel->SetColorAndOpacity(FSlateColor(CachedStyle->TextMain));

    for (UTextBlock* Text : { Txt_MyWeapon.Get(), Txt_MyArmor.Get() })
    {
        Text->SetFont(MakeFont(CachedStyle->BodyFont, Text, 15, true));
        Text->SetColorAndOpacity(FSlateColor(CachedStyle->TextMain));
    }

    // 카운트다운은 평소 숨김. 디자이너에서는 미리보기 옵션으로 확인
    const bool bShowCountdown = IsDesignTime() && bPreviewCountdown;
    VBox_Countdown->SetVisibility(bShowCountdown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (IsDesignTime())
    {
        Txt_Countdown->SetText(FText::AsNumber(3));
    }
}

// ───────── 갱신 ─────────

void UDDLobbyWidget::RefreshLobby()
{
    TryBindPlayerState();

    // Lobby 스택(ADDListenGameMode)이면 그쪽으로. 아니면 아래 기존 System 로비
    if (RefreshListenLobby())
    {
        return;
    }

    TArray<FDDPlayerListEntry> Entries;
    int32 ReadyCount = 0;

    // 내 PlayerState (목록에서 "(나)" 표시 + 아래 키 안내)
    const APlayerController* PlayerController = GetOwningPlayer();
    const ADDLobbyPlayerState* MyPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDLobbyPlayerState>() : nullptr;

    const ADDLobbyGameState* LobbyGameState = GetWorld()->GetGameState<ADDLobbyGameState>();
    if (LobbyGameState)
    {
        const APlayerState* HostPlayerState = LobbyGameState->GetHostPlayerState();
        for (const APlayerState* PlayerState : LobbyGameState->PlayerArray)
        {
            const ADDLobbyPlayerState* LobbyPlayerState = Cast<ADDLobbyPlayerState>(PlayerState);
            if (!LobbyPlayerState)
            {
                continue;
            }

            FDDPlayerListEntry& Entry = Entries.AddDefaulted_GetRef();
            Entry.PlayerName = LobbyPlayerState->GetPlayerName();
            Entry.bIsHost = (LobbyPlayerState == HostPlayerState);
            Entry.bIsLocalPlayer = (LobbyPlayerState == MyPlayerState);

            // 배지: 준비 = 하늘색 채움, 대기 = 흐린 테두리
            const bool bReady = LobbyPlayerState->IsLobbyReady();
            Entry.StatusText = bReady ? LOCTEXT("Ready", "준비") : LOCTEXT("Waiting", "대기");
            Entry.bStatusPositive = bReady;
            if (bReady)
            {
                ++ReadyCount;
            }
        }
    }
    PlayerList->SetEntries(Entries);

    // 내 준비 상태
    const bool bMyReady = MyPlayerState && MyPlayerState->IsLobbyReady();

    const float CountdownEndTime = LobbyGameState ? LobbyGameState->GetStartCountdownEndTime() : -1.f;
    const bool bCountingDown = CountdownEndTime >= 0.f;

    // 위 가운데: 준비 현황
    Txt_ReadyCount->SetText(FText::Format(LOCTEXT("ReadyCount", "준비 {0} / {1}"),
        FText::AsNumber(ReadyCount), FText::AsNumber(Entries.Num())));
    Txt_Status->SetText(bCountingDown
        ? LOCTEXT("AllReady", "모두 준비 완료!")
        : LOCTEXT("WaitAllReady", "모두 준비하면 자동으로 시작해요"));

    // 아래 가운데: 키 안내. 지금 해야 할 행동(준비하기)만 노랑
    KeyHint_Ready->SetActionText(bMyReady ? LOCTEXT("CancelReady", "준비 취소") : LOCTEXT("SetReady", "준비하기"));
    KeyHint_Ready->SetHighlighted(!bMyReady);

    // 준비 중에는 장비를 못 바꾸므로 E 안내를 흐리게
    KeyHint_Equipment->SetRenderOpacity(bMyReady ? 0.4f : 1.f);

    // 가운데: 카운트다운
    RefreshCountdown(CountdownEndTime, LobbyGameState ? LobbyGameState->GetServerWorldTimeSeconds() : 0.f);
}

void UDDLobbyWidget::RefreshCountdown(float CountdownEndTime, float ServerTime)
{
    if (CountdownEndTime < 0.f)
    {
        // 카운트다운이 취소됨 (누군가 준비 취소)
        if (LastCountdownNumber != INDEX_NONE)
        {
            LastCountdownNumber = INDEX_NONE;
            bPunching = false;
            VBox_Countdown->SetVisibility(ESlateVisibility::Collapsed);
        }
        return;
    }

    // 0은 보여주지 않는다 (0이 되면 곧바로 게임 맵으로 이동)
    const int32 Remaining = FMath::Max(1, FMath::CeilToInt(CountdownEndTime - ServerTime));
    if (Remaining == LastCountdownNumber)
    {
        return;
    }
    LastCountdownNumber = Remaining;

    Txt_Countdown->SetText(FText::AsNumber(Remaining));
    VBox_Countdown->SetVisibility(ESlateVisibility::HitTestInvisible);

    // 숫자가 바뀔 때마다 "툭" + 틱 소리
    PunchElapsed = 0.f;
    bPunching = true;
    Border_Countdown->SetRenderScale(FVector2D(CountdownPunchScale, CountdownPunchScale));

    if (CountdownTickSound)
    {
        UGameplayStatics::PlaySound2D(this, CountdownTickSound);
    }
}

// ───────── Lobby 스택 (팀전 로비) ─────────

bool UDDLobbyWidget::RefreshListenLobby()
{
    const ADDListenGameState* ListenGameState = GetWorld()->GetGameState<ADDListenGameState>();
    if (!ListenGameState)
    {
        return false;
    }

    TryBindListenPlayerState();

    const APlayerController* PlayerController = GetOwningPlayer();
    const ADDListenPlayerState* MyPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDListenPlayerState>() : nullptr;
    const bool bTeamMode = ListenGameState->GetMatchType() == EMatchType::Team;

    // 빈 자리 = 이 방의 정원 (세션 NumPublicConnections 기준)
    const int32 MaxPlayer = ListenGameState->GetLobbyData().MaxPlayer;
    if (MaxPlayer != AppliedEmptySlotCount)
    {
        AppliedEmptySlotCount = MaxPlayer;
        PlayerList->SetEmptySlotCount(MaxPlayer);
    }

    // 목록: 팀전이면 레드 → 블루 → 미배정 순, 색 동그라미 = 팀 색
    TArray<ADDListenPlayerState*> LobbyPlayers = ListenGameState->GetLobbyPlayers();
    if (bTeamMode)
    {
        LobbyPlayers.StableSort([](const ADDListenPlayerState& A, const ADDListenPlayerState& B)
        {
            return static_cast<uint8>(A.GetTeam()) < static_cast<uint8>(B.GetTeam());
        });
    }

    TArray<FDDPlayerListEntry> Entries;
    int32 ReadyCount = 0;
    for (const ADDListenPlayerState* ListenPlayerState : LobbyPlayers)
    {
        FDDPlayerListEntry& Entry = Entries.AddDefaulted_GetRef();
        Entry.PlayerName = ListenPlayerState->GetPlayerName();
        Entry.bIsHost = ListenGameState->IsHost(ListenPlayerState);
        Entry.bIsLocalPlayer = (ListenPlayerState == MyPlayerState);
        Entry.PlayerColor = bTeamMode ? DDLobbyTeam::GetColor(ListenPlayerState->GetTeam()) : FLinearColor::Transparent;

        const bool bReady = ListenPlayerState->IsLobbyReady();
        Entry.StatusText = bReady ? LOCTEXT("Ready", "준비") : LOCTEXT("Waiting", "대기");
        Entry.bStatusPositive = bReady;
        if (bReady)
        {
            ++ReadyCount;
        }
    }
    PlayerList->SetEntries(Entries);

    const bool bMyReady = MyPlayerState && MyPlayerState->IsLobbyReady();
    const bool bIAmHost = MyPlayerState && ListenGameState->IsHost(MyPlayerState);
    const float CountdownEndTime = ListenGameState->GetStartCountdownEndTime();

    // 위 가운데: 준비 현황 + 시작을 막는 이유 (팀전이면 팀 인원도)
    Txt_ReadyCount->SetText(FText::Format(LOCTEXT("ReadyCount", "준비 {0} / {1}"),
        FText::AsNumber(ReadyCount), FText::AsNumber(Entries.Num())));

    const FText BlockText = GetStartBlockText(*ListenGameState);
    Txt_Status->SetText(bTeamMode
        ? FText::Format(LOCTEXT("TeamStatus", "팀전 · 레드 {0} : 블루 {1} · {2}"),
            FText::AsNumber(ListenGameState->CountTeam(ETeam::Red)),
            FText::AsNumber(ListenGameState->CountTeam(ETeam::Blue)), BlockText)
        : FText::Format(LOCTEXT("SoloStatus", "개인전 · {0}"), BlockText));

    // 아래 가운데: 키 안내
    KeyHint_Ready->SetActionText(bMyReady ? LOCTEXT("CancelReady", "준비 취소") : LOCTEXT("SetReady", "준비하기"));
    KeyHint_Ready->SetHighlighted(!bMyReady);
    KeyHint_Equipment->SetRenderOpacity(bMyReady ? 0.4f : 1.f);

    if (KeyHint_Team)
    {
        KeyHint_Team->SetActionText(LOCTEXT("SwitchTeam", "팀 바꾸기"));
        KeyHint_Team->SetVisibility(bTeamMode ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        KeyHint_Team->SetRenderOpacity(bMyReady ? 0.4f : 1.f);   // 준비 중에는 팀 변경 불가
    }
    if (KeyHint_Mode)
    {
        KeyHint_Mode->SetActionText(bTeamMode ? LOCTEXT("ToSolo", "개인전으로") : LOCTEXT("ToTeam", "팀전으로"));
        KeyHint_Mode->SetVisibility(bIAmHost ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    // 가운데: 카운트다운
    RefreshCountdown(CountdownEndTime, ListenGameState->GetServerWorldTimeSeconds());
    return true;
}

FText UDDLobbyWidget::GetStartBlockText(const ADDListenGameState& GameState)
{
    switch (GameState.GetStartBlock())
    {
    case EDDLobbyStartBlock::None:
        return LOCTEXT("BlockNone", "모두 준비 완료!");
    case EDDLobbyStartBlock::Traveling:
        return LOCTEXT("BlockTraveling", "게임으로 이동하는 중이에요");
    case EDDLobbyStartBlock::NotEnoughPlayers:
        return FText::Format(LOCTEXT("BlockNotEnough", "{0}명 이상 모여야 시작해요"),
            FText::AsNumber(UDDLobbySettings::Get().MinPlayersToStart));
    case EDDLobbyStartBlock::TeamUnassigned:
        return LOCTEXT("BlockUnassigned", "팀이 없는 사람이 있어요");
    case EDDLobbyStartBlock::TeamEmpty:
        return LOCTEXT("BlockTeamEmpty", "두 팀 모두 한 명 이상 있어야 해요");
    case EDDLobbyStartBlock::TeamUnbalanced:
        return LOCTEXT("BlockUnbalanced", "두 팀 인원을 맞춰야 시작해요");
    case EDDLobbyStartBlock::NotAllReady:
    default:
        return LOCTEXT("WaitAllReady", "모두 준비하면 자동으로 시작해요");
    }
}

void UDDLobbyWidget::TryBindListenPlayerState()
{
    if (BoundListenPlayerState.IsValid())
    {
        return;
    }

    const APlayerController* PlayerController = GetOwningPlayer();
    ADDListenPlayerState* ListenPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDListenPlayerState>() : nullptr;
    if (!ListenPlayerState)
    {
        return;   // 다음 RefreshLobby에서 다시
    }

    BoundListenPlayerState = ListenPlayerState;
    RequestRejectedHandle = ListenPlayerState->OnRequestRejected.AddUObject(this, &ThisClass::HandleRequestRejected);
}

void UDDLobbyWidget::HandleRequestRejected(EDDLobbyRejectReason Reason)
{
    const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
    if (UDDUISubsystem* UISubsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UDDUISubsystem>() : nullptr)
    {
        UISubsystem->ShowNotice(UDDUISubsystem::GetLobbyRejectText(Reason));
    }
}

// ───────── 내 장비 ─────────
// 장비 표시 / 선택은 아직 System(ADDLobbyPlayerState, UDDGameInstance) 기준. Lobby 스택에서는 기본 장비만 보인다

void UDDLobbyWidget::TryBindPlayerState()
{
    if (BoundPlayerState.IsValid())
    {
        return;
    }

    const APlayerController* PlayerController = GetOwningPlayer();
    ADDLobbyPlayerState* LobbyPlayerState = PlayerController ? PlayerController->GetPlayerState<ADDLobbyPlayerState>() : nullptr;
    if (!LobbyPlayerState)
    {
        return;   // 다음 RefreshLobby에서 다시
    }

    BoundPlayerState = LobbyPlayerState;
    EquipmentChangedHandle = LobbyPlayerState->OnEquipmentChanged.AddUObject(this, &ThisClass::HandleEquipmentChanged);
    RefreshMyEquipment();
}

void UDDLobbyWidget::HandleEquipmentChanged()
{
    RefreshMyEquipment();
}

void UDDLobbyWidget::RefreshMyEquipment()
{
    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    if (!GameInstance || !Txt_MyWeapon || !Txt_MyArmor || !Img_MyWeapon || !Img_MyArmor)
    {
        return;
    }

    // 복제 전이면 서버와 같은 기본 장비
    FName WeaponId = GameInstance->DefaultWeaponId;
    FName ArmorId = GameInstance->DefaultArmorId;
    if (const ADDLobbyPlayerState* LobbyPlayerState = BoundPlayerState.Get())
    {
        if (!LobbyPlayerState->GetWeaponId().IsNone())
        {
            WeaponId = LobbyPlayerState->GetWeaponId();
        }
        if (!LobbyPlayerState->GetArmorId().IsNone())
        {
            ArmorId = LobbyPlayerState->GetArmorId();
        }
    }

    const FDDItemCardData Weapon = DDEquipmentUI::MakeWeaponData(GameInstance, WeaponId, FallbackWeaponIcon);
    Txt_MyWeapon->SetText(Weapon.DisplayName);
    if (Weapon.Icon)
    {
        Img_MyWeapon->SetBrushFromTexture(Weapon.Icon);
    }

    const FDDItemCardData Armor = DDEquipmentUI::MakeArmorData(GameInstance, ArmorId, FallbackArmorIcon);
    Txt_MyArmor->SetText(Armor.DisplayName);
    if (Armor.Icon)
    {
        Img_MyArmor->SetBrushFromTexture(Armor.Icon);
    }
}

#undef LOCTEXT_NAMESPACE