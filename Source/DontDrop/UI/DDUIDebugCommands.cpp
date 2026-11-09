#include "UI/DDUISubsystem.h"
#include "UI/DDUITypes.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if !UE_BUILD_SHIPPING

namespace DDUIDebug
{
    // 명령을 입력한 PIE 창의 UI 서브시스템 꺼내기
    UDDUISubsystem* GetUISubsystem(UWorld* World)
    {
        ULocalPlayer* LocalPlayer = World ? World->GetFirstLocalPlayerFromController() : nullptr;
        return LocalPlayer ? LocalPlayer->GetSubsystem<UDDUISubsystem>() : nullptr;
    }
}

// 예: DD.UI.ForceScreen Lobby
static FAutoConsoleCommandWithWorldAndArgs GDDForceScreenCommand(
    TEXT("DD.UI.ForceScreen"),
    TEXT("Force screen change. ex) DD.UI.ForceScreen Lobby"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
        [](const TArray<FString>& Args, UWorld* World)
{
    UDDUISubsystem* UISubsystem = DDUIDebug::GetUISubsystem(World);
    if (!UISubsystem || Args.Num() == 0)
    {
        return;
    }

    const int64 Value = StaticEnum<EDDScreen>()->GetValueByNameString(Args[0]);
    if (Value == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning, TEXT("[DD.UI.ForceScreen] Unknown screen: %s"), *Args[0]);
        return;
    }
    UISubsystem->DebugForceScreen(static_cast<EDDScreen>(Value));
}));

// 예: DD.UI.Notice Hello World
static FAutoConsoleCommandWithWorldAndArgs GDDNoticeCommand(
    TEXT("DD.UI.Notice"),
    TEXT("Show notice popup. ex) DD.UI.Notice Hello World"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
        [](const TArray<FString>& Args, UWorld* World)
{
    if (UDDUISubsystem* UISubsystem = DDUIDebug::GetUISubsystem(World))
    {
        // 띄어쓰기로 나뉜 단어들을 다시 한 문장으로
        UISubsystem->ShowNotice(FText::FromString(FString::Join(Args, TEXT(" "))));
    }
}));

#endif