#include "Tools/DDHitVFXEditorLibrary.h"
#if WITH_EDITOR
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraScript.h"
#include "NiagaraScriptSource.h"
#include "NiagaraGraph.h"
#include "NiagaraNodeFunctionCall.h"
#include "NiagaraNodeAssignment.h"
#include "EdGraph/EdGraphSchema.h"
#include "ViewModels/Stack/NiagaraStackGraphUtilities.h"
#include "ViewModels/Stack/NiagaraParameterHandle.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

bool UDDHitVFXEditorLibrary::PrepareHitEffectScaling()
{
#if WITH_EDITOR
    UNiagaraScript* ScaleScript = LoadObject<UNiagaraScript>(nullptr, TEXT("/Niagara/Modules/Update/Size/ScaleSpriteSize.ScaleSpriteSize"));
    if (!ScaleScript) return false;
    for (const TCHAR* Path : { TEXT("/Game/CombatVFX/NS_Hit_Cartoon.NS_Hit_Cartoon"), TEXT("/Game/CombatVFX/NS_Guard_Cartoon.NS_Guard_Cartoon") })
    {
        UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, Path);
        if (!System) return false;
        System->Modify();
        const FNiagaraVariable Scale(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.HitEffectScale"));
        System->GetExposedParameters().SetParameterValue<float>(1.f, Scale, true);
        for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
        {
            const FVersionedNiagaraEmitterData* Data = Handle.GetInstance().GetEmitterData();
            UNiagaraScriptSource* Source = Data ? Cast<UNiagaraScriptSource>(Data->GraphSource) : nullptr;
            if (!Source || !Source->NodeGraph) return false;
            UNiagaraGraph* Graph = Source->NodeGraph;
            UNiagaraNodeOutput* Output = Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleUpdateScript);
            if (!Output) return false;
            UNiagaraNodeFunctionCall* ScaleNode = nullptr;
            for (UEdGraphNode* Node : Graph->Nodes)
            {
                UNiagaraNodeFunctionCall* Function = Cast<UNiagaraNodeFunctionCall>(Node);
                if (Function && Function->GetFunctionName() == TEXT("DDHitDamageScale")) ScaleNode = Function;
            }
            if (!ScaleNode) ScaleNode = FNiagaraStackGraphUtilities::AddScriptModuleToStack(ScaleScript, *Output, INDEX_NONE, TEXT("DDHitDamageScale"));
            if (!ScaleNode) return false;
            // Select uniform scaling explicitly; the stock module defaults vary by version.
            UEnum* ModeEnum = LoadObject<UEnum>(nullptr, TEXT("/Niagara/Enums/SpriteRenderer/ENiagara_ScaleSpriteSize.ENiagara_ScaleSpriteSize"));
            if (!ModeEnum) return false;
            for (UEdGraphPin* ModePin : ScaleNode->Pins)
            {
                if (ModePin->Direction == EGPD_Input && ModePin->PinName.ToString().Contains(TEXT("Scale Sprite Size Mode")))
                {
                    for (int32 Index = 0; Index < ModeEnum->NumEnums(); ++Index)
                        if (ModeEnum->GetDisplayNameTextByIndex(Index).ToString() == TEXT("Uniform"))
                            ModePin->GetSchema()->TrySetDefaultValue(*ModePin, ModeEnum->GetNameStringByIndex(Index));
                }
            }
            // Capture the existing initializer's size once, so update scaling never compounds.
            bool bHasInitialCapture = false;
            for (UEdGraphNode* Node : Graph->Nodes)
                if (Node->GetName().Contains(TEXT("DDHitInitialSize"))) bHasInitialCapture = true;
            if (!bHasInitialCapture)
            {
                UNiagaraNodeOutput* SpawnOutput = Graph->FindEquivalentOutputNode(ENiagaraScriptUsage::ParticleSpawnScript);
                if (!SpawnOutput) return false;
                UNiagaraNodeAssignment* Capture = FNiagaraStackGraphUtilities::AddParameterModuleToStack(
                    { FNiagaraVariable(FNiagaraTypeDefinition::GetVec2Def(), TEXT("Particles.Initial.SpriteSize")) },
                    *SpawnOutput, INDEX_NONE, { TEXT("Particles.SpriteSize") });
                Capture->Rename(*MakeUniqueObjectName(Graph, Capture->GetClass(), TEXT("DDHitInitialSize")).ToString(), Graph);
            }
            const FNiagaraParameterHandle Input = FNiagaraParameterHandle::CreateAliasedModuleParameterHandle(
                FNiagaraParameterHandle(TEXT("Module.Uniform Scale Factor")), ScaleNode);
            UEdGraphPin& Pin = FNiagaraStackGraphUtilities::GetOrCreateStackFunctionInputOverridePin(
                *ScaleNode, Input, FNiagaraTypeDefinition::GetFloatDef(), FGuid(), FGuid());
            FNiagaraStackGraphUtilities::SetLinkedParameterValueForFunctionInput(Pin, Scale, {Scale});
            Graph->NotifyGraphChanged();
        }
        System->RequestCompile(true);
        System->WaitForCompilationComplete(false, false);
        UPackage* Package = System->GetOutermost();
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        Args.SaveFlags = SAVE_NoError;
        const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        if (!UPackage::SavePackage(Package, System, *Filename, Args)) return false;
        UE_LOG(LogTemp, Display, TEXT("Hit scaling prepared: %s (%d emitters)"), Path, System->GetEmitterHandles().Num());
    }
    return true;
#else
    return false;
#endif
}
