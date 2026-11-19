// DDBounceLoaderWidget.h
// 통통 튀는 캡슐 3개 로딩 표시 (WBP_DDBounceLoader의 부모).
// 세션 목록의 "찾는 중", 접속 대기 화면에서 같이 쓴다.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DDBounceLoaderWidget.generated.h"

class UImage;

UCLASS(Abstract)
class DONTDROP_API UDDBounceLoaderWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 캡슐 하나 크기 (가로, 세로) */
	UPROPERTY(EditAnywhere, Category = "DD|Loader")
	FVector2D DotSize = FVector2D(30.f, 46.f);

	UPROPERTY(EditAnywhere, Category = "DD|Loader", meta = (ClampMin = "0"))
	float BounceHeight = 14.f;

	/** 한 번 튀는 데 걸리는 시간 */
	UPROPERTY(EditAnywhere, Category = "DD|Loader", meta = (ClampMin = "0.1"))
	float BouncePeriod = 0.9f;

	/** 옆 캡슐과의 시간 차이 → 물결처럼 보인다 */
	UPROPERTY(EditAnywhere, Category = "DD|Loader", meta = (ClampMin = "0"))
	float StepDelay = 0.15f;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_Dot0;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_Dot1;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Img_Dot2;

private:
	float Elapsed = 0.f;
};