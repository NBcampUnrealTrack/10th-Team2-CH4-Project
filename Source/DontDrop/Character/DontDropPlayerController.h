// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DontDropPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS(abstract)
class ADontDropPlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;
	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

public:
	// 캐릭터 제거 (서버)
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly)
	void OnCharacterDeath(AActor* SpectateTarget);

	// 관전 모드 전환 (소유 클라이언트)
	UFUNCTION(Client, Reliable)
	void ClientEnterSpectatorMode(AActor* SpectateTarget);
};
