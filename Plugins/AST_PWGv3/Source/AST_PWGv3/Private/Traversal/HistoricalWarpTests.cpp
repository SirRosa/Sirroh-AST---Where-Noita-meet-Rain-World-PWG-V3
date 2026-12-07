#include "Traversal/HistoricalWarp.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DefaultMovementSet/LayeredMoves/AnimRootMotionWarpingTypes.h"
#include "MoveLibrary/MoverBlackboard.h"
#include "MoverSimulationTypes.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040HistoricalWarpTest,"PWGv3.GP040.HistoricalWarp",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGP040HistoricalWarpTest::RunTest(const FString&) {
    using namespace pwg::traversal;
    UMoverBlackboard* Blackboard=NewObject<UMoverBlackboard>();
    Scope ScopeId{1,2,3,4}; Plan P;P.scope=ScopeId;P.sequence=9;P.profile=1;P.startTick=100;P.expiresTick=200;
    P.targets[0]={Source::Terrain,1,1,1,1};P.required={1,1,1,1};
    Decision D;D.next={P,Phase::Approach,100,0,true};D.outcome=Outcome::Proceed;D.resolved=1;D.anchors[0]={12,34,1,0,0,0};
    View V{ScopeId,100,1,77,true};
    FMoverTimeStep Step;Step.ServerFrame=150;Step.BaseSimTimeMs=2000;Step.StepMs=16;
    FHistoricalWarpClock Clock{100,150,2000,16};
    TArray<FWarpBinding> Bindings{{TEXT("FrontLedge"),Role::Front,FQuat::Identity,FVector::ZeroVector}};
    TArray<FName> Required{FName(TEXT("FrontLedge"))};
    const FName Key=AnimRootMotionBlackboard::LastResolvedMotionWarpTargets;
    const FName VisualKey=AnimRootMotionBlackboard::LastPrimaryVisualComponentRelativeTransform;
    FMoverResolvedWarpTarget Future;Future.Name=TEXT("FrontLedge");Future.Location=FVector(999,0,999);
    TArray<FMoverResolvedWarpTarget> FutureTargets{Future};Blackboard->Set(Key,FutureTargets);
    FTransform FutureVisual(FVector(0,0,-88));Blackboard->Set(VisualKey,FutureVisual);
    const FVector Origin(1000,3,2000);const FTransform HistoricVisual(FVector(0,0,-70));
    int32 Calls=0;
    auto Consumer=[&]() {
        ++Calls;TArray<FMoverResolvedWarpTarget> Seen;FTransform Visual;
        TestTrue(TEXT("engine scratch available"),Blackboard->TryGet(Key,Seen));
        TestEqual(TEXT("one historical target"),Seen.Num(),1);
        if(Seen.Num()==1) TestTrue(TEXT("historic target replaces future target"),Seen[0].Location.Equals(FVector(1012,3,2034)));
        TestTrue(TEXT("historical visual snapshot"),Blackboard->TryGet(VisualKey,Visual) && Visual.Equals(HistoricVisual));
        return true;
    };
    auto Run=[&](const Decision& Dec,const FHistoricalWarpClock& C,TConstArrayView<FName> Names,TFunctionRef<bool()> Fn) {
        return WithHistoricalWarpTargets(ScopeId,9,Dec,V,C,Step,Origin,HistoricVisual,Bindings,Names,*Blackboard,Fn);
    };
    TestTrue(TEXT("exact historical frame"),Run(D,Clock,Required,Consumer)==EHistoricalWarpResult::Evaluated);
    TArray<FMoverResolvedWarpTarget> Restored;FTransform RestoredVisual;
    TestTrue(TEXT("foreign scratch restored"),Blackboard->TryGet(Key,Restored) && Restored.Num()==1 && Restored[0].Location.Equals(Future.Location));
    TestTrue(TEXT("visual restored"),Blackboard->TryGet(VisualKey,RestoredVisual) && RestoredVisual.Equals(FutureVisual));
    Step.bIsResimulating=true;
    TestTrue(TEXT("replay uses same historical frame"),Run(D,Clock,Required,Consumer)==EHistoricalWarpResult::Evaluated);
    auto WrongClock=Clock;++WrongClock.ServerFrame;
    TestTrue(TEXT("wrong NP frame"),Run(D,WrongClock,Required,Consumer)==EHistoricalWarpResult::WrongClock);
    WrongClock=Clock;++WrongClock.DomainTick;
    TestTrue(TEXT("wrong domain tick"),Run(D,WrongClock,Required,Consumer)==EHistoricalWarpResult::WrongClock);
    WrongClock=Clock;++WrongClock.BaseSimTimeMs;
    TestTrue(TEXT("wrong sim time"),Run(D,WrongClock,Required,Consumer)==EHistoricalWarpResult::WrongClock);
    auto Missing=D;Missing.outcome=Outcome::AwaitView;
    TestTrue(TEXT("unknown never evaluates"),Run(Missing,Clock,Required,Consumer)==EHistoricalWarpResult::Suspended);
    auto Abort=D;Abort.outcome=Outcome::Abort;
    TestTrue(TEXT("removed never evaluates"),Run(Abort,Clock,Required,Consumer)==EHistoricalWarpResult::Suspended);
    TArray<FName> MissingName{FName(TEXT("BackFloor"))};
    TestTrue(TEXT("no implicit unwarped fallback"),Run(D,Clock,MissingName,Consumer)==EHistoricalWarpResult::Invalid);
    auto Mixed=D;++Mixed.next.lastTick;
    TestTrue(TEXT("mixed view"),Run(Mixed,Clock,Required,Consumer)==EHistoricalWarpResult::Invalid);
    TestEqual(TEXT("invalid inputs did not call evaluator"),Calls,2);
    Blackboard->Invalidate(Key);Blackboard->Invalidate(VisualKey);
    TestTrue(TEXT("consumer refusal propagates"),Run(D,Clock,Required,[](){return false;})==EHistoricalWarpResult::ConsumerRejected);
    TestFalse(TEXT("absent target key restored"),Blackboard->Contains(Key));
    TestFalse(TEXT("absent visual key restored"),Blackboard->Contains(VisualKey));
    return true;
}
#endif
