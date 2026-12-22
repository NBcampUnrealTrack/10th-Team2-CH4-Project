#pragma once

#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "DDHelmetPreviewWidget.generated.h"

class ADDAppearancePreviewActor;
class ADontDropCharacter;
class UTextureRenderTarget2D;

UCLASS(Blueprintable)
class DONTDROP_API UDDHelmetPreviewWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
protected:
	UPROPERTY(BlueprintReadOnly, Category="Appearance")
	int32 SelectedIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category="Appearance")
	int32 FaceIndex = 0;
		UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectHelmet(int32 Index);
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectFace(int32 Index);
public:
	void OpenPreview();
	void ReadAppearanceSelection();
	FSimpleDelegate OnBackRequested;
private:
	FButtonStyle AppearanceButtonStyle;

	// 고르는 중인 외형을 보여주는 캐릭터 미리보기 (이 화면이 보일 때만 찍습니다)
	void UpdateCharacterPreview();
	UPROPERTY(Transient)
	TObjectPtr<ADDAppearancePreviewActor> PreviewActor;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> PreviewTarget;
	UPROPERTY(Transient)
	FSlateBrush PreviewBrush;
	TWeakObjectPtr<ADontDropCharacter> PreviewedCharacter;
	int32 PreviewedHelmet = INDEX_NONE;
	int32 PreviewedFace = INDEX_NONE;

	bool CanSelectHelmet(int32 Index) const;
	bool CanSelectFace(int32 Index) const;
	bool CanApplySelection() const;
	bool bStandalonePreview = false;
	bool bPreviousCursor = false;
	UFUNCTION(BlueprintCallable, Category="Appearance", meta=(AllowPrivateAccess="true"))
	void ApplySelection();
};
