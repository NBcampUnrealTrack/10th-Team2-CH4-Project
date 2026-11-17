// 26/11/13 Copyright Jinho Song

#pragma once

// Core include
#include "CoreMinimal.h"

// Base include
#include "Engine/GameInstance.h"

// UHT include
#include "DDLobbyInstance.generated.h"


UCLASS()
class DONTDROP_API UDDLobbyInstance : public UGameInstance
{
	GENERATED_BODY()

	// Methtods
public:
	// Life cycle Methtod
	virtual void Init() override;
	virtual void Shutdown() override;

protected:


	// Properties
public:

protected:

};
