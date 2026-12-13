// 26/12/10 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Subsystems/GameInstanceSubsystem.h"

// Advanced Sessions include
#include "BlueprintDataDefinitions.h"

// UHT include
#include "DDLobbyDebugUI.generated.h"

// Forward Declare
class SVerticalBox;
class SWidget;

// Session test panel. Toggle with the DD.Lobby.UI console command. Not created in Shipping.
UCLASS(Transient)
class UDDLobbyDebugUI : public UGameInstanceSubsystem
{
	GENERATED_BODY()

	// Methods
  public:
	// Subsystem Methods
	//
	// Create Condition
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	//
	// Initialize
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	//
	// Deinitialize
	virtual void Deinitialize() override;

	// UI Methods
	//
	// Toggle Panel
	void Toggle();

  private:
	// Panel Helper Methods
	//
	// Add To Viewport
	void AddPanel();
	//
	// Remove From Viewport
	void RemovePanel();
	//
	// Build Panel
	TSharedRef<SWidget> BuildPanel();
	//
	// Rebuild Search Results
	void RebuildResults();
	//
	// Status Text
	FText GetStatusText() const;
	//
	// Run Console Command
	void RunCommand(const FString& Command) const;

	// Input Helper Methods
	//
	// Apply Input Mode
	// Returns false while the local PlayerController does not exist yet (e.g. right after joining).
	bool ApplyInputMode(bool bShowCursor) const;
	//
	// Retry Input Mode
	void ScheduleInputModeRetry();

	// Callback Methods
	//
	// Map Loaded Callback
	void OnPostLoadMap(UWorld* LoadedWorld);
	//
	// Find Complete Callback
	UFUNCTION()
	void OnFindCompleted(bool bSuccess, const TArray<FBlueprintSessionResult>& Results);

	// Properties
  private:
	// Panel Properties
	//
	// Open State
	bool bOpen = false;
	//
	// Panel Widget
	TSharedPtr<SWidget> Panel;
	//
	// Search Results Box
	TSharedPtr<SVerticalBox> ResultsBox;

	// Handle Properties
	//
	// Post Load Map Handle
	FDelegateHandle PostLoadMapHandle;
	//
	// Input Mode Retry Timer
	FTimerHandle InputModeRetryTimer;
	//
	// Input Mode Retry Count
	int32 InputModeRetries = 0;
};
