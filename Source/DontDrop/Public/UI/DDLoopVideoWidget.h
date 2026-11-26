#pragma once

#include "CoreMinimal.h"
#include "UI/DDBaseWidget.h"
#include "DDLoopVideoWidget.generated.h"

class UImage;
class UMediaPlayer;
class UMediaSource;
class UMediaTexture;

// 반복 재생 영상 (메인 화면 배경 연출용)
// 흐름: MediaSource(mp4) → MediaPlayer(재생) → MediaTexture(화면) → Img_Video
// 소리는 나지 않는다 (MediaSoundComponent를 만들지 않음).
UCLASS(Abstract)
class DONTDROP_API UDDLoopVideoWidget : public UDDBaseWidget
{
    GENERATED_BODY()

protected:
    virtual void NativePreConstruct() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> Img_Video;

    /** 재생기 에셋 (Media Player) */
    UPROPERTY(EditAnywhere, Category = "Video")
    TObjectPtr<UMediaPlayer> MediaPlayer;

    /** 재생기와 연결된 화면 텍스처 (Media Texture) */
    UPROPERTY(EditAnywhere, Category = "Video")
    TObjectPtr<UMediaTexture> MediaTexture;

    /** 영상 파일 (File Media Source, 파일은 Content/Movies 안에 둘 것) */
    UPROPERTY(EditAnywhere, Category = "Video")
    TObjectPtr<UMediaSource> MediaSource;

    /** 영상 원본 해상도. ScaleBox가 비율을 계산할 때 쓴다 */
    UPROPERTY(EditAnywhere, Category = "Video")
    FVector2D VideoSize = FVector2D(1920.f, 1080.f);

private:
    void ApplyBrush();
};