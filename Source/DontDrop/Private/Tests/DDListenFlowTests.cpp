#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "PlayInEditorDataTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "System/DDGameState.h"
#include "System/DDMatchGameMode.h"
#include "Character/DontDropPlayerController.h"
#include "Combat/CombatComponent.h"
#include "Map/DDArenaManager.h"
#include "Map/DDFallDetector.h"
#include "UObject/UnrealType.h"

namespace
{
class FDDListenFlowCommand : public IAutomationLatentCommand
{
public:
	explicit FDDListenFlowCommand(FAutomationTestBase* InTest) : Test(InTest) {}
	virtual bool Update() override
	{
		if (!bStarted)
		{
			bStarted = true;
			StartedAt = FPlatformTime::Seconds();
			GameModeClass = LoadClass<ADDMatchGameMode>(nullptr, TEXT("/Game/Blueprint/System/BP_DDMatchGameMode.BP_DDMatchGameMode_C"));
			if (!GameModeClass) { Test->AddError(TEXT("Arena GameMode BP is missing")); return true; }
			UObject* Defaults = GameModeClass->GetDefaultObject();
			CountProperty = FindFProperty<FIntProperty>(GameModeClass, TEXT("PIETestPlayerCount"));
			AutoProperty = FindFProperty<FBoolProperty>(GameModeClass, TEXT("bAutoStartInPIE"));
			OldCount = CountProperty->GetPropertyValue_InContainer(Defaults);
			OldAuto = AutoProperty->GetPropertyValue_InContainer(Defaults);
			CountProperty->SetPropertyValue_InContainer(Defaults, 3);
			AutoProperty->SetPropertyValue_InContainer(Defaults, true);
			SavedDrivers = GEngine->NetDriverDefinitions;
			for (FNetDriverDefinition& Driver : GEngine->NetDriverDefinitions)
			{
				if (Driver.DefName == TEXT("GameNetDriver"))
				{
					Driver.DriverClassName = TEXT("/Script/OnlineSubsystemUtils.IpNetDriver");
					Driver.DriverClassNameFallback = Driver.DriverClassName;
				}
			}
			Settings = DuplicateObject<ULevelEditorPlaySettings>(GetDefault<ULevelEditorPlaySettings>(), GetTransientPackage());
			Settings->AddToRoot();
			Settings->SetPlayNetMode(PIE_ListenServer);
			Settings->SetPlayNumberOfClients(3);
			Settings->SetRunUnderOneProcess(true);
			FRequestPlaySessionParams Params;
			Params.EditorPlaySettings = Settings;
			Params.GlobalMapOverride = TEXT("/Game/Level/L_Arena");
			Params.GameModeOverride = GameModeClass;
			Params.bAllowOnlineSubsystem = false;
			GEditor->RequestPlaySession(Params);
			return false;
		}
		if (bEnding)
		{
			if (GEditor->PlayWorld) return false;
			CountProperty->SetPropertyValue_InContainer(GameModeClass->GetDefaultObject(), OldCount);
			AutoProperty->SetPropertyValue_InContainer(GameModeClass->GetDefaultObject(), OldAuto);
			GEngine->NetDriverDefinitions = SavedDrivers;
			Settings->RemoveFromRoot();
			return true;
		}
		if (FPlatformTime::Seconds() - StartedAt > 60.0)
		{
			Test->AddError(FString::Printf(TEXT("Listen server flow timed out at stage %d"), Stage));
			for (const FWorldContext& Context : GEngine->GetWorldContexts())
			{
				UWorld* W = Context.World();
				if (Context.WorldType != EWorldType::PIE || !W) continue;
				if (ADDGameState* GS = W->GetGameState<ADDGameState>())
				{
					const FMatchStateData D = GS->GetMatchData();
					Test->AddInfo(FString::Printf(TEXT("World %s mode %d phase %d alive %d ready %d"), *W->GetName(), int32(W->GetNetMode()), int32(D.Phase), D.AlivePlayerCount, D.ReadyPlayerCount));
				}
				for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PC = It->Get();
					Test->AddInfo(FString::Printf(TEXT("PC %s local %d pawn %s target %s Z %f"), *GetNameSafe(PC), PC->IsLocalController(), *GetNameSafe(PC->GetPawn()), *GetNameSafe(PC->GetViewTarget()), PC->GetPawn() ? PC->GetPawn()->GetActorLocation().Z : 0.f));
				}
				for (TActorIterator<ADDFallDetector> It(W); It; ++It) Test->AddInfo(FString::Printf(TEXT("Detector %s"), *It->GetName()));
			}
			End();
			return false;
		}
		TArray<UWorld*> Worlds;
		UWorld* Server = nullptr;
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if (Context.WorldType != EWorldType::PIE || !World || !World->GetGameState<ADDGameState>()) continue;
			Worlds.Add(World);
			if (World->GetNetMode() == NM_ListenServer) Server = World;
		}
		if (!Server) return false;
		CountProperty->SetPropertyValue_InContainer(Server->GetAuthGameMode(), 3);
		// Let this test exercise falls, not the map's shorter shrink schedule.
		for (TActorIterator<ADDArenaManager> It(Server); It; ++It)
		{
			FindFProperty<FFloatProperty>(ADDArenaManager::StaticClass(), TEXT("InitialDelay"))->SetPropertyValue_InContainer(*It, 3600.0f);
		}
		if (Worlds.Num() != 3) return false;
		ADDGameState* State = Server->GetGameState<ADDGameState>();
		if (Stage == 0)
		{
			for (UWorld* World : Worlds)
			{
				const FMatchStateData Data = World->GetGameState<ADDGameState>()->GetMatchData();
				if (Data.Phase != EMatchPhase::Playing || Data.AlivePlayerCount != 3) return false;
				if (!Cast<ADontDropPlayerController>(World->GetFirstPlayerController()))
				{
					Test->AddError(TEXT("Arena controller does not inherit DontDropPlayerController")); End(); return false;
				}
				APlayerController* Local = World->GetFirstPlayerController();
				if (!Local->GetPawn() || Local->GetViewTarget() != Local->GetPawn()) return false;
			}
			for (FConstPlayerControllerIterator It = Server->GetPlayerControllerIterator(); It; ++It)
			{
				APlayerController* PC = It->Get();
				if (PC && !PC->IsLocalController() && PC->GetPawn())
				{
					EliminatedId = PC->PlayerState->GetPlayerId();
					PC->GetPawn()->SetActorLocation(FVector(0, 0, -2000), false, nullptr, ETeleportType::TeleportPhysics);
					Stage = 1;
					break;
				}
			}
			return false;
		}
		if (Stage == 1)
		{
			bool bSawSpectator = false;
			for (UWorld* World : Worlds)
			{
				const FMatchStateData Data = World->GetGameState<ADDGameState>()->GetMatchData();
				if (Data.Phase != EMatchPhase::Playing || Data.AlivePlayerCount != 2) return false;
				APlayerController* Local = World->GetFirstPlayerController();
				if (Local && Local->PlayerState && Local->PlayerState->GetPlayerId() == EliminatedId)
				{
					const APawn* Target = Cast<APawn>(Local->GetViewTarget());
					if (!Local->PlayerState->IsOnlyASpectator() || Local->GetPawn() || !Target || !Target->GetPlayerState()
						|| Target->GetPlayerState()->GetPlayerId() == EliminatedId) return false;
					bSawSpectator = true;
				}
			}
			if (!bSawSpectator) return false;
			APlayerController* Host = Server->GetFirstPlayerController();
			if (!Host || !Host->GetPawn()) return false;
			Host->GetPawn()->SetActorLocation(FVector(0, 0, -2000), false, nullptr, ETeleportType::TeleportPhysics);
			Stage = 2;
			return false;
		}
		const FMatchStateData ServerData = State->GetMatchData();
		if (!ServerData.Result.bIsFinal) return false;
		for (UWorld* World : Worlds)
		{
			const FMatchStateData Data = World->GetGameState<ADDGameState>()->GetMatchData();
			if (!Data.Result.bIsFinal || Data.Result.WinnerPlayerId != ServerData.Result.WinnerPlayerId || Data.Result.Players.Num() != 3) return false;
		}
		for (FConstPlayerControllerIterator It = Server->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->GetPawn())
			{
				if (UCombatComponent* Combat = PC->GetPawn()->FindComponentByClass<UCombatComponent>()) Test->TestFalse(TEXT("Winner cannot attack after result"), Combat->CanAttack());
				if (ACharacter* Character = Cast<ACharacter>(PC->GetPawn())) Test->TestEqual(TEXT("Winner cannot move after result"), Character->GetCharacterMovement()->MovementMode.GetValue(), MOVE_None);
			}
		}
		Test->AddInfo(TEXT("Three networked PIE worlds: ready handshake, client fall, spectating, host fall and matching results verified."));
		End();
		return false;
	}
private:
	void End() { bEnding = true; GEditor->RequestEndPlayMap(); }
	FAutomationTestBase* Test;
	bool bStarted = false, bEnding = false, OldAuto = false;
	int32 Stage = 0, OldCount = 0, EliminatedId = INDEX_NONE;
	double StartedAt = 0;
	UClass* GameModeClass = nullptr;
	FIntProperty* CountProperty = nullptr;
	FBoolProperty* AutoProperty = nullptr;
	ULevelEditorPlaySettings* Settings = nullptr;
	TArray<FNetDriverDefinition> SavedDrivers;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDDListenFlowTest, "DontDrop.Integration.ThreePlayerListenFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDDListenFlowTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FDDListenFlowCommand(this));
	return true;
}
#endif
