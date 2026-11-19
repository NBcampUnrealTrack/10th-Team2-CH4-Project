// DDSessionKeys.h  (Source/DontDrop/System/)
#pragma once

#include "CoreMinimal.h"
#include "Misc/Base64.h"
#include "Containers/StringConv.h"

// 세션 Extra Settings 키와 값 변환. 호스트가 올리고(GameInstance/GameMode) 세션 목록이 읽는다(UI).
namespace DDSessionKeys
{
    // 현재 방 인원 (Steam 검색 결과의 인원이 갱신되지 않아 직접 올림)
    inline const FName PlayerCount(TEXT("DD_PLAYERS"));

    // 방 이름처럼 한글이 들어가는 문자열은 Steam 로비 데이터를 거치며 깨질 수 있다.
    // UTF-8 바이트를 Base64(영문·숫자만)로 바꿔 올리고, 읽을 때 되돌린다.
    // 접두사로 인코딩 여부를 구분해서 예전 방식으로 만든 방도 그대로 읽힌다.
    inline const TCHAR* EncodedPrefix = TEXT("b64:");

    inline FString EncodeText(const FString& Source)
    {
        if (Source.IsEmpty())
        {
            return Source;
        }

        const FTCHARToUTF8 Utf8(*Source);
        return EncodedPrefix + FBase64::Encode(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
    }

    inline FString DecodeText(const FString& Source)
    {
        if (!Source.StartsWith(EncodedPrefix))
        {
            return Source;   // 인코딩 안 된 값은 그대로
        }

        TArray<uint8> Bytes;
        if (!FBase64::Decode(Source.RightChop(FCString::Strlen(EncodedPrefix)), Bytes))
        {
            return Source;
        }

        const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
        return FString(Converted.Length(), Converted.Get());
    }
}