#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDBaseWidget.generated.h"

class UDDUISubsystem;
// class ADDGameState;    // 서준님 헤더 머지 후 주석 해제
// class ADDPlayerState;  // 헤더 머지 후 주석 해제

UCLASS(Abstract)
class DONTDROP_API UDDBaseWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;	// BindData 호출
	virtual void NativeDestruct() override;		// UnbindData 호출
	

	virtual void BindData();	// 자식: Get으로 한 번 읽고 On-Changed 구독
	virtual void UnbindData();	// 자식: 구독 해제

	UDDUISubsystem* GetUISubsystem() const;
	// ADDGameState* GetDDGameState() const;
	// ADDPlayerState* GetOwningDDPlayerState() const;
};
