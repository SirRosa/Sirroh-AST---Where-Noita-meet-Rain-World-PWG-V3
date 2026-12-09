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
#include "Engine/World.h"
#include "Engine/NetDriver.h"
#include "Engine/NetConnection.h"
#include "CoreGlobals.h"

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
    FDelegateHandle Boot,NarrowBoot;
    TStrongObjectPtr<UObject> NarrowSource;
    FDelegateHandle StartupNetPre,StartupNetPost;
    TWeakObjectPtr<UNetConnection> StartupPeer;
    double StartupOwnedAt=-1.;
    struct FNetPhase {double Last=-1.;uint8 Mask=255;};
    FNetPhase StartupPhases[2];
    bool bAstHooks=false;
    TArray<TStrongObjectPtr<UObject>> Retained;
    // CP218: read-only, bounded host-side witness. Never modifies connection
    // policy, channels, time, actor ownership or NP. Only explicit harness run.
    void CaptureStartupNet(UWorld* World,float Delta,bool bAfterFlush){
        if(!World||!World->IsGameWorld()||World->GetNetMode()!=NM_ListenServer)return;
        auto* Driver=World->GetNetDriver();
        if(!Driver||Driver->ClientConnections.Num()!=1)return;
        auto* Conn=Driver->ClientConnections[0].Get();
        if(!IsValid(Conn))return;
        const double Now=FPlatformTime::Seconds();
        if(StartupPeer.Get()!=Conn){
            StartupPeer=Conn;StartupOwnedAt=-1.;
            StartupPhases[0]=FNetPhase{};StartupPhases[1]=FNetPhase{};
        }
        const bool bOwner=IsValid(Conn->OwningActor.Get());
        const bool bView=IsValid(Conn->ViewTarget.Get());
        const bool bOpen=Conn->GetConnectionState()==USOCK_Open;
        if(!bOpen||!bOwner)return;
        if(StartupOwnedAt<0.)StartupOwnedAt=Now;
        if(Now-StartupOwnedAt>12.)return;
        const double DriverAge=Driver->GetElapsedTime()-Conn->LastReceiveTime;
        const double RealAge=Now-Conn->LastReceiveRealtime;
        const bool bFresh=DriverAge<1.5;
        const bool bReady=Conn->IsNetReady();
        const uint8 Mask=uint8(bFresh)|(uint8(bReady)<<1)|(uint8(bView)<<2);
        auto& Phase=StartupPhases[bAfterFlush?1:0];
        if(Phase.Mask==Mask&&Now-Phase.Last<.10)return;
        Phase.Last=Now;Phase.Mask=Mask;
        UE_LOG(LogTemp,Display,TEXT("GP040_STARTUP_NET phase=%s frame=%llu wall=%.6f since_owned=%.6f delta=%.6f driver_age=%.6f real_age=%.6f fresh=%d net_ready=%d view=%d queued=%d buffered=%lld in_packet=%d out_packet=%d processed=%u"),
            bAfterFlush?TEXT("post"):TEXT("pre"),(unsigned long long)GFrameCounter,Now,Now-StartupOwnedAt,Delta,DriverAge,RealAge,
            int32(bFresh),int32(bReady),int32(bView),Conn->QueuedBits,(long long)Conn->SendBuffer.GetNumBits(),
            Conn->InPacketId,Conn->OutPacketId,Conn->LastProcessedFrame);
    }
    void StartupNetBefore(UWorld* W,ELevelTick,float Delta){CaptureStartupNet(W,Delta,false);}
    void StartupNetAfter(UWorld* W,ELevelTick,float Delta){CaptureStartupNet(W,Delta,true);}
    void WarmNarrowBeforeNetwork(){
        FCoreDelegates::GetOnPostEngineInit().Remove(NarrowBoot);NarrowBoot.Reset();
        if(!IsInGameThread()||!IsRunningGame())return;
        const double Start=FPlatformTime::Seconds();
        auto* Source=LoadObject<UWorld>(nullptr,TEXT("/Game/POIKit/L_AST_Showcase_PWG.L_AST_Showcase_PWG"));
        if(Source&&Source->PersistentLevel)NarrowSource.Reset(Source);
        UE_LOG(LogTemp,Display,TEXT("GP040_NARROW_PREWARM pre_network=1 ready=%d ms=%.3f"),
            int32(NarrowSource.IsValid()),(FPlatformTime::Seconds()-Start)*1000.);
    }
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
           FParse::Param(Cmd,TEXT("PWGv3GP040AuthoredNarrow"))&&
           FParse::Value(Cmd,TEXT("PWGv3Role="),Role)&&(Role==TEXT("host")||Role==TEXT("client")))
            NarrowBoot=FCoreDelegates::GetOnPostEngineInit().AddRaw(this,&FPWGv3Module::WarmNarrowBeforeNetwork);
        if(FParse::Param(Cmd,TEXT("PWGv3Harness"))&&FParse::Param(Cmd,TEXT("PWGv3Sandbox"))&&
           FParse::Param(Cmd,TEXT("PWGv3GP040StartupNetWitness"))&&
           FParse::Value(Cmd,TEXT("PWGv3Role="),Role)&&Role==TEXT("host")){
            StartupNetPre=FWorldDelegates::OnWorldPostActorTick.AddRaw(this,&FPWGv3Module::StartupNetBefore);
            StartupNetPost=FWorldDelegates::OnWorldTickEnd.AddRaw(this,&FPWGv3Module::StartupNetAfter);
        }
        if(FParse::Param(Cmd,TEXT("PWGv3Harness"))&&FParse::Param(Cmd,TEXT("PWGv3Sandbox"))&&
           FParse::Param(Cmd,TEXT("PWGv3CombatRigSlicedStartup"))&&FParse::Param(Cmd,TEXT("PWGv3CombatPrewarmPilot"))&&
           FParse::Value(Cmd,TEXT("PWGv3Role="),Role)&&Role==TEXT("client"))
            Boot=FCoreDelegates::GetOnPostEngineInit().AddRaw(this,&FPWGv3Module::WarmBeforeNetwork);
    }
    void ShutdownModule()override{
        if(Boot.IsValid())FCoreDelegates::GetOnPostEngineInit().Remove(Boot);
        if(NarrowBoot.IsValid())FCoreDelegates::GetOnPostEngineInit().Remove(NarrowBoot);
        NarrowSource.Reset();
        if(StartupNetPre.IsValid())FWorldDelegates::OnWorldPostActorTick.Remove(StartupNetPre);
        if(StartupNetPost.IsValid())FWorldDelegates::OnWorldTickEnd.Remove(StartupNetPost);
        if(bAstHooks)PWGv3PhysicsRuntime::RemoveAstInputHooks(this);
        Retained.Reset();
    }
};
}
IMPLEMENT_MODULE(FPWGv3Module, AST_PWGv3)
