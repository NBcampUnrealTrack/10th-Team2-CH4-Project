#pragma once

#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "DDHelmetPreviewWidget.generated.h"

UCLASS(Blueprintable)
class DONTDROP_API UDDHelmetPreviewWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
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
	bool CanSelectHelmet(int32 Index) const;
	bool CanSelectFace(int32 Index) const;
	bool bStandalonePreview = false;
	bool bPreviousCursor = false;
	UFUNCTION(BlueprintCallable, Category="Appearance", meta=(AllowPrivateAccess="true"))
	void ApplySelection();
};
