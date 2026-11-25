#pragma once

#include "Blueprint/UserWidget.h"
#include "DDHelmetPreviewWidget.generated.h"

UCLASS()
class DONTDROP_API UDDHelmetPreviewWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
private:
	int32 SelectedIndex = 0;
	int32 FaceIndex = 0;
	bool bPreviousCursor = false;
	void ApplySelection();
};
