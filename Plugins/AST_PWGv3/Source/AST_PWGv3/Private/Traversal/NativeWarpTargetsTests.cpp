#include "Traversal/NativeWarpTargets.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MotionWarpingComponent.h"
#include "Components/SceneComponent.h"
#include "UObject/UnrealType.h"

namespace {
using namespace pwg::traversal;
struct FValidProvider final : Provider {
    Evidence resolve(const Ref&,const View& V) const override { return {Availability::Valid,V.tick,V.receipt,{12,34,1,0,0,0}}; }
    Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& V) const override {
        return {Availability::Valid,V.tick,V.receipt};
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NativeTargetsTest,"PWGv3.GP040.NativeWarpTargets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGP040NativeTargetsTest::RunTest(const FString&) {
    using namespace pwg::traversal;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("world"),World)) return false;
    World->InitializeNewWorld(UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false));
    AActor* Owner=World->SpawnActor<AActor>();
    if(!TestNotNull(TEXT("owner"),Owner)) { World->DestroyWorld(false); return false; }
    auto* Warp=NewObject<UMotionWarpingComponent>(Owner);
    Owner->AddInstanceComponent(Warp);
    {
        FNativeWarpTargets Bridge;
        Scope S{1,2,3,4}; Plan P; P.scope=S; P.sequence=10; P.startTick=100; P.expiresTick=200; P.profile=1;
        P.targets[0]={Source::Terrain,1,1,1,1}; P.required={1,1,1,1}; P.grips={0,1,0,0};
        View V{S,100,1,88,true}; FValidProvider Provider;
        Decision D=begin(P,V,Provider);
        FWarpBinding Front{TEXT("FrontLedge"),Role::Front,FQuat::Identity,FVector::ZeroVector};
        TArray<FWarpBinding> Bindings{Front};
        const auto Lease=Bridge.Acquire(Warp,S,P.sequence);
        TestTrue(TEXT("acquire"),Lease.IsValid());
        TestFalse(TEXT("no implicit takeover"),Bridge.Acquire(Warp,S,11).IsValid());
        TestTrue(TEXT("publish"),Bridge.Publish(Lease,1,D,V,FVector(1000,7,2000),Bindings)==EWarpPublish::Published);
        const auto* Target=Warp->FindWarpTarget(Front.Name);
        TestNotNull(TEXT("native target"),Target);
        if(Target) {
            TestTrue(TEXT("canonical local plus origin"),Target->GetTargetTrasform().GetLocation().Equals(FVector(1012,7,2034)));
            TestNotNull(TEXT("identity anchor"),Target->Component.Get());
            TestNull(TEXT("not attached to live body"),Target->Component.Get()->GetAttachParent());
        }
        TestEqual(TEXT("bounded anchor"),Bridge.OwnedAnchorCount(),uint32(1));
        auto* FirstAnchor=Target?Target->Component.Get():nullptr;
        TestTrue(TEXT("duplicate serial stale"),Bridge.Publish(Lease,1,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Stale);
        TestTrue(TEXT("same lease update"),Bridge.Publish(Lease,2,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Published);
        TestTrue(TEXT("reuse within lease"),Warp->FindWarpTarget(Front.Name)->Component.Get()==FirstAnchor);
        Decision Missing=D; Missing.outcome=Outcome::AwaitView;
        TestTrue(TEXT("missing view suspends"),Bridge.Publish(Lease,3,Missing,V,FVector::ZeroVector,Bindings)==EWarpPublish::Suspended);
        TestNull(TEXT("no stale warp during resync"),Warp->FindWarpTarget(Front.Name));
        TestEqual(TEXT("no anchor after suspend"),Bridge.OwnedAnchorCount(),uint32(0));
        TestTrue(TEXT("replay older tick allowed with fresh presentation serial"),
            Bridge.Publish(Lease,4,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Published);
        auto Bad=Bindings; Bad.Add(Front);
        TestTrue(TEXT("duplicate names reject atomically"),Bridge.Publish(Lease,5,D,V,FVector::ZeroVector,Bad)==EWarpPublish::Invalid);
        TestNull(TEXT("no partial target after invalid"),Warp->FindWarpTarget(Front.Name));
        TestTrue(TEXT("restore"),Bridge.Publish(Lease,6,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Published);
        Warp->AddOrUpdateWarpTargetFromTransform(TEXT("BackFloor"),FTransform(FVector(99,0,0)));
        auto Conflict=Bindings; Conflict.Add({TEXT("BackFloor"),Role::Front,FQuat::Identity,FVector::ZeroVector});
        TestTrue(TEXT("foreign target conflict"),Bridge.Publish(Lease,7,D,V,FVector::ZeroVector,Conflict)==EWarpPublish::Conflict);
        TestNull(TEXT("own target cleared on conflict"),Warp->FindWarpTarget(Front.Name));
        TestNotNull(TEXT("foreign target preserved"),Warp->FindWarpTarget(TEXT("BackFloor")));
        TestTrue(TEXT("restore after conflict"),Bridge.Publish(Lease,8,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Published);
        Warp->AddOrUpdateWarpTargetFromTransform(Front.Name,FTransform(FVector(777,0,0)));
        TestTrue(TEXT("release"),Bridge.Release(Lease,9));
        TestTrue(TEXT("new native owner preserved"),Warp->FindWarpTarget(Front.Name)->GetTargetTrasform().GetLocation().Equals(FVector(777,0,0)));
        Warp->RemoveWarpTarget(Front.Name);
        const auto NewLease=Bridge.Acquire(Warp,S,P.sequence); // same action after correction, new instance
        TestTrue(TEXT("generation changes"),NewLease.Generation!=Lease.Generation);
        TestTrue(TEXT("new publish"),Bridge.Publish(NewLease,1,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Published);
        TestFalse(TEXT("old callback cannot release replacement"),Bridge.Release(Lease,1000));
        TestTrue(TEXT("old callback cannot publish"),Bridge.Publish(Lease,1001,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Stale);
        TestNotNull(TEXT("replacement retained"),Warp->FindWarpTarget(Front.Name));
        TestFalse(TEXT("stale release serial"),Bridge.Release(NewLease,1));
        auto WrongView=V; ++WrongView.tick;
        TestTrue(TEXT("mixed ticks reject"),Bridge.Publish(NewLease,2,D,WrongView,FVector::ZeroVector,Bindings)==EWarpPublish::Invalid);
        TestTrue(TEXT("final publish"),Bridge.Publish(NewLease,3,D,V,FVector::ZeroVector,Bindings)==EWarpPublish::Published);
        // Destructor must remove only its own resources.
    }
    TestNull(TEXT("RAII owned cleanup"),Warp->FindWarpTarget(TEXT("FrontLedge")));
    TestNotNull(TEXT("RAII preserves foreign"),Warp->FindWarpTarget(TEXT("BackFloor")));
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040NativeSchemaTest,"PWGv3.GP040.NativeAirGrabSchema",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGP040NativeSchemaTest::RunTest(const FString&) {
    // Read reflected ABI from the actual installed AST class; never executes its graph/RPC.
    UClass* Class=LoadObject<UClass>(nullptr,TEXT("/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem.BPC_ParkourSystem_C"));
    if(!TestNotNull(TEXT("actual AST class"),Class)) return false;
    UFunction* Fn=Class->FindFunctionByName(TEXT("Find Air Montage"));
    if(!TestNotNull(TEXT("air entry"),Fn)) return false;
    auto* Param=FindFProperty<FStructProperty>(Fn,TEXT("LedgeInfo"));
    if(!TestNotNull(TEXT("typed LedgeInfo parameter"),Param)) return false;
    int32 Params=0,Actors=0,Points=0,Directions=0;
    for(TFieldIterator<FProperty> It(Fn);It;++It) if(It->HasAnyPropertyFlags(CPF_Parm)) ++Params;
    TestEqual(TEXT("single input ABI"),Params,1);
    TestFalse(TEXT("not output"),Param->HasAnyPropertyFlags(CPF_OutParm|CPF_ReturnParm));
    for(TFieldIterator<FProperty> It(Param->Struct);It;++It) {
        const FString Name=It->GetName();
        if(Name.StartsWith(TEXT("LedgeActor_"))) {
            ++Actors; const auto* P=CastField<FObjectPropertyBase>(*It);
            TestTrue(TEXT("actor member typed"),P && P->PropertyClass->IsChildOf(AActor::StaticClass()));
        } else if(Name.StartsWith(TEXT("LedgeLocation_")) || Name.StartsWith(TEXT("LedgeDirection_"))) {
            if(Name.StartsWith(TEXT("LedgeLocation_"))) ++Points; else ++Directions;
            const auto* P=CastField<FStructProperty>(*It);
            TestTrue(TEXT("vector member typed"),P && P->Struct==TBaseStructure<FVector>::Get());
        }
    }
    TestEqual(TEXT("one actor field"),Actors,1); TestEqual(TEXT("one point field"),Points,1); TestEqual(TEXT("one direction field"),Directions,1);
    TestNotNull(TEXT("native result state"),FindFProperty<FStructProperty>(Class,TEXT("ParkourCheckResult")));
    TestNotNull(TEXT("native busy state"),FindFProperty<FBoolProperty>(Class,TEXT("DoingTraversalAction")));
    TestNotNull(TEXT("native action RPC exists (must not call during replay)"),Class->FindFunctionByName(TEXT("PerformTraversalAction_Server")));
    return true;
}
#endif
