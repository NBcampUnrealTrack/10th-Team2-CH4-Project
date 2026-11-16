#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DDHitVFXEditorLibrary.generated.h"

UCLASS()
class DONTDROP_API UDDHitVFXEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    // Editor maintenance: preserves existing emitters and adds explicit sprite scaling.
    UFUNCTION(BlueprintCallable, Category="Combat|VFX|Editor")
    static bool PrepareHitEffectScaling();
};
