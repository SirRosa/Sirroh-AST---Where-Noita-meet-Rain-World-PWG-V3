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
    // CreateWorld already initializes WorldSettings; a second InitializeNewWorld is invalid.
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
    TestNotNull(TEXT("native result state"),FindFProperty<FStructProperty>(Class,TEXT("Parkour Result")));
    TestNotNull(TEXT("native busy state"),FindFProperty<FBoolProperty>(Class,TEXT("DoingTraversalAction")));
    TestNotNull(TEXT("native action RPC exists (must not call during replay)"),Class->FindFunctionByName(TEXT("PerformTraversalAction_Server")));
    return true;
}
#endif

#include "Traversal/NativeAstAirSelection.h"
#include "Traversal/NativeRootMotion.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "MotionWarpingComponent.h"
#include "MotionWarpingAdapter.h"
#include "MotionWarpingCharacterAdapter.h"
#include "BoneContainer.h"
#include "Misc/MemStack.h"
#include "AnimNotifyState_MotionWarping.h"
#include "RootMotionModifier_SkewWarp.h"
#include "MoveLibrary/MoverBlackboard.h"
#include "MoverSimulationTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040AstCatchRootTest,"PWGv3.GP040.AstCatchRoot",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040AstCatchRootTest::RunTest(const FString&){
    using namespace pwg::traversal;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if(!TestNotNull(TEXT("transient test world"),World))return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    for(const TCHAR* Name:{TEXT("M_Neutral_Traversal_Catch_Climb_high_stand_Montage"),TEXT("M_Neutral_Traversal_Catch_FreeClimb_high_stand_Montage")}){
        const FString Path=FString(TEXT("/AST_ParkourSystem/Character/Animation/ClimbAnimations/Catch/"))+Name+TEXT(".")+Name;
        auto* Asset=LoadObject<UAnimMontage>(nullptr,*Path);
        if(!TestNotNull(TEXT("original montage"),Asset))return false;
        auto* MeshAsset=Asset->GetPreviewMesh();
        if(!MeshAsset&&Asset->GetSkeleton())MeshAsset=Asset->GetSkeleton()->GetPreviewMesh(true);
        if(!TestNotNull(TEXT("original compatible preview mesh"),MeshAsset))return false;
        auto* Pawn=World->SpawnActor<ACharacter>();
        if(!TestNotNull(TEXT("transient reference character"),Pawn))return false;
        auto* Mesh=Pawn->GetMesh();
        Mesh->SetSkeletalMesh(MeshAsset,false);
        Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
        Mesh->SetAnimInstanceClass(UAnimInstance::StaticClass());
        Mesh->InitAnim(true);
        // Fixture pose, not a production pawn or authored force parameter.
        // Match native reference's actual cached relative transform.
        const FRotator Relative(0,-90,0);
        Mesh->SetRelativeLocationAndRotation(FVector(0,0,-88),Relative);
        Pawn->CacheInitialMeshOffset(FVector(0,0,-88),Relative);
        auto* Warp=NewObject<UMotionWarpingComponent>(Pawn);
        Pawn->AddInstanceComponent(Warp);Warp->RegisterComponent();
        if(!Warp->GetOwnerAdapter()){
            auto* Adapter=Warp->CreateOwnerAdapter<UMotionWarpingCharacterAdapter>();
            Adapter->SetCharacter(Pawn);
        }
        TArray<FMotionWarpingWindowData> DebugWindows;
        UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Asset,DebugWindows);
        const auto* DebugM=DebugWindows.Num()==1?Cast<URootMotionModifier_SkewWarp>(DebugWindows[0].AnimNotify->RootMotionModifier):nullptr;
        const auto* Anim=Mesh->GetAnimInstance();
        AddInfo(FString::Printf(TEXT("capture preflight adapter=%d mesh=%s bone=%d anim=%d ready=%d poseBone=%d windows=%d rotType=%d rotMethod=%d timeMult=%.4f addRot=%s"),
            int32(Warp->GetOwnerAdapter()!=nullptr),*GetNameSafe(MeshAsset),Mesh->GetBoneIndex(TEXT("attach")),int32(Anim!=nullptr),
            int32(Anim&&Anim->IsInitialized()),Anim?Anim->GetRequiredBones().GetPoseBoneIndexForBoneName(TEXT("attach")):INDEX_NONE,
            DebugWindows.Num(),DebugM?int32(DebugM->RotationType):-1,DebugM?int32(DebugM->RotationMethod):-1,
            DebugM?DebugM->WarpRotationTimeMultiplier:0.f,DebugM?*DebugM->AdditionalRotationOffset.ToString():TEXT("none")));
        FNativeAstAirWarpProfile Profile;
        if(!TestTrue(TEXT("capture actual native bone/feet profile"),CaptureAstAirWarpProfile(Asset,Warp,Profile)))return false;
        AddInfo(FString::Printf(TEXT("Catch %s attach root=%s visual=%s"),Name,*Profile.RootRelativeToAttach.ToString(),*Profile.VisualRelative.ToString()));
        // The same builder used by both actual runtime owners. Verify the
        // physical center comes from actual montage tail, not test constants.
        FNativeAstAirCandidate Candidate;
        Candidate.Montage=Asset;Candidate.InState=4;Candidate.OutState=3;
        Candidate.ClimbStyle=FCString::Strstr(Name,TEXT("FreeClimb"))?1:0;
        Candidate.ParkourType=94+Candidate.ClimbStyle;
        FNativeAstCatchDefinition Left,Right;
        if(!TestTrue(TEXT("actual left catalogue definition"),BuildNativeAstCatchDefinition(Candidate,Profile,-1,30,86,80,Left))||
           !TestTrue(TEXT("actual right catalogue definition"),BuildNativeAstCatchDefinition(Candidate,Profile,1,30,86,80,Right)))return false;
        TestTrue(TEXT("mirrored side definitions distinct"),Left.Definition.id!=Right.Definition.id&&Left.Definition.revision!=Right.Definition.revision&&Left.Definition.assetRevision==Right.Definition.assetRevision);
        TestTrue(TEXT("actual mirrored hang center"),FMath::IsNearlyEqual(Left.Definition.gripOffsets[1].x,-Right.Definition.gripOffsets[1].x,.01)&&FMath::IsNearlyEqual(Left.Definition.gripOffsets[1].z,Right.Definition.gripOffsets[1].z,.01));
        TestTrue(TEXT("grip only attached phase"),Right.Required[0]==bit(Role::Front)&&Right.Grips[0]==0&&Right.Grips[1]==bit(Role::Front)&&Right.Definition.modes[1]==DriveMode::Grip);
        FNativeAstCatchDefinition Again;
        TestTrue(TEXT("same immutable catalogue revision"),BuildNativeAstCatchDefinition(Candidate,Profile,1,30,86,80,Again)&&Again.Definition.revision==Right.Definition.revision);
        AddInfo(FString::Printf(TEXT("Catch authored catalogue %s id=%llu/%llu rev=%llu/%llu grip=%f,%f"),Name,(unsigned long long)Left.Definition.id,(unsigned long long)Right.Definition.id,(unsigned long long)Left.Definition.revision,(unsigned long long)Right.Definition.revision,Right.Definition.gripOffsets[1].x,Right.Definition.gripOffsets[1].z));

        TArray<FMotionWarpingWindowData> Windows;
        UMotionWarpingUtilities::GetMotionWarpingWindowsFromAnimation(Asset,Windows);
        const auto* Original=Cast<URootMotionModifier_SkewWarp>(Windows[0].AnimNotify->RootMotionModifier);
        if(!TestNotNull(TEXT("actual modifier"),Original))return false;
        auto* Modifier=DuplicateObject<URootMotionModifier_SkewWarp>(Original,Warp);
        Modifier->Animation=Asset;Modifier->StartTime=Windows[0].StartTime;Modifier->EndTime=Windows[0].EndTime;
        // Exact interior range: compare actual UE modifier, including its
        // cached attach offset and rotation, against historical evaluation.
        const float From=Modifier->StartTime+.02f,To=From+.01f;
        const FVector Origin=FVector::ZeroVector;
        const FVector Ledge(100,0,180);
        const FTransform WarpTarget(FQuat::Identity,Ledge+Profile.FrontWarpOffset);
        Warp->AddOrUpdateWarpTargetFromTransform(TEXT("FrontLedge"),WarpTarget);
        const FTransform Desired=Profile.RootRelativeToAttach*WarpTarget;
        // Choose a planar reference actor pose close to the target, with
        // the target's yaw; native and historical consume identical pose.
        const FQuat Facing=FRotator(0,Desired.Rotator().Yaw,0).Quaternion();
        const FVector ActorPos(Desired.GetLocation().X-30,0,Desired.GetLocation().Z+20);
        Pawn->SetActorLocationAndRotation(ActorPos,Facing);
        const FTransform Actor(Facing,ActorPos);
        Modifier->TotalRootMotionWithinWindow=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,Modifier->StartTime,Modifier->EndTime);
        FMotionWarpingUpdateContext Ctx;Ctx.Animation=Asset;Ctx.PreviousPosition=From;Ctx.CurrentPosition=To;
        Ctx.PlayRate=(To-From)*60;Ctx.Weight=1;Ctx.DeltaSeconds=1.f/60;
        FMemMark Mark(FMemStack::Get());
        Modifier->Update(Ctx);
        if(!TestTrue(TEXT("native reference activated"),Modifier->GetState()==ERootMotionModifierState::Active))return false;
        const auto Raw=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,From,To);
        const auto Native=Modifier->ProcessRootMotion(Raw,Ctx.DeltaSeconds);
        const auto Component=Profile.VisualRelative*Actor;
        const auto Ref=Actor.GetRelativeTransform(Component)*(Native*Component);
        const auto RefDelta=Ref.GetLocation()-ActorPos;
        Scope S{1,2,3,4};Plan P;P.scope=S;P.sequence=9;P.profile=1;P.startTick=100;P.expiresTick=200;
        P.targets[0]={Source::Terrain,1,1,1,1};P.required={1,1,1,1};
        Decision D;D.next={P,Phase::Approach,100,0,true};D.outcome=Outcome::Proceed;D.resolved=1;
        D.anchors[0]={Ledge.X,Ledge.Z,1,0,0,0};
        View V{S,100,1,77,true};
        FMoverTickStartData Start;auto& Sync=Start.SyncState.SyncStateCollection.FindOrAddMutableDataByType<FMoverDefaultSyncState>();
        Sync.SetTransforms_WorldSpace(ActorPos,Facing.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
        FMoverTimeStep Time;Time.ServerFrame=150;Time.BaseSimTimeMs=2000;Time.StepMs=16;
        FHistoricalWarpClock Clock{100,150,2000,16,1./60};
        TArray<FWarpBinding> Bindings{{TEXT("FrontLedge"),Role::Front,FQuat::Identity,Profile.FrontWarpOffset}};
        auto* Blackboard=NewObject<UMoverBlackboard>();
        auto Eval=[&](const FNativeAstAirWarpProfile& C,const Decision& Dec,const FHistoricalWarpClock& Cl,TConstArrayView<FWarpBinding> B){
            return EvaluateNativeAstAirRootStep(Asset,From,To,Dec,V,Cl,Start,Time,Origin,C,B,*Blackboard);
        };
        auto Got=Eval(Profile,D,Clock,Bindings);
        AddInfo(FString::Printf(TEXT("Native delta=%s; status=%d; historical=(%.6f,%.6f); native rotation=%s"),*RefDelta.ToString(),int32(Got.Status),Got.Velocity.x/60,Got.Velocity.z/60,*Ref.Rotator().ToString()));
        const double LateralBudget=FMath::Min(.5,FMath::Max(.1,FMath::Abs(Profile.RootRelativeToAttach.GetLocation().Y)+.05));
        const bool Planar=FMath::Abs(RefDelta.Y)<=LateralBudget&&Ref.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4);
        if(Planar){
            TestTrue(TEXT("historical actual variant evaluated"),Got.Status==ERootStep::Evaluated&&Got.HasActorRotation);
            TestTrue(TEXT("native X/Z translation parity"),FMath::IsNearlyEqual(Got.Velocity.x/60,RefDelta.X,.01)&&FMath::IsNearlyEqual(Got.Velocity.z/60,RefDelta.Z,.01));
            TestTrue(TEXT("native rotation parity"),Got.ActorRotation.Equals(Ref.GetRotation(),1.e-4));
        }else TestTrue(TEXT("nonplanar native reference explicitly refused"),Got.Status==ERootStep::EvaluatorRejected);
        Time.bIsResimulating=true;
        Pawn->SetActorLocation(FVector(999,0,999)); // irrelevant live pose
        const auto Replay=Eval(Profile,D,Clock,Bindings);
        TestTrue(TEXT("replay independent of live pawn"),Replay.Status==Got.Status&&Replay.Velocity.x==Got.Velocity.x&&Replay.Velocity.z==Got.Velocity.z&&Replay.ActorRotation.Equals(Got.ActorRotation));
        auto Bad=Profile;Bad.WindowEnd+=.01;
        TestTrue(TEXT("changed authored revision refused"),Eval(Bad,D,Clock,Bindings).Status==ERootStep::UnsupportedWarp);
        auto Missing=D;Missing.outcome=Outcome::AwaitView;
        TestTrue(TEXT("missing historical view suspended"),Eval(Profile,Missing,Clock,Bindings).Status==ERootStep::Suspended);
        TestTrue(TEXT("missing binding refused"),Eval(Profile,D,Clock,{}).Status==ERootStep::MissingTarget);
        auto Wrong=Clock;++Wrong.DomainTick;
        TestTrue(TEXT("wrong domain tick refused"),Eval(Profile,D,Wrong,Bindings).Status==ERootStep::EvaluatorRejected);
        // Interior-window sweep from the same reference pose, at the actual
        // 60 Hz domain step and authored .85 montage rate. This exercises
        // successive skew steps, not only one favourable sample.
        Pawn->SetActorLocationAndRotation(ActorPos,Facing);
        FVector Pos=ActorPos;FQuat Rot=Facing;
        int32 Accepted=0,Rejected=0;
        Time.bIsResimulating=false;
        for(float F=Modifier->StartTime+.001f;F<Modifier->EndTime;){
            const float T=FMath::Min(Modifier->EndTime,F+float(Profile.RateScale/60.));
            if(T<=F)break;
            Pawn->SetActorLocationAndRotation(Pos,Rot);
            Sync.SetTransforms_WorldSpace(Pos,Rot.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
            Ctx.PreviousPosition=F;Ctx.CurrentPosition=T;Ctx.PlayRate=(T-F)*60;
            Modifier->Update(Ctx);
            const auto RawRange=UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Asset,F,T);
            const auto NativeRange=Modifier->ProcessRootMotion(RawRange,Ctx.DeltaSeconds);
            const FTransform HistoricalActor(Rot,Pos);
            const FTransform HistoricalMesh=Profile.VisualRelative*HistoricalActor;
            const auto EndActor=HistoricalActor.GetRelativeTransform(HistoricalMesh)*(NativeRange*HistoricalMesh);
            const auto Delta=EndActor.GetLocation()-Pos;
            const auto Step=EvaluateNativeAstAirRootStep(Asset,F,T,D,V,Clock,Start,Time,Origin,Profile,Bindings,*Blackboard);
            const bool PlanarRange=FMath::Abs(Delta.Y)<=LateralBudget&&EndActor.GetRotation().GetUpVector().Equals(FVector::UpVector,1.e-4);
            if(PlanarRange){
                TestTrue(TEXT("native window sweep parity"),
                    Step.Status==ERootStep::Evaluated&&Step.HasActorRotation&&
                    FMath::IsNearlyEqual(Step.Velocity.x/60,Delta.X,.01)&&FMath::IsNearlyEqual(Step.Velocity.z/60,Delta.Z,.01)&&
                    Step.ActorRotation.Equals(EndActor.GetRotation(),1.e-4)&&
                    FMath::IsNearlyEqual(Step.DiscardedLateralCm,Delta.Y,.01));
                if(Step.Status==ERootStep::Evaluated)++Accepted;else ++Rejected;
            }else{
                TestTrue(TEXT("nonplanar reference step refused"),Step.Status==ERootStep::EvaluatorRejected);
                AddInfo(FString::Printf(TEXT("Catch lateral refusal %s %.6f..%.6f delta=%s tilt=%.8f"),Name,F,T,*Delta.ToString(),FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(EndActor.GetRotation().GetUpVector().Z,-1.,1.)))));
                ++Rejected;
            }
            // Reference fixture enforces the actual PWG planar constraint.
            // Production motor/clearance are not tested by this animation test.
            Pos=EndActor.GetLocation();Pos.Y=0;Rot=FRotator(0,EndActor.Rotator().Yaw,0).Quaternion();
            F=T;
        }
        AddInfo(FString::Printf(TEXT("Catch window sweep %s evaluated=%d refused=%d"),Name,Accepted,Rejected));
        TestTrue(TEXT("all actual window intervals fit bounded planar adaptation"),Accepted>0&&Rejected==0);
        // A forged lateral attach offset is not accepted even with a real
        // asset and a valid historical clock. Test at the end of the window
        // where the native modifier would seek that target in one step.
        auto Wide=Profile;Wide.RootRelativeToAttach.AddToTranslation(FVector(0,20,0));
        Sync.SetTransforms_WorldSpace(Pos,Rot.Rotator(),FVector::ZeroVector,FVector::ZeroVector);
        auto Refused=EvaluateNativeAstAirRootStep(Asset,Modifier->EndTime-.01f,Modifier->EndTime,D,V,Clock,Start,Time,Origin,Wide,Bindings,*Blackboard);
        TestTrue(TEXT("arbitrary lateral root request refused"),Refused.Status==ERootStep::EvaluatorRejected);
        auto Tilted=FRotator(20,0,0);
        Sync.SetTransforms_WorldSpace(Pos,Tilted,FVector::ZeroVector,FVector::ZeroVector);
        TestTrue(TEXT("nonupright historical pawn refused"),Eval(Profile,D,Clock,Bindings).Status==ERootStep::Invalid);
        Pawn->Destroy();
    }
    return true;
}
#endif
