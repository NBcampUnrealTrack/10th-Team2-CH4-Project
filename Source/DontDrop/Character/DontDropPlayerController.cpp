// Copyright Epic Games, Inc. All Rights Reserved.


#include "DontDropPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"

void ADontDropPlayerController::BeginPlay()
{
	Super::BeginPlay();

}

void ADontDropPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}
		}
	}
}

void ADontDropPlayerController::OnCharacterDeath(AActor* SpectateTarget)
{
	// 폰 제거
	
	// 관전 모드 전환 함수 호출
}

void ADontDropPlayerController::ClientEnterSpectatorMode_Implementation(AActor* SpectateTarget)
{
	// 폰 is valid 체크
	
	// 추후 존제하면 콜리전 및 조작을 비활성화
	// 지금은 리턴

	// 죽지않은 플레이어로 화면을 전환
	// 추후 파괴 처리 하지 않을경우 제거하지 않은 폰의 화면으로 전환 되지 않도록 조치 필요
}
