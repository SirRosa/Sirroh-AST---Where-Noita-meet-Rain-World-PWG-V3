// GP020 source/link probe only. Not staged into the live diagnostic plugin.
// Source candidate for future isolated native M0 clock observation.
// Still no live caller, scene delegate installation, command, UFUNCTION or export.
// The native pre-dispatch operations below are not authorization to run.
#include "CoreMinimal.h"
#include "PBDRigidsSolver.h"
#include "Chaos/SimCallbackObject.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "CompletedStepLifecycle.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "Physics/Experimental/PhysicsUserData_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Physics/PhysicsInterfaceCore.h"

namespace GP020NativeClock
{
namespace CS = gp020::completed_step;
using Solver = Chaos::FPBDRigidsSolver;
using Proxy = Chaos::FSingleParticlePhysicsProxy;

// A retained timestamp identity prevents accepting even pointer/index ABA.
// Never inspect the timestamp's mutable bDeleted bit on the PT.
struct FPin
{
    Chaos::FUniqueIdx Index;
    const Proxy* Address = nullptr; // equality only; never dereferenced
    Chaos::FConstPhysicsObjectHandle Object = nullptr;
    TSharedPtr<FProxyTimestampBase, ESPMode::ThreadSafe> Incarnation;
    uint64 Token = 0;
    bool OwnerValidated = false; // only set after independent locked GT BI/owner validation
};

CS::Body ReadBodyPT(Solver& S, const FPin& Pin)
{
    CS::Body Out;
    if (Pin.Index.Idx < 0 || !Pin.Address || !Pin.Object ||
        !Pin.Incarnation.IsValid() || !Pin.Token || !Pin.OwnerValidated) return Out;
    // Resolve through the solver's CURRENT PT table, never the saved address.
    auto* Live = S.GetParticleProxy_PT(Pin.Index);
    if (!Live || Live != Pin.Address || Live->GetSolverBase() != &S ||
        Live->GetSyncTimestamp().Get() != Pin.Incarnation.Get() ||
        Live->GetPhysicsObject() != Pin.Object) return Out;
    auto* PT = Live->GetPhysicsThreadAPI();
    if (!PT || PT->UniqueIdx().Idx != Pin.Index.Idx) return Out;
    auto* Particle = Live->GetHandle_LowLevel();
    auto* Rigid = Particle ? Particle->CastToRigidParticle() : nullptr;
    if (!Rigid || Rigid->Disabled() || PT->ObjectState() != Chaos::EObjectStateType::Dynamic)
        return Out;
    const auto V = PT->GetV();
    const auto W = PT->GetW();
    Out.token = Pin.Token;
    Out.state = CS::State::Dynamic;
    Out.valid = true;
    // Only the future validated GT owner may produce FPin. This probe cannot
    // be used as evidence that owner validation is already implemented.
    Out.ownerVerified = Pin.OwnerValidated;
    Out.sameSolver = true;
    Out.disabled = false;
    Out.v = {double(V.X), double(V.Y), double(V.Z)};
    Out.w = {double(W.X), double(W.Y), double(W.Z)};
    return Out;
}

CS::Settings ReadSettingsPT(const Solver& S)
{
    CS::Settings Out;
    Out.minDt = S.GetMinDeltaTime_External();
    Out.maxDt = S.GetMaxDeltaTime_External();
    Out.maxSubsteps = S.GetMaxSubSteps_External();
    // Initial probe deliberately declines TaskGraph until writer and callback
    // scheduling proof. Never change the native threading mode to pass.
    Out.threading = S.GetThreadingMode() == Chaos::EThreadingModeTemp::SingleThread
        ? CS::Threading::SingleThread : CS::Threading::Unknown;
    Out.asyncResults = S.IsUsingAsyncResults();
    return Out;
}

struct FState
{
    Solver* Expected; // compared, never used after teardown
    const FPin Rod, Payload;
    const CS::Binding Binding;
    CS::Segment<256> Segment;
    const FName StatName; // construct on GT, not callback
    std::atomic<bool> Destroyed{false};
    std::atomic<bool> Teardown{false};

    FState(Solver* S, FPin R, FPin P, CS::Binding B, FName Name, std::size_t Target)
        : Expected(S), Rod(MoveTemp(R)), Payload(MoveTemp(P)), Binding(B),
          Segment(B,Target), StatName(Name) {}

    void Invalidate() { Segment.invalidate(); }

    // Only callable inside the six exact native solver phases. No UObject,
    // logging, allocation, waiting or engine setting mutation here.
    void OnPhase(Solver* Actual, CS::Phase Phase, double Dt)
    {
        if (Teardown.load(std::memory_order_acquire) ||
            !Actual || Actual != Expected ||
            Actual->GetThreadingMode() != Chaos::EThreadingModeTemp::SingleThread ||
            Actual->IsUsingAsyncResults() ||
            Rod.Index.Idx == Payload.Index.Idx ||
            Rod.Address == Payload.Address ||
            Rod.Object == Payload.Object ||
            Rod.Incarnation.Get() == Payload.Incarnation.Get() ||
            Rod.Token != Binding.rod || Payload.Token != Binding.payload)
        {
            Invalidate();
            return;
        }
        CS::Event E;
        E.phase = Phase;
        E.solver = Binding.solver;
        if (Segment.phase() != CS::SegmentPhase::Recording)
        {
            (void)Segment.observe(E); // only phase matters outside the fixed window
            return;
        }
        E.frame = Actual->GetCurrentFrame();
        E.time = Actual->GetSolverTime();
        E.outerDt = Dt;
        E.settings = ReadSettingsPT(*Actual);
        E.resim = Actual->IsResimming();
        if (Phase == CS::Phase::PreBuffer || Phase == CS::Phase::PostAdvance)
            E.bodies = {ReadBodyPT(*Actual, Rod), ReadBodyPT(*Actual, Payload)};
        (void)Segment.observe(E);
    }

    void OnTeardown()
    {
        Teardown.store(true, std::memory_order_release);
        Invalidate();
    }
};

constexpr Chaos::ESimCallbackOptions Options =
    Chaos::ESimCallbackOptions::Presimulate |
    Chaos::ESimCallbackOptions::PreIntegrate |
    Chaos::ESimCallbackOptions::PostIntegrate |
    Chaos::ESimCallbackOptions::PostSolve |
    Chaos::ESimCallbackOptions::ParticleUnregister |
    Chaos::ESimCallbackOptions::PhysicsObjectUnregister;

class FObserver final : public Chaos::TSimCallbackObject<
    Chaos::FSimCallbackNoInput, Chaos::FSimCallbackNoOutput, Options>
{
    TSharedRef<FState, ESPMode::ThreadSafe> State;
    void Phase(CS::Phase P)
    {
        // Do not downcast a foreign solver.
        auto* Actual = GetSolver();
        if (Actual != State->Expected) { State->Invalidate(); return; }
        State->OnPhase(State->Expected, P, GetDeltaTime_Internal());
    }
public:
    explicit FObserver(TSharedRef<FState, ESPMode::ThreadSafe> S)
        : State(MoveTemp(S)) {}
    ~FObserver() override
    {
        State->Segment.destroyed();
        State->Destroyed.store(true, std::memory_order_release);
    }
    FName GetFNameForStatId() const override { return State->StatName; }
    void OnPostInitialize_Internal() override
    {
        if (GetSolver() != State->Expected) { State->Invalidate(); return; }
        (void)State->Segment.initialized();
    }
    void OnPreSimulate_Internal() override { Phase(CS::Phase::PreSimulate); }
    void OnPreIntegrate_Internal() override { Phase(CS::Phase::PreIntegrate); }
    void OnPostIntegrate_Internal() override { Phase(CS::Phase::PostIntegrate); }
    void OnPostSolve_Internal() override { Phase(CS::Phase::PostSolve); }
    void OnParticleUnregistered_Internal(
        TArray<TTuple<Chaos::FUniqueIdx, Proxy*>>& Entries) override
    {
        for (const auto& Entry : Entries)
            if (Entry.Get<0>().Idx == State->Rod.Index.Idx ||
                Entry.Get<0>().Idx == State->Payload.Index.Idx ||
                Entry.Get<1>() == State->Rod.Address ||
                Entry.Get<1>() == State->Payload.Address)
                State->Invalidate();
    }
    void OnPhysicsObjectUnregistered_Internal(Chaos::FConstPhysicsObjectHandle Object) override
    {
        if (Object == State->Rod.Object || Object == State->Payload.Object)
            State->Invalidate();
    }
};

static_assert(!std::is_abstract_v<FObserver>);

// Exact solver delegate signatures. Their handles are owned by one bounded
// session below; never remove a solver delegate from inside its PT broadcast.
struct FDelegateTypes
{
    static FSolverPreAdvance::FDelegate PreBuffer(TSharedRef<FState, ESPMode::ThreadSafe> S)
    {
        return FSolverPreAdvance::FDelegate::CreateLambda([S](Chaos::FReal Dt)
        {
            if (!S->Teardown.load(std::memory_order_acquire))
                S->OnPhase(S->Expected, CS::Phase::PreBuffer, Dt);
        });
    }
    static FSolverPostAdvance::FDelegate PostAdvance(TSharedRef<FState, ESPMode::ThreadSafe> S)
    {
        return FSolverPostAdvance::FDelegate::CreateLambda([S](Chaos::FReal Dt)
        {
            if (!S->Teardown.load(std::memory_order_acquire))
                S->OnPhase(S->Expected, CS::Phase::PostAdvance, Dt);
        });
    }
    static FSolverTeardown::FDelegate Teardown(TSharedRef<FState, ESPMode::ThreadSafe> S)
    {
        return FSolverTeardown::FDelegate::CreateLambda([S]() { S->OnTeardown(); });
    }
};

// Resolve only original, already fixture-validated body slots. No UObject is
// retained on the PT. This function does not replace CapturePendulum's exact
// world/actor/roster gate, which the future GT owner must run first.
bool ResolvePinLockedGT(UStaticMeshComponent& C, FBodyInstance* Original,
                        Solver& S, uint64 Token, FPin& Out)
{
    if (!IsInGameThread() || !Token || !Original ||
        Original != C.GetBodyInstance(NAME_None,false) ||
        Original != C.GetBodyInstance(NAME_None,true) ||
        Original->OwnerComponent.Get() != &C || Original->WeldParent ||
        !C.IsRegistered() || !C.HasValidPhysicsState()) return false;
    auto* H = Original->GetPhysicsActor();
    if (!H || !FPhysicsInterface::IsValid(H) || H->GetMarkedDeleted() ||
        H->GetType() != EPhysicsProxyType::SingleParticleProxy ||
        H->GetSolverBase() != &S || !H->GetPhysicsObject()) return false;
    const auto& External = H->GetGameThreadAPI();
    if (External.ObjectState() != Chaos::EObjectStateType::Dynamic ||
        External.Disabled() ||
        FPhysicsUserData_Chaos::Get<FBodyInstance>(External.UserData()) != Original)
        return false;
    auto Incarnation = H->GetSyncTimestamp();
    const auto Index = External.UniqueIdx();
    if (!Incarnation.IsValid() || Index.Idx < 0) return false;
    Out.Index = Index;
    Out.Address = H;
    Out.Object = H->GetPhysicsObject();
    Out.Incarnation = MoveTemp(Incarnation);
    Out.Token = Token;
    Out.OwnerValidated = true;
    return true;
}

bool ResolvePairGT(FPhysScene_Chaos& Scene, UStaticMeshComponent* Rod,
                   UStaticMeshComponent* Payload, CS::Binding Binding,
                   FPin& RodOut, FPin& PayloadOut)
{
    if (!IsInGameThread() || !CS::validBinding(Binding) ||
        !IsValid(Rod) || !IsValid(Payload) || Rod == Payload ||
        !IsValid(Rod->GetOwner()) || !IsValid(Payload->GetOwner()) ||
        Rod->GetOwner() == Payload->GetOwner() ||
        !Rod->GetOwner()->HasAuthority() || !Payload->GetOwner()->HasAuthority() ||
        Rod->GetOwner()->IsActorBeingDestroyed() || Payload->GetOwner()->IsActorBeingDestroyed() ||
        Rod->GetWorld() != Payload->GetWorld() || !Rod->GetWorld() ||
        Rod->GetWorld()->GetPhysicsScene() != &Scene ||
        Rod->GetFName() != FName(TEXT("PhysicsRod")) ||
        Payload->GetFName() != FName(TEXT("PullPushObject")) ||
        Payload->GetOwner()->GetRootComponent() != Payload ||
        Rod->GetOwner()->GetClass()->GetPathName() != TEXT("/Game/POIKit/Underground/Actors/BP_Pendulum.BP_Pendulum_C") ||
        Payload->GetOwner()->GetClass()->GetPathName() != TEXT("/Game/POIKit/Underground/Actors/BP_Pushable_U_Crate.BP_Pushable_U_Crate_C") ||
        !IsValid(Rod->GetStaticMesh()) || !IsValid(Payload->GetStaticMesh()) ||
        Rod->GetStaticMesh()->GetPathName() != TEXT("/Engine/BasicShapes/Cube.Cube") ||
        Payload->GetStaticMesh()->GetPathName() != TEXT("/Game/POIKit/Underground/Meshes/SM_Pushable_Crate.SM_Pushable_Crate"))
        return false;
    auto* S = Scene.GetSolver();
    auto* RodBI = Rod->GetBodyInstance(NAME_None,false);
    auto* PayloadBI = Payload->GetBodyInstance(NAME_None,false);
    if (!S || !RodBI || !PayloadBI || RodBI == PayloadBI ||
        RodBI->GetPhysicsScene() != &Scene || PayloadBI->GetPhysicsScene() != &Scene)
        return false;
    FPin R{}, P{};
    bool bPair = false;
    const bool bLocked = FPhysicsCommand::ExecuteRead(&Scene,[&]()
    {
        bPair = ResolvePinLockedGT(*Rod,RodBI,*S,Binding.rod,R) &&
                ResolvePinLockedGT(*Payload,PayloadBI,*S,Binding.payload,P) &&
                R.Index.Idx != P.Index.Idx && R.Address != P.Address &&
                R.Object != P.Object && R.Incarnation.Get() != P.Incarnation.Get();
    });
    if (!bLocked || !bPair) return false;
    RodOut = MoveTemp(R);
    PayloadOut = MoveTemp(P);
    return true;
}

// The only proposed entry point is the exact native OnPhysScenePreTick
// callback (PhysScene_Chaos.cpp:2313; ChaosScene.cpp:374 before dispatch).
// No public start API or hook installation exists in this review candidate.
// A later reviewed owner must hold this object until cleanup is acknowledged,
// bind it only to the independently validated fixture scene, and handle
// world cleanup/module lifetime before runtime can be registered.
class FBoundarySession final
{
    TSharedRef<FState, ESPMode::ThreadSafe> State;
    // GT-only weak identities. Never accessed from any solver callback.
    TWeakObjectPtr<UStaticMeshComponent> RodComponent, PayloadComponent;
    FObserver* Observer = nullptr; // never dereference once destruction acknowledged
    FDelegateHandle PreBufferHandle, PostAdvanceHandle, TeardownHandle;
    uint64 Boundaries = 0, DetachBoundary = 0;
    int32 DetachFrame = INDEX_NONE;
    bool bDetachSubmitted = false;

    bool SafeBoundary(FPhysScene_Chaos* Scene) const
    {
        if (!IsInGameThread() || State->Teardown.load(std::memory_order_acquire) ||
            !Scene || Scene->GetSolver() != State->Expected || !State->Expected)
            return false;
        const auto& S = *State->Expected;
        return !S.IsShuttingDown() && !S.IsGameThreadFrozen() &&
               S.GetThreadingMode() == Chaos::EThreadingModeTemp::SingleThread &&
               !S.IsUsingAsyncResults() && S.GetRewindData() == nullptr &&
               S.IsPendingTasksComplete() && !S.AreAnyTasksPending();
    }

    bool SameOriginalPins(FPhysScene_Chaos& Scene) const
    {
        FPin R{}, P{};
        if (!ResolvePairGT(Scene,RodComponent.Get(),PayloadComponent.Get(),State->Binding,R,P))
            return false;
        auto Same=[](const FPin& A,const FPin& B)
        {
            return A.OwnerValidated && B.OwnerValidated && A.Token==B.Token &&
                   A.Index.Idx==B.Index.Idx && A.Address==B.Address &&
                   A.Object==B.Object && A.Incarnation.Get()==B.Incarnation.Get();
        };
        return Same(R,State->Rod) && Same(P,State->Payload);
    }

    void Attach(Solver& S)
    {
        if (!State->Segment.arm()) return;
        // Teardown retained until the final later boundary; never rely on
        // removal submission alone as a world-lifetime witness.
        TeardownHandle = S.AddTeardownCallback(FDelegateTypes::Teardown(State));
        PreBufferHandle = S.AddPreBufferCallback(FDelegateTypes::PreBuffer(State));
        PostAdvanceHandle = S.AddPostAdvanceCallback(FDelegateTypes::PostAdvance(State));
        if (!TeardownHandle.IsValid() || !PreBufferHandle.IsValid() ||
            !PostAdvanceHandle.IsValid()) State->Invalidate();
        Observer = S.CreateAndRegisterSimCallbackObject_External<FObserver>(State);
        if (!Observer) State->Invalidate();
    }

    void Detach(Solver& S, bool Abort)
    {
        if (!State->Segment.beginDetach(Abort)) return;
        // Exact handles and actual return values; no blanket ClearCallbacks.
        const bool bPre = PreBufferHandle.IsValid() && S.RemovePreBufferCallback(PreBufferHandle);
        (void)State->Segment.delegateRemoved(CS::Delegate::PreBuffer,bPre);
        const bool bPost = PostAdvanceHandle.IsValid() && S.RemovePostAdvanceCallback(PostAdvanceHandle);
        (void)State->Segment.delegateRemoved(CS::Delegate::PostAdvance,bPost);
        DetachBoundary = Boundaries;
        DetachFrame = S.GetCurrentFrame();
        if (Observer && !State->Destroyed.load(std::memory_order_acquire))
        {
            if (State->Segment.removalRequested())
            {
                bDetachSubmitted = true;
                S.UnregisterAndFreeSimCallbackObject_External(Observer);
                Observer = nullptr;
            }
        }
        else State->Invalidate();
    }
public:
    explicit FBoundarySession(TSharedRef<FState, ESPMode::ThreadSafe> InState,
                              UStaticMeshComponent* Rod, UStaticMeshComponent* Payload)
        : State(MoveTemp(InState)), RodComponent(Rod), PayloadComponent(Payload) {}
    FBoundarySession(const FBoundarySession&)=delete;
    FBoundarySession& operator=(const FBoundarySession&)=delete;

    void OnScenePreTick(FPhysScene_Chaos* Scene, float /*NotPhysicsDt*/)
    {
        // Only a native boundary invocation counts. No arbitrary GT call,
        // waiting, forcing a tick, changing async mode or pause state.
        if (!SafeBoundary(Scene)) { State->Invalidate(); return; }
        ++Boundaries;
        auto& S = *State->Expected;
        const auto P = State->Segment.phase();
        // Re-resolve the current original BI and incarnation under the scene
        // lock at every natural GT boundary, including the final one.
        // A missing/replaced owner invalidates data, not the cleanup path.
        if (P != CS::SegmentPhase::Sealed && !SameOriginalPins(*Scene)) State->Invalidate();
        if (P == CS::SegmentPhase::Dormant)
        {
            Attach(S);
            return;
        }
        if (P == CS::SegmentPhase::WaitingInit || P == CS::SegmentPhase::Recording ||
            P == CS::SegmentPhase::TargetReached)
        {
            if (P == CS::SegmentPhase::TargetReached || State->Segment.failed() || Boundaries >= 1024)
                Detach(S,State->Segment.failed() || P != CS::SegmentPhase::TargetReached);
            return;
        }
        if (P != CS::SegmentPhase::Detaching || !bDetachSubmitted ||
            !State->Destroyed.load(std::memory_order_acquire) ||
            Boundaries <= DetachBoundary || S.GetCurrentFrame() <= DetachFrame)
            return;
        // The native destructor marker is inside the derived destructor;
        // require a subsequent natural synchronous boundary after it returns.
        const bool bTeardown = TeardownHandle.IsValid() && S.RemoveTeardownCallback(TeardownHandle);
        TeardownHandle.Reset();
        (void)State->Segment.delegateRemoved(CS::Delegate::Teardown,bTeardown);
        (void)State->Segment.trySeal(true);
        bDetachSubmitted = false; // no retry of missing acknowledgement
        // No export or scene callback removal here. The future GT owner must
        // detach its own scene hook and prove no pending tasks before export.
    }
};
}
