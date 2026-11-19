// DDSessionKeys.h  (Source/DontDrop/System/)
#pragma once

#include "CoreMinimal.h"

// 세션 Extra Settings 키. 호스트가 올리고(GameMode) 세션 목록이 읽는다(UI).
namespace DDSessionKeys
{
    // 현재 방 인원 (Steam 검색 결과의 인원이 갱신되지 않아 직접 올림)
    inline const FName PlayerCount(TEXT("DD_PLAYERS"));
}