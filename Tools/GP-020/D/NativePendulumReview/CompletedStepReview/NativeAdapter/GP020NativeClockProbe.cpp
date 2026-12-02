// GP020 source/link probe only. Not staged into the live diagnostic plugin.
// No factory, world binding, registration, command, UFUNCTION or export.
// The eventual GT owner must independently prove exact original BI identity,
// safe boundary and removal acknowledgement before enabling this bridge.
#include "CoreMinimal.h"
#include "PBDRigidsSolver.h"
#include "Chaos/SimCallbackObject.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "CompletedStepCapture.h"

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
    CS::Capture<256> Capture;
    const FName StatName; // construct on GT, not callback
    std::atomic<bool> Initialized{false}, Destroyed{false};
    std::atomic<bool> Teardown{false}, Accept{false};

    FState(Solver* S, FPin R, FPin P, CS::Binding B, FName Name)
        : Expected(S), Rod(MoveTemp(R)), Payload(MoveTemp(P)), Binding(B),
          Capture(B), StatName(Name) {}

    void Invalidate() { Capture.invalidate(); }

    // Only callable inside the six exact native solver phases. No UObject,
    // logging, allocation, waiting or engine setting mutation here.
    void OnPhase(Solver* Actual, CS::Phase Phase, double Dt)
    {
        if (!Accept.load(std::memory_order_acquire)) return;
        if (Teardown.load(std::memory_order_acquire) ||
            !Initialized.load(std::memory_order_acquire) ||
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
        E.frame = Actual->GetCurrentFrame();
        E.time = Actual->GetSolverTime();
        E.outerDt = Dt;
        E.settings = ReadSettingsPT(*Actual);
        E.resim = Actual->IsResimming();
        if (Phase == CS::Phase::PreBuffer || Phase == CS::Phase::PostAdvance)
            E.bodies = {ReadBodyPT(*Actual, Rod), ReadBodyPT(*Actual, Payload)};
        (void)Capture.record(E);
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
    ~FObserver() override { State->Destroyed.store(true, std::memory_order_release); }
    FName GetFNameForStatId() const override { return State->StatName; }
    void OnPostInitialize_Internal() override
    {
        if (GetSolver() != State->Expected) { State->Invalidate(); return; }
        State->Initialized.store(true, std::memory_order_release);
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

// Type-check exact delegate signatures without registration.
// The eventual safe GT owner supplies/removes handles and proves quiescence;
// no access to Capture.snapshot(), no sealing/export in this probe.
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
}
