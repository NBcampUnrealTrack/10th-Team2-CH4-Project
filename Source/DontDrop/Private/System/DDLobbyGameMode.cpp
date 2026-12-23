#include "System/DDLobbyGameMode.h"
#include "Combat/CombatComponent.h"
#include "Combat/ArmorComponent.h"
#include "Combat/CombatEquipmentInterface.h"
#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Pawn.h"
#include "System/DDGameInstance.h"
#include "System/DDLobbyGameState.h"
#include "System/DDMatchTravelSubsystem.h"
#include "System/DDLobbyPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Character/DontDropPlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "System/DDSessionKeys.h"
#include "OnlineSubsystemUtils.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "TimerManager.h"

TSubclassOf<APlayerController> ADDLobbyGameMode::GetPlayerControllerClassToSpawnForSeamlessTravel(APlayerController* PreviousPlayerController)
{
	// Eliminated players return as lobby participants. The engine otherwise selects
	// ReplaySpectatorPlayerControllerClass before HandleStartingNewPlayer clears their flag.
	return PlayerControllerClass;
}

void ADDLobbyGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    if (!IsValid(NewPlayer) || !NewPlayer->PlayerState) return;
    NewPlayer->PlayerState->SetIsOnlyASpectator(false);
    NewPlayer->PlayerState->SetIsSpectator(false);
    NewPlayer->PlayerState->ForceNetUpdate();
    NewPlayer->ChangeState(NAME_Playing);

    // 리슨 서버에서 로컬 컨트롤러 = 호스트 (처음 접속, 경기 후 복귀 모두 여기를 지남)
    if (NewPlayer && NewPlayer->IsLocalController())
    {
        if (ADDLobbyGameState* LobbyGameState = GetGameState<ADDLobbyGameState>())
        {
            LobbyGameState->SetHostPlayerState(NewPlayer->PlayerState);
        }
    }

    Super::HandleStartingNewPlayer_Implementation(NewPlayer);

    if (ADDLobbyPlayerState* LobbyPlayerState = NewPlayer->GetPlayerState<ADDLobbyPlayerState>())
    {
        LobbyPlayerState->RestoreSavedLoadout();   // 추가: 돌아온 사람이면 이전 선택으로
        LobbyPlayerState->ApplyEquipmentToPawn();   // 새 캐릭터에 현재 장비 적용
    }

    if (ADontDropPlayerController* PC = Cast<ADontDropPlayerController>(NewPlayer))
    {
        PC->SetMatchSpectateTarget(nullptr);
        PC->ClientEnterLobby();
    }
    else NewPlayer->ClientGotoState(NAME_Playing);

    HandleLobbyReadyChanged();
}



ADDLobbyGameMode::ADDLobbyGameMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    bUseSeamlessTravel = true;
    PlayerControllerClass = ADontDropPlayerController::StaticClass();
    static ConstructorHelpers::FObjectFinder<UDataTable> Weapons(TEXT("/Game/CombatData/DT_Weaponss.DT_Weaponss"));
    if (Weapons.Succeeded()) LobbyWeaponTable = Weapons.Object;
    static ConstructorHelpers::FObjectFinder<UDataTable> Armors(TEXT("/Game/CombatData/DT_Armors.DT_Armors"));
    if (Armors.Succeeded()) LobbyArmorTable = Armors.Object;
    GameStateClass = ADDLobbyGameState::StaticClass();
    PlayerStateClass = ADDLobbyPlayerState::StaticClass();
	static ConstructorHelpers::FClassFinder<APawn> Character(TEXT("/Game/Characters/Blueprint/BP_DontDropCharacter"));
	if (Character.Succeeded()) LobbyCharacterClass = Character.Class;
}

void ADDLobbyGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bIsTraveling) return;

    for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        ACharacter* Character = IsValid(PC) ? PC->GetCharacter() : nullptr;
        if (!IsValid(Character)) continue;

        const double Z = Character->GetActorLocation().Z;
        if (Z > -1000.0 && Z < 5000.0) continue;

        // L_Lobby's central PlayerStart, then nearby spots if the center is occupied.
        const FVector Center(0.0, 0.0, 437.0);
        const double Spacing = 2.0 * Character->GetCapsuleComponent()->GetScaledCapsuleRadius() + 10.0;
        static const FIntPoint Offsets[] = {
            {0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1},
            {1, 1}, {-1, 1}, {1, -1}, {-1, -1}
        };
        for (const FIntPoint& Offset : Offsets)
        {
            const FVector Target = Center + FVector(Offset.X * Spacing, Offset.Y * Spacing, 0.0);
            if (Character->TeleportTo(Target, Character->GetActorRotation()))
            {
                UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
                Movement->StopMovementImmediately();
                Movement->ClearAccumulatedForces();
                Character->ForceNetUpdate();
                break;
            }
        }
    }
}

UClass* ADDLobbyGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{

    return LobbyCharacterClass ? LobbyCharacterClass.Get() : Super::GetDefaultPawnClassForController_Implementation(InController);
}


EDDLobbyWeaponResult ADDLobbyGameMode::TryApplyLobbyWeaponSelection(ADontDropPlayerController* Player, FName NewWeaponID)
{
    if (!HasAuthority() || !GetWorld() || GetWorld()->GetAuthGameMode() != this || bIsTraveling)
        return EDDLobbyWeaponResult::NotInLobby;
    if (!IsValid(Player) || Player->GetWorld() != GetWorld() || !Player->HasAuthority())
        return EDDLobbyWeaponResult::InvalidPlayer;
    const FDDWeaponRow* Row = !NewWeaponID.IsNone() && LobbyWeaponTable
        && LobbyWeaponTable->GetRowStruct() == FDDWeaponRow::StaticStruct()
        ? LobbyWeaponTable->FindRow<FDDWeaponRow>(NewWeaponID, TEXT("LobbyWeapon"), false) : nullptr;
    if (!Row || !UCombatComponent::ValidateWeapon(*Row)) return EDDLobbyWeaponResult::InvalidWeaponID;
    if (APawn* Pawn = Player->GetPawn())
    {
        UCombatComponent* Combat = Pawn->FindComponentByClass<UCombatComponent>();
        if (!Combat || !Combat->InitializeWeapon(NewWeaponID)) return EDDLobbyWeaponResult::EquipmentUnavailable;
    }
    Player->SelectedLobbyWeaponID = NewWeaponID;
    Player->ForceNetUpdate();
    return EDDLobbyWeaponResult::Success;
}

EDDLobbyWeaponResult ADDLobbyGameMode::TryInitializeEquipment(ADontDropPlayerController* Player, FName WeaponID, FName ArmorID)
{
    if (!HasAuthority() || !GetWorld() || GetWorld()->GetAuthGameMode() != this || bIsTraveling)
        return EDDLobbyWeaponResult::NotInLobby;
    if (!IsValid(Player) || Player->GetWorld() != GetWorld() || !Player->HasAuthority())
        return EDDLobbyWeaponResult::InvalidPlayer;
    const FDDWeaponRow* Weapon = !WeaponID.IsNone() && LobbyWeaponTable
        && LobbyWeaponTable->GetRowStruct() == FDDWeaponRow::StaticStruct()
        ? LobbyWeaponTable->FindRow<FDDWeaponRow>(WeaponID, TEXT("LobbyEquipment"), false) : nullptr;
    if (!Weapon || !UCombatComponent::ValidateWeapon(*Weapon)) return EDDLobbyWeaponResult::InvalidWeaponID;
    const FDDArmorRow* Armor = !ArmorID.IsNone() && LobbyArmorTable
        && LobbyArmorTable->GetRowStruct() == FDDArmorRow::StaticStruct()
        ? LobbyArmorTable->FindRow<FDDArmorRow>(ArmorID, TEXT("LobbyEquipment"), false) : nullptr;
    if (!Armor || !UArmorComponent::ValidateArmor(*Armor)) return EDDLobbyWeaponResult::InvalidArmorID;
    if (APawn* Pawn = Player->GetPawn())
    {
        if (!Pawn->GetClass()->ImplementsInterface(UCombatEquipmentInterface::StaticClass())
            || !ICombatEquipmentInterface::Execute_InitializeCombatEquipment(Pawn, WeaponID, ArmorID))
            return EDDLobbyWeaponResult::EquipmentUnavailable;
    }
    Player->SelectedLobbyWeaponID = WeaponID;
    Player->SelectedLobbyArmorID = ArmorID;
    Player->ForceNetUpdate();
    return EDDLobbyWeaponResult::Success;
}

bool ADDLobbyGameMode::StartGame()
{
    if (bIsTraveling)
    {
        return false;   // 중복 요청 방지
    }

    const UDDGameInstance* GameInstance = GetGameInstance<UDDGameInstance>();
    UDDMatchTravelSubsystem* TravelSubsystem = GameInstance ? GetGameInstance()->GetSubsystem<UDDMatchTravelSubsystem>() : nullptr;

    if (!HasAuthority() || !GameInstance || !TravelSubsystem || !GameState)
    {
        return false;
    }

    TArray<APlayerState*> Participants;
    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        Participants.Add(PlayerState);
    }

    if (!TravelSubsystem->PrepareMatchFromLobby(Participants))
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDLobbyGameMode::StartGame] PrepareMatchFromLobby failed (Players: %d)"),
            Participants.Num());
        return false;
    }

    bIsTraveling = true;
    const FString TravelURL = FString::Printf(TEXT("%s?listen"), *TravelSubsystem->GetRoundMaps()[0].ToString());
    UE_LOG(LogTemp, Log, TEXT("[DDLobbyGameMode::StartGame] ServerTravel: %s"), *TravelURL);
    if (!GetWorld()->ServerTravel(TravelURL))
    {
        bIsTraveling = false;
        TravelSubsystem->ClearPendingMatch();
        UE_LOG(LogTemp, Error, TEXT("Lobby ServerTravel rejected: %s"), *TravelURL);
        return false;
    }
    return true;
}

void ADDLobbyGameMode::HandleLobbyReadyChanged()
{
    if (bIsTraveling)
    {
        return;
    }

    int32 TotalCount = 0;
    int32 ReadyCount = 0;
    for (const APlayerState* PlayerState : GameState->PlayerArray)
    {
        if (const ADDLobbyPlayerState* LobbyPlayerState = Cast<ADDLobbyPlayerState>(PlayerState))
        {
            ++TotalCount;
            if (LobbyPlayerState->IsLobbyReady())
            {
                ++ReadyCount;
            }
        }
    }

    const bool bAllReady = (TotalCount >= MinParticipantsToStart && ReadyCount == TotalCount);
    if (bAllReady)
    {
        StartCountdown();
    }
    else
    {
        CancelCountdown();
    }
}

void ADDLobbyGameMode::Logout(AController* Exiting)
{
    if (!GetWorld() || GetWorld()->bIsTearingDown || (Exiting && Exiting->IsLocalController()))
    {
        Super::Logout(Exiting);
        return;
    }
    // Logout 시점에는 나가는 사람이 아직 PlayerArray에 남아 있어서 1을 뺀다
    const int32 Remaining = GameState ? GameState->PlayerArray.Num() - 1 : 1;
    UpdateSessionPlayerCount(FMath::Max(1, Remaining));

    Super::Logout(Exiting);

    // 나간 플레이어의 PlayerState가 목록에서 빠진 뒤에 다시 판단
    GetWorldTimerManager().SetTimerForNextTick(this, &ADDLobbyGameMode::HandleLobbyReadyChanged);
}

void ADDLobbyGameMode::StartCountdown()
{
    if (GetWorldTimerManager().IsTimerActive(StartCountdownTimerHandle))
    {
        return;   // 이미 진행 중
    }

    if (ADDLobbyGameState* LobbyGameState = GetGameState<ADDLobbyGameState>())
    {
        LobbyGameState->SetStartCountdownEndTime(LobbyGameState->GetServerWorldTimeSeconds() + StartCountdownSeconds);
    }
    GetWorldTimerManager().SetTimer(StartCountdownTimerHandle, this,
        &ADDLobbyGameMode::HandleCountdownFinished, StartCountdownSeconds, false);

    UE_LOG(LogTemp, Log, TEXT("[DDLobbyGameMode::StartCountdown] %.1f sec"), StartCountdownSeconds);
}

void ADDLobbyGameMode::CancelCountdown()
{
    if (!GetWorldTimerManager().IsTimerActive(StartCountdownTimerHandle))
    {
        return;
    }

    GetWorldTimerManager().ClearTimer(StartCountdownTimerHandle);
    if (ADDLobbyGameState* LobbyGameState = GetGameState<ADDLobbyGameState>())
    {
        LobbyGameState->SetStartCountdownEndTime(-1.f);
    }

    UE_LOG(LogTemp, Log, TEXT("[DDLobbyGameMode::CancelCountdown]"));
}

void ADDLobbyGameMode::HandleCountdownFinished()
{
    if (!StartGame())
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDLobbyGameMode::HandleCountdownFinished] StartGame failed"));
        if (ADDLobbyGameState* LobbyGameState = GetGameState<ADDLobbyGameState>())
        {
            LobbyGameState->SetStartCountdownEndTime(-1.f);
        }
    }
}

void ADDLobbyGameMode::UpdateSessionPlayerCount(int32 PlayerCount)
{
    const IOnlineSessionPtr Sessions = Online::GetSessionInterface(GetWorld());
    if (!Sessions.IsValid())
    {
        return;
    }

    FOnlineSessionSettings* Settings = Sessions->GetSessionSettings(NAME_GameSession);
    if (!Settings)
    {
        return;
    }

    Settings->Set(DDSessionKeys::PlayerCount, PlayerCount, EOnlineDataAdvertisementType::ViaOnlineService);
    Sessions->UpdateSession(NAME_GameSession, *Settings, true);
}

void ADDLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);
    UpdateSessionPlayerCount(GameState ? GameState->PlayerArray.Num() : 1);
}
