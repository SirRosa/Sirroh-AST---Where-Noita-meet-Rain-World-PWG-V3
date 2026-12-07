#include "Modules/ModuleManager.h"
#include "Physics2D/PWGv3PlanarMode.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Engine/DataTable.h"
#include "Animation/AnimSequenceBase.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "HAL/PlatformTime.h"

// Opt-in sandbox integration only. The module remains inert outside the
// exact client startup pilot. Native combat code and NP are unmodified.
namespace {
constexpr int32 MaxWarmAssets=1024,MaxDepth=20,MaxFields=1000000;
struct FCombatWarmScan {
    TSet<FSoftObjectPath> Paths;
    int32 Fields=0;
    bool WalkStruct(const UStruct* Type,const void* Value,int32 Depth){
        if(!Type||!Value||Depth>MaxDepth)return false;
        for(TFieldIterator<FProperty> It(Type);It;++It)
            for(int32 I=0;I<It->ArrayDim;++I)
                if(!Walk(*It,It->ContainerPtrToValuePtr<void>(Value,I),Depth+1))return false;
        return true;
    }
    bool Walk(const FProperty* P,const void* Value,int32 Depth){
        if(!P||!Value||Depth>MaxDepth||++Fields>MaxFields)return false;
        if(const auto* Soft=CastField<FSoftObjectProperty>(P)){
            if(!Soft->PropertyClass||!Soft->PropertyClass->IsChildOf(UAnimSequenceBase::StaticClass()))return true;
            const auto Ref=Soft->GetPropertyValue(Value).ToSoftObjectPath();
            if(!Ref.IsNull()&&Ref.ToString().StartsWith(TEXT("/Game/Systems/Procedural_Combat/Animations/"))){
                Paths.Add(Ref);if(Paths.Num()>MaxWarmAssets)return false;
            }
        }else if(const auto* S=CastField<FStructProperty>(P)){
            return WalkStruct(S->Struct,Value,Depth);
        }else if(const auto* A=CastField<FArrayProperty>(P)){
            FScriptArrayHelper H(A,Value);
            for(int32 I=0;I<H.Num();++I)if(!Walk(A->Inner,H.GetRawPtr(I),Depth+1))return false;
        }
        // The two pinned native catalog row types contain nested structures
        // and arrays of soft animation references; do not recurse arbitrary
        // object references or load unrelated assets.
        return true;
    }
};
class FPWGv3Module final:public FDefaultModuleImpl {
    FDelegateHandle Boot;
    bool bAstHooks=false;
    TArray<TStrongObjectPtr<UObject>> Retained;
    void WarmBeforeNetwork(){
        FCoreDelegates::GetOnPostEngineInit().Remove(Boot);Boot.Reset();
        if(!IsInGameThread()||!IsRunningGame())return;
        const double Start=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("PWGv3_COMBAT_PREWARM_BEGIN pre_network=1"));
        FCombatWarmScan Scan;int32 Tables=0;
        // Exact catalog assets consumed by the existing startup path.
        for(const TCHAR* Name:{
            TEXT("/Game/Systems/Procedural_Combat/DT_Combat_MotionLibrary.DT_Combat_MotionLibrary"),
            TEXT("/Game/Systems/Procedural_Combat/DT_Combat_Motion_v3.DT_Combat_Motion_v3")}){
            auto* Table=LoadObject<UDataTable>(nullptr,Name);
            if(!Table||!Table->GetRowStruct()){
                UE_LOG(LogTemp,Warning,TEXT("PWGv3_COMBAT_PREWARM_INCOMPLETE table=%s"),Name);continue;
            }
            Retained.Emplace(Table);++Tables;
            for(const auto& Row:Table->GetRowMap())if(!Scan.WalkStruct(Table->GetRowStruct(),Row.Value,0)){
                UE_LOG(LogTemp,Warning,TEXT("PWGv3_COMBAT_PREWARM_BOUNDED_REFUSAL fields=%d paths=%d"),Scan.Fields,Scan.Paths.Num());
                Retained.Reset();return;
            }
        }
        auto Paths=Scan.Paths.Array();Paths.Sort([](const auto& A,const auto& B){return A.ToString()<B.ToString();});
        int32 Loaded=0,Missing=0;
        for(const auto& Path:Paths){
            auto* Asset=Cast<UAnimSequenceBase>(Path.TryLoad());
            if(!Asset){++Missing;UE_LOG(LogTemp,Warning,TEXT("PWGv3_COMBAT_PREWARM_MISSING asset=%s"),*Path.ToString());continue;}
            Retained.Emplace(Asset);++Loaded;
        }
        UE_LOG(LogTemp,Display,TEXT("PWGv3_COMBAT_PREWARM_END pre_network=1 tables=%d paths=%d loaded=%d missing=%d ms=%.3f"),
            Tables,Paths.Num(),Loaded,Missing,(FPlatformTime::Seconds()-Start)*1000.);
    }
public:
    void StartupModule()override{
        const TCHAR* Cmd=FCommandLine::Get();
        if(FParse::Param(Cmd,TEXT("PWGv3GP040NativeAstInput"))){
            bAstHooks=PWGv3PhysicsRuntime::InstallAstInputHooks(this);
            UE_LOG(LogTemp,Display,TEXT("GP040_AST_HOOKS installed=%d"),int32(bAstHooks));
        }
        FString Role;
        if(FParse::Param(Cmd,TEXT("PWGv3Harness"))&&FParse::Param(Cmd,TEXT("PWGv3Sandbox"))&&
           FParse::Param(Cmd,TEXT("PWGv3CombatRigSlicedStartup"))&&FParse::Param(Cmd,TEXT("PWGv3CombatPrewarmPilot"))&&
           FParse::Value(Cmd,TEXT("PWGv3Role="),Role)&&Role==TEXT("client"))
            Boot=FCoreDelegates::GetOnPostEngineInit().AddRaw(this,&FPWGv3Module::WarmBeforeNetwork);
    }
    void ShutdownModule()override{
        if(Boot.IsValid())FCoreDelegates::GetOnPostEngineInit().Remove(Boot);
        if(bAstHooks)PWGv3PhysicsRuntime::RemoveAstInputHooks(this);
        Retained.Reset();
    }
};
}
IMPLEMENT_MODULE(FPWGv3Module, AST_PWGv3)
