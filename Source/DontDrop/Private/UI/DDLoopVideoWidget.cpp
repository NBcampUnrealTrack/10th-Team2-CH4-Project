#include "UI/DDLoopVideoWidget.h"
#include "Components/Image.h"
#include "MediaPlayer.h"
#include "MediaSource.h"
#include "MediaTexture.h"

void UDDLoopVideoWidget::NativePreConstruct()
{
    Super::NativePreConstruct();
    ApplyBrush();   // 디자이너에서도 크기와 비율을 확인할 수 있게
}

void UDDLoopVideoWidget::NativeConstruct()
{
    Super::NativeConstruct();
    ApplyBrush();

    if (!MediaPlayer || !MediaSource)
    {
        UE_LOG(LogTemp, Warning, TEXT("[DDLoopVideoWidget] MediaPlayer 또는 MediaSource가 비어 있어요"));
        return;
    }

    if (MediaTexture)
    {
        MediaTexture->SetMediaPlayer(MediaPlayer);
        MediaTexture->UpdateResource();
    }

    MediaPlayer->PlayOnOpen = true;
    MediaPlayer->SetLooping(true);
    MediaPlayer->OpenSource(MediaSource);
}

void UDDLoopVideoWidget::NativeDestruct()
{
    // 화면이 바뀌면 재생기를 닫아 디코딩을 멈춘다
    if (MediaPlayer)
    {
        MediaPlayer->Close();
    }

    Super::NativeDestruct();
}

void UDDLoopVideoWidget::ApplyBrush()
{
    if (!Img_Video || !MediaTexture)
    {
        return;
    }

    // 미디어 텍스처는 열리기 전엔 크기가 없어서, 원본 해상도를 직접 넣어 둔다
    FSlateBrush Brush;
    Brush.SetResourceObject(MediaTexture);
    Brush.ImageSize = VideoSize;
    Brush.DrawAs = ESlateBrushDrawType::Image;
    Img_Video->SetBrush(Brush);
}