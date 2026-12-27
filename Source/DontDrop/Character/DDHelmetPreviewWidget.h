#pragma once

#include "Blueprint/UserWidget.h"
#include "Styling/SlateTypes.h"
#include "CharacterAppearanceRow.h"
#include "Combat/DDCombatTypes.h"
#include "DDHelmetPreviewWidget.generated.h"

class ADDAppearancePreviewActor;
class ADontDropCharacter;
class UDDBodyPaintCanvas;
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
	// 디자인을 고르는 중인 갑옷 종류. 실제로 입는 종류는 장비 창에서 정합니다.
	UPROPERTY(BlueprintReadOnly, Category="Appearance")
	EDDArmorType ArmorType = EDDArmorType::Medium;
		UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectHelmet(int32 Index);
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectFace(int32 Index);
	/** 디자인을 고를 갑옷 종류를 바꿉니다. */
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectArmorType(EDDArmorType Type);
	/** 고르는 중인 갑옷 종류의 디자인을 고릅니다. 능력치와는 상관없는 겉모습입니다. */
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectArmor(int32 Index);
	/** 고르는 중인 구역의 몸 색을 바꿉니다. 알파가 0이면 원래 몸 색입니다. */
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectBodyColor(EDDBodyRegion Region, FColor Color);
	/** 브러시나 지우개를 듭니다. Radius는 cm입니다. */
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void SelectPaintTool(bool bErase, FColor Color, float Radius);
	/** 미리보기 화면의 두 점(0~1) 사이를 칠합니다. 다음 틱에 반영됩니다. */
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void PaintLine(FVector2D From, FVector2D To);
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void UndoPaint();
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void ClearPaint();
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void RotatePreview(float Degrees);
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
	int32 PreviewedArmorDesign = INDEX_NONE;
	EDDArmorType PreviewedArmorType = EDDArmorType::Unarmored;
	bool bPreviewedArmor = true;

	// 고르는 중인 구역별 몸 색 (EDDBodyRegion 순서, 알파 0 = 원래 색)
	TArray<FColor> BodyColors;
	int32 SelectedTool = 0;	// 0~3은 구역(EDDBodyRegion), 그다음은 브러시와 지우개
	bool bShowArmor = true;
	TMap<EDDArmorType, int32> ArmorIndices;	// 갑옷 종류별로 고른 디자인

	// 몸에 직접 칠하기. 마우스 입력을 모아 두었다가 틱마다 한 번만 위치를 읽습니다.
	enum class EPaintInput : uint8 { Begin, Move, End };
	struct FPaintInput
	{
		EPaintInput Type;
		FVector2D Position;	// 미리보기 화면의 0~1 좌표
	};
	UPROPERTY(Transient)
	TObjectPtr<UDDBodyPaintCanvas> PaintCanvas;
	TArray<FPaintInput> PaintInputs;
	FVector2D LastPaintPosition = FVector2D::ZeroVector;
	FColor BrushColor = FColor(214, 48, 49);
	float BrushRadius = 4.f;
	bool IsPaintToolSelected() const;
	void ProcessPaintInputs();
	float GetBrushRadiusInView() const;
	TSharedRef<SWidget> MakePaintToolRow(const FSlateFontInfo& DetailFont);
	TSharedRef<SWidget> MakeBodyColorSection(const FSlateFontInfo& HeadingFont, const FSlateFontInfo& DetailFont);

	TConstArrayView<FDDArmorDesign> GetArmorDesigns() const;	// 고르는 중인 종류의 디자인
	TSharedRef<SWidget> MakeArmorTypeTabs(const FSlateFontInfo& DetailFont);
	bool CanSelectHelmet(int32 Index) const;
	bool CanSelectFace(int32 Index) const;
	bool CanApplySelection() const;
	void GoBack();	// 장비 창 안이면 장비 화면으로 돌아가고, 따로 띄웠으면 닫습니다.
	bool bStandalonePreview = false;
	bool bPreviousCursor = false;
	UFUNCTION(BlueprintCallable, Category="Appearance", meta=(AllowPrivateAccess="true"))
	void ApplySelection();
};
