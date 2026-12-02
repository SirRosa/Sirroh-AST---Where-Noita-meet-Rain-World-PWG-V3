// GP020 source/link probe only. Not staged into the live diagnostic plugin.
// Source candidate for future isolated native M0 clock observation.
// Explicit-call diagnostic fixture controller, review/build candidate only.
// This newer source is NOT the immutable pending CLOCKRIG R02 package.
#include "CoreMinimal.h"
#include "PBDRigidsSolver.h"
#include "Chaos/SimCallbackObject.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
#include "PhysicsProxy/JointConstraintProxy.h"
#include "Chaos/PBDJointConstraints.h"
#include "Chaos/PBDJointConstraintData.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "CompletedStepLifecycle.h"
#include "GP020NativeClockControl.h"
#include "Misc/CoreDelegates.h"
#include "GP020NativeForceContactProbe.h"
#include "GP020MeasurementLibrary.h"
#include "CoreGlobals.h"
#include "UObject/ObjectKey.h"
#include "UObject/UObjectGlobals.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Containers/StringConv.h"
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
namespace FC = gp020::force_contact;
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

CS::Body ReadBodyPT(Solver& S, const FPin& Pin,const Chaos::FPBDRigidParticleHandle** Resolved=nullptr)
{
    if(Resolved)*Resolved=nullptr;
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
    // Only the locked original GT identity resolver may produce a valid pin.
    // Native source alone does not establish runtime binding proof.
    Out.ownerVerified = Pin.OwnerValidated;
    Out.sameSolver = true;
    Out.disabled = false;
    Out.v = {double(V.X), double(V.Y), double(V.Z)};
    Out.w = {double(W.X), double(W.Y), double(W.Z)};
    if(Resolved&&CS::validBody(Out,Pin.Token))*Resolved=Rigid;
    return Out;
}

// The GT native constraint identity is independently bound to its exact
// FConstraintInstance. The saved pointer is comparison-only on PT.
struct FJointPin
{
    const Chaos::FJointConstraintPhysicsProxy* Address=nullptr;
    TSharedPtr<FProxyTimestampBase,ESPMode::ThreadSafe> Incarnation;
    bool OwnerValidated=false;
};
struct FJointPins
{
    FPin Anchor;
    std::array<FJointPin,2> Joint{};
};
struct FJointSample
{
    bool Bound=false,Enabled=false,Broken=false,Breaking=false,CollisionEnabled=false;
    int32 Frame=INDEX_NONE;
    FC::Vec LinearRaw{},AngularRaw{};
    double LinearViolation=0,AngularViolation=0;
    bool LinearSolver=false;
};
struct FJointWitness
{
    std::array<FJointSample,2> Rows{};
    int32 Slots=0,Visited=0;
    bool Complete=false;
};

// Resolve the stationary original anchor through the current particle table.
// A different body incarnation, weld or motion type is NOT reference parity.
const Chaos::FGeometryParticleHandle* ResolveAnchorPT(Solver& S,const FPin& Pin)
{
    if(!Pin.OwnerValidated||!Pin.Address||!Pin.Object||!Pin.Incarnation.IsValid()||Pin.Index.Idx<0)return nullptr;
    auto* Live=S.GetParticleProxy_PT(Pin.Index);
    if(!Live||Live!=Pin.Address||Live->GetSolverBase()!=&S||Live->GetSyncTimestamp().Get()!=Pin.Incarnation.Get()||Live->GetPhysicsObject()!=Pin.Object)return nullptr;
    auto* H=Live->GetHandle_LowLevel();
    if(!H||H->UniqueIdx().Idx!=Pin.Index.Idx)return nullptr;
    if(const auto* Rigid=H->CastToRigidParticle();Rigid&&Rigid->Disabled())return nullptr;
    const auto State=H->ObjectState();
    if(State!=Chaos::EObjectStateType::Static&&State!=Chaos::EObjectStateType::Kinematic)return nullptr;
    return H;
}
FJointWitness ReadJointsPT(Solver& S,const FJointPins& Pins,const Chaos::FPBDRigidParticleHandle* Rod,
                         const Chaos::FPBDRigidParticleHandle* Payload,int32 Frame)
{
    FJointWitness Out;
    const auto* Anchor=ResolveAnchorPT(S,Pins.Anchor);
    if(!Rod||!Payload||!Anchor||Anchor==Rod||Anchor==Payload||Rod==Payload)return Out;
    const auto& Slots=S.GetJointConstraintPhysicsProxies_Internal();
    Out.Slots=Slots.Num();
    if(Out.Slots<2||Out.Slots>4096)return Out;
    bool Complete=true;
    std::array<unsigned,2> Matches{};
    for(const auto* Live:Slots)
    {
        ++Out.Visited;
        if(!Live){Complete=false;continue;}
        for(std::size_t I=0;I<2;++I)
        {
            const auto& Pin=Pins.Joint[I];
            if(Live!=Pin.Address)continue;
            ++Matches[I];
            if(!Pin.OwnerValidated||!Pin.Incarnation.IsValid()||Live->GetSolverBase()!=&S||
               Live->GetSyncTimestamp().Get()!=Pin.Incarnation.Get())continue;
            const auto* H=Live->GetHandle();
            if(!H||!H->IsValid())continue;
            const auto Pair=H->GetConstrainedParticles();
            const Chaos::FGeometryParticleHandle* Other=I==0?Anchor:Payload;
            if(Pair[0]!=Rod||Pair[1]!=Other)continue;
            FJointSample J;
            J.Frame=Frame;J.Enabled=H->IsConstraintEnabled();J.Broken=H->IsConstraintBroken();J.Breaking=H->IsConstraintBreaking();
            J.CollisionEnabled=H->GetSettings().bCollisionEnabled;J.LinearSolver=H->GetSettings().bUseLinearSolver;
            J.LinearRaw=GP020NativeForceContact::Vec(H->GetLinearImpulse());J.AngularRaw=GP020NativeForceContact::Vec(H->GetAngularImpulse());
            J.LinearViolation=H->GetLinearViolation();J.AngularViolation=H->GetAngularViolation();
            J.Bound=FC::finite(J.LinearRaw)&&FC::finite(J.AngularRaw)&&std::isfinite(J.LinearViolation)&&std::isfinite(J.AngularViolation);
            if(J.Bound)Out.Rows[I]=J;
        }
    }
    Out.Complete=Complete&&Out.Visited==Out.Slots&&Matches[0]==1&&Matches[1]==1&&Out.Rows[0].Bound&&Out.Rows[1].Bound;
    if(!Out.Complete)Out.Rows={}; // no partial identity masquerading as exact pair
    return Out;
}

CS::Settings ReadSettingsPT(const Solver& S)
{
    CS::Settings Out;
    Out.minDt = S.GetMinDeltaTime_External();
    Out.maxDt = S.GetMaxDeltaTime_External();
    Out.maxSubsteps = S.GetMaxSubSteps_External();
    switch (S.GetThreadingMode())
    {
    case Chaos::EThreadingModeTemp::SingleThread: Out.threading=CS::Threading::SingleThread; break;
    case Chaos::EThreadingModeTemp::TaskGraph: Out.threading=CS::Threading::TaskGraph; break;
    default: Out.threading=CS::Threading::Unknown; break;
    }
    Out.asyncResults = S.IsUsingAsyncResults();
    return Out;
}

struct FStepWitness
{
    int32 Frame=INDEX_NONE;
    std::array<FC::IntegrationInput,2> Pre{},Post{};
    FC::PostSolveSnapshot Contact{};
    FJointWitness Joints{};
};

struct FState
{
    Solver* Expected; // compared, never used after teardown
    const FPin Rod, Payload;
    const FJointPins Joints;
    const CS::Binding Binding;
    const CS::Threading Threading;
    CS::Segment<256> Segment;
    const FName StatName; // construct on GT, not callback
    const std::size_t Target;
    std::atomic<bool> NativeInitialized{false};
    std::atomic<bool> Destroyed{false};
    std::atomic<bool> Teardown{false};
    // Same recorder/window and exact completed index, not a second solver
    // or an independent clock. All storage allocated before attachment.
    std::array<FStepWitness,256> Witness{};
    std::size_t WitnessCompleted=0;
    std::atomic_flag WitnessWriter=ATOMIC_FLAG_INIT;

    FState(Solver* S, FPin R, FPin P,FJointPins J, CS::Binding B, FName Name, std::size_t Target)
        : Expected(S), Rod(MoveTemp(R)), Payload(MoveTemp(P)), Joints(MoveTemp(J)),Binding(B),
          Threading(S ? ReadSettingsPT(*S).threading : CS::Threading::Unknown),
          Segment(B,Target), StatName(Name),Target(Target) {}

    void Invalidate() { Segment.invalidate(); }

    void RecordWitnessPT(Solver& S,const CS::Event& E)
    {
        if(WitnessCompleted>=Witness.size()){Invalidate();return;}
        auto& Row=Witness[WitnessCompleted];
        if(E.phase==CS::Phase::PreSimulate){Row.Frame=E.frame;return;}
        if(E.phase==CS::Phase::PostAdvance){++WitnessCompleted;return;}
        if(E.phase!=CS::Phase::PreIntegrate&&E.phase!=CS::Phase::PostIntegrate&&E.phase!=CS::Phase::PostSolve)return;
        if(E.frame!=Row.Frame){Invalidate();return;}
        const Chaos::FPBDRigidParticleHandle* R=nullptr,*P=nullptr;
        const auto RBody=ReadBodyPT(S,Rod,&R), PBody=ReadBodyPT(S,Payload,&P);
        if(E.phase==CS::Phase::PostSolve)
        {
            if(R&&P&&R!=P&&CS::validBody(RBody,Rod.Token)&&CS::validBody(PBody,Payload.Token))
            {
                Row.Contact=GP020NativeForceContact::ReadPostSolvePT(S,R,P);
                // The exact incarnation-checked native resolver above, not
                // the standalone helper, establishes target pin provenance.
                Row.Contact.originalPinsVerified=Row.Contact.frame==E.frame&&Row.Contact.allocatorEpoch>=0;
                Row.Joints=ReadJointsPT(S,Joints,R,P,E.frame);
            }
            return;
        }
        const auto Phase=E.phase==CS::Phase::PreIntegrate?FC::Phase::PreIntegrate:FC::Phase::PostIntegrate;
        auto& Inputs=Phase==FC::Phase::PreIntegrate?Row.Pre:Row.Post;
        if(R)Inputs[0]=GP020NativeForceContact::ReadIntegrationPT(*R,Rod.Token,E.frame,Phase);
        if(P)Inputs[1]=GP020NativeForceContact::ReadIntegrationPT(*P,Payload.Token,E.frame,Phase);
    }

    // Only callable inside the six exact native solver phases. No UObject,
    // logging, allocation, waiting or engine setting mutation here.
    void OnPhase(Solver* Actual, CS::Phase Phase, double Dt)
    {
        // Serialize the entire native callback body, including sidecar writes.
        // Concurrent producer is a sticky failure, never a competing writer.
        if(WitnessWriter.test_and_set(std::memory_order_acquire)){Invalidate();return;}
        struct FGuard {std::atomic_flag& Flag;~FGuard(){Flag.clear(std::memory_order_release);}} Guard{WitnessWriter};
        if (Teardown.load(std::memory_order_acquire) ||
            !Actual || Actual != Expected ||
            Threading == CS::Threading::Unknown || ReadSettingsPT(*Actual).threading != Threading ||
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
        // B031 C2248: the concrete override is private, but the public base
        // virtual dispatches to that same override on the already verified
        // native FPBDRigidsSolver. Do not qualify the base implementation.
        E.resim = static_cast<const Chaos::FPhysicsSolverBase&>(*Actual).IsResimming();
        if (Phase == CS::Phase::PreBuffer || Phase == CS::Phase::PostAdvance)
            E.bodies = {ReadBodyPT(*Actual, Rod), ReadBodyPT(*Actual, Payload)};
        // Only an accepted event in the existing fixed recording window
        // contributes to the same-index force/contact sidecar.
        if(Segment.observe(E))RecordWitnessPT(*Actual,E);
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
        if(State->Segment.initialized())State->NativeInitialized.store(true,std::memory_order_release);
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
                Entry.Get<0>().Idx == State->Joints.Anchor.Index.Idx ||
                Entry.Get<1>() == State->Rod.Address ||
                Entry.Get<1>() == State->Payload.Address || Entry.Get<1>()==State->Joints.Anchor.Address)
                State->Invalidate();
    }
    void OnPhysicsObjectUnregistered_Internal(Chaos::FConstPhysicsObjectHandle Object) override
    {
        if (Object == State->Rod.Object || Object == State->Payload.Object || Object==State->Joints.Anchor.Object)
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
bool ResolvePinLockedGT(UPrimitiveComponent& C, FBodyInstance* Original,
                        Solver& S, uint64 Token, FPin& Out,bool bAnchor=false)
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
    const auto ObjectState=External.ObjectState();
    if ((!bAnchor&&ObjectState!=Chaos::EObjectStateType::Dynamic)||
        (bAnchor&&ObjectState!=Chaos::EObjectStateType::Static&&ObjectState!=Chaos::EObjectStateType::Kinematic)||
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

bool SamePin(const FPin& A,const FPin& B)
{
    return A.OwnerValidated&&B.OwnerValidated&&A.Token==B.Token&&A.Index.Idx==B.Index.Idx&&
        A.Address==B.Address&&A.Object==B.Object&&A.Incarnation.Get()==B.Incarnation.Get();
}
// Same original component/instance/ordered endpoint gates as the accepted
// B030 GT capture; obtain exact proxy incarnation pins, not GT force values.
bool ResolveJointPinsGT(FPhysScene_Chaos& Scene,UStaticMeshComponent* Rod,UStaticMeshComponent* Payload,
                       const FPin& RodPin,const FPin& PayloadPin,FJointPins& Out)
{
    if(!IsInGameThread()||!IsValid(Rod)||!IsValid(Payload)||!IsValid(Rod->GetOwner())||
       Rod->GetWorld()!=Payload->GetWorld()||!Rod->GetWorld()||Rod->GetWorld()->GetPhysicsScene()!=&Scene)return false;
    auto* S=Scene.GetSolver();if(!S)return false;
    AActor* Owner=Rod->GetOwner();
    UPrimitiveComponent* Anchor=nullptr;TArray<UPrimitiveComponent*> Primitives;Owner->GetComponents<UPrimitiveComponent>(Primitives);
    for(auto* C:Primitives)if(IsValid(C)&&C->GetFName()==FName(TEXT("Anchor"))){if(Anchor)return false;Anchor=C;}
    std::array<UPhysicsConstraintComponent*,2> Components{};TArray<UPhysicsConstraintComponent*> Joints;Owner->GetComponents<UPhysicsConstraintComponent>(Joints);
    for(auto* C:Joints)if(IsValid(C))for(int32 I=0;I<2;++I)
        if(C->GetFName()==FName(I==0?TEXT("AnchorJoint"):TEXT("PayloadJoint"))){if(Components[I])return false;Components[I]=C;}
    if(!IsValid(Anchor)||Anchor->GetOwner()!=Owner||Anchor->GetWorld()!=Rod->GetWorld()||Anchor==Rod||Anchor==Payload||
       !Components[0]||!Components[1]||Components[0]==Components[1])return false;
    for(int32 I=0;I<2;++I)
    {
        auto* C=Components[I];if(C->GetOwner()!=Owner||C->GetWorld()!=Rod->GetWorld()||!C->IsRegistered())return false;
        UPrimitiveComponent *A=nullptr,*B=nullptr;FName BA,BB;C->GetConstrainedComponents(A,BA,B,BB);
        if(A!=Rod||B!=(I==0?Anchor:Payload)||!BA.IsNone()||!BB.IsNone())return false;
    }
    bool bValid=false;FJointPins Pins;
    const bool bLocked=FPhysicsCommand::ExecuteRead(&Scene,[&]()
    {
        FPin R{},P{};
        if(!ResolvePinLockedGT(*Rod,Rod->GetBodyInstance(NAME_None,false),*S,RodPin.Token,R)||
           !ResolvePinLockedGT(*Payload,Payload->GetBodyInstance(NAME_None,false),*S,PayloadPin.Token,P)||
           !SamePin(R,RodPin)||!SamePin(P,PayloadPin))return;
        auto* BI=Anchor->GetBodyInstance(NAME_None,false);
        if(!BI||BI->GetPhysicsScene()!=&Scene||!ResolvePinLockedGT(*Anchor,BI,*S,4,Pins.Anchor,true)||
           Pins.Anchor.Address==R.Address||Pins.Anchor.Address==P.Address||Pins.Anchor.Index.Idx==R.Index.Idx||Pins.Anchor.Index.Idx==P.Index.Idx||
           Pins.Anchor.Object==R.Object||Pins.Anchor.Object==P.Object||Pins.Anchor.Incarnation.Get()==R.Incarnation.Get()||Pins.Anchor.Incarnation.Get()==P.Incarnation.Get())return;
        for(int32 I=0;I<2;++I)
        {
            auto* Instance=&Components[I]->ConstraintInstance;
            const auto* Legacy=Instance->GetPhysicsScene();
            const auto& Handle=Instance->ConstraintHandle;
            if((Legacy&&Legacy!=&Scene)||!Handle.IsValid()||!Handle.Constraint->IsType(Chaos::EConstraintType::JointConstraintType))return;
            auto* Joint=static_cast<Chaos::FJointConstraint*>(Handle.Constraint);
            auto* ProxyBase=Joint->GetProxy();
            if(!ProxyBase||ProxyBase->GetType()!=EPhysicsProxyType::JointConstraintType||ProxyBase->GetSolverBase()!=S||ProxyBase->GetMarkedDeleted()||
               FPhysicsUserData_Chaos::Get<FConstraintInstanceBase>(Joint->GetUserData())!=static_cast<FConstraintInstanceBase*>(Instance))return;
            const auto& Bodies=Joint->GetPhysicsBodies();const auto& Proxies=Joint->GetParticleProxies();
            const auto& Other=I==0?Pins.Anchor:P;
            if(Bodies[0]!=R.Object||Bodies[1]!=Other.Object||Proxies[0]!=R.Address||Proxies[1]!=Other.Address)return;
            auto* Proxy=static_cast<Chaos::FJointConstraintPhysicsProxy*>(ProxyBase);
            auto Stamp=Proxy->GetSyncTimestamp();if(!Stamp.IsValid())return;
            Pins.Joint[I]={Proxy,MoveTemp(Stamp),true};
        }
        bValid=Pins.Joint[0].Address!=Pins.Joint[1].Address&&Pins.Joint[0].Incarnation.Get()!=Pins.Joint[1].Incarnation.Get();
    });
    if(!bLocked||!bValid)return false;
    Out=MoveTemp(Pins);return true;
}

// The only proposed entry point is the exact native OnPhysScenePreTick
// callback (PhysScene_Chaos.cpp:2313; ChaosScene.cpp:374 before dispatch).
// The internal owner below installs that exact scene hook only after the
// shared M0 identity gate. Module/runtime activation remains absent.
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
    bool bRemovalComplete = false;
    bool bAllSolverDelegatesRemoved = true;
    bool bAbortRequested = false;
    bool bObserverEverRegistered = false;
    bool bTeardownEverInstalled = false;
    bool bDetachAttempted = false;
    bool bTeardownRemovalAttempted = false;
    // GT-only exact native receipt counters; no callbacks added.
    unsigned InstalledMask=0,RemovedMask=0;
    bool bRemovalSubmittedEver=false,bLaterQuiescentBoundary=false;
    uint64 ReleaseBoundary=0;
    int32 ReleaseFrame=INDEX_NONE;

    bool SafeRemovalBoundary(FPhysScene_Chaos* Scene) const
    {
        if (!IsInGameThread() || State->Teardown.load(std::memory_order_acquire) ||
            !Scene || Scene->GetSolver() != State->Expected || !State->Expected)
            return false;
        const auto& S = *State->Expected;
        return !S.IsShuttingDown() && !S.IsGameThreadFrozen() &&
               S.IsPendingTasksComplete() && !S.AreAnyTasksPending() &&
               ReadSettingsPT(S).threading != CS::Threading::Unknown;
    }
    bool SafeBoundary(FPhysScene_Chaos* Scene) const
    {
        return SafeRemovalBoundary(Scene) &&
               ReadSettingsPT(*State->Expected).threading==State->Threading &&
               !State->Expected->IsUsingAsyncResults() && State->Expected->GetRewindData()==nullptr;
    }

    bool SameOriginalPins(FPhysScene_Chaos& Scene) const
    {
        FPin R{}, P{};
        if (!ResolvePairGT(Scene,RodComponent.Get(),PayloadComponent.Get(),State->Binding,R,P))
            return false;
        if(!SamePin(R,State->Rod)||!SamePin(P,State->Payload))return false;
        FJointPins J;
        if(!ResolveJointPinsGT(Scene,RodComponent.Get(),PayloadComponent.Get(),R,P,J)||!SamePin(J.Anchor,State->Joints.Anchor))return false;
        for(std::size_t I=0;I<2;++I)if(!J.Joint[I].OwnerValidated||!State->Joints.Joint[I].OwnerValidated||
            J.Joint[I].Address!=State->Joints.Joint[I].Address||J.Joint[I].Incarnation.Get()!=State->Joints.Joint[I].Incarnation.Get())return false;
        return true;
    }

    void Attach(Solver& S)
    {
        if (!State->Segment.arm()) { bRemovalComplete=true; return; }
        // Teardown retained until the final later boundary; never rely on
        // removal submission alone as a world-lifetime witness.
        TeardownHandle = S.AddTeardownCallback(FDelegateTypes::Teardown(State));
        bTeardownEverInstalled=TeardownHandle.IsValid();
        PreBufferHandle = S.AddPreBufferCallback(FDelegateTypes::PreBuffer(State));
        PostAdvanceHandle = S.AddPostAdvanceCallback(FDelegateTypes::PostAdvance(State));
        InstalledMask=(PreBufferHandle.IsValid()?1u:0u)|(PostAdvanceHandle.IsValid()?2u:0u)|(TeardownHandle.IsValid()?4u:0u);
        if (!TeardownHandle.IsValid() || !PreBufferHandle.IsValid() ||
            !PostAdvanceHandle.IsValid()) State->Invalidate();
        Observer = S.CreateAndRegisterSimCallbackObject_External<FObserver>(State);
        bObserverEverRegistered=Observer!=nullptr;
        if (!Observer) State->Invalidate();
    }

    void Detach(Solver& S, bool Abort)
    {
        if (bDetachAttempted || !State->Segment.beginDetach(Abort)) return;
        bDetachAttempted=true;
        // Missing registration invalidates a successful receipt but does not
        // manufacture a resource to remove. Distinguish cleanup from success.
        const bool bHadPre=PreBufferHandle.IsValid(), bHadPost=PostAdvanceHandle.IsValid();
        const bool bPre = bHadPre && S.RemovePreBufferCallback(PreBufferHandle);
        if(bPre){PreBufferHandle.Reset();RemovedMask|=1u;}
        (void)State->Segment.delegateRemoved(CS::Delegate::PreBuffer,bPre);
        const bool bPost = bHadPost && S.RemovePostAdvanceCallback(PostAdvanceHandle);
        if(bPost){PostAdvanceHandle.Reset();RemovedMask|=2u;}
        (void)State->Segment.delegateRemoved(CS::Delegate::PostAdvance,bPost);
        bAllSolverDelegatesRemoved = (!bHadPre||bPre) && (!bHadPost||bPost);
        DetachBoundary = Boundaries;
        DetachFrame = S.GetCurrentFrame();
        if (Observer && !State->Destroyed.load(std::memory_order_acquire))
        {
            if (State->Segment.removalRequested())
            {
                bDetachSubmitted = true;bRemovalSubmittedEver=true;
                S.UnregisterAndFreeSimCallbackObject_External(Observer);
                Observer = nullptr;
            }
        }
        else State->Invalidate();
    }
    void FinishDetachAtBoundary(Solver& S)
    {
        if(!bDetachAttempted || bTeardownRemovalAttempted || bRemovalComplete || Boundaries<=DetachBoundary ||
           (bObserverEverRegistered&&!State->Destroyed.load(std::memory_order_acquire)))return;
        // For successful export, require a later natural advanced frame.
        // An aborted session with no registered observer may release resources
        // at a later quiescent boundary without claiming an integrated step.
        const bool bAdvanced=S.GetCurrentFrame()>DetachFrame;
        if(!bAdvanced&&!State->Segment.failed())return;
        bTeardownRemovalAttempted=true;
        const bool bHadTeardown=TeardownHandle.IsValid();
        const bool bTeardown=bHadTeardown&&S.RemoveTeardownCallback(TeardownHandle);
        if(bTeardown){TeardownHandle.Reset();RemovedMask|=4u;}
        bLaterQuiescentBoundary=true;ReleaseBoundary=Boundaries;ReleaseFrame=S.GetCurrentFrame();
        bAllSolverDelegatesRemoved=bAllSolverDelegatesRemoved&&(!bHadTeardown||bTeardown);
        (void)State->Segment.delegateRemoved(CS::Delegate::Teardown,bTeardown);
        if(bAdvanced&&bDetachSubmitted)(void)State->Segment.trySeal(true);
        bDetachSubmitted=false;
        bRemovalComplete=bAllSolverDelegatesRemoved;
    }
public:
    explicit FBoundarySession(TSharedRef<FState, ESPMode::ThreadSafe> InState,
                              UStaticMeshComponent* Rod, UStaticMeshComponent* Payload)
        : State(MoveTemp(InState)), RodComponent(Rod), PayloadComponent(Payload) {}
    FBoundarySession(const FBoundarySession&)=delete;
    FBoundarySession& operator=(const FBoundarySession&)=delete;

    void RequestAbortGT()
    {
        if(!IsInGameThread()) return;
        bAbortRequested=true;
        State->Invalidate();
        if(State->Segment.phase()==CS::SegmentPhase::Dormant) bRemovalComplete=true;
    }
    // Only on a native quiescent GT snapshot or proved destroyed-world
    // closure. No reading the non-atomic recorder while PT may be writing.
    bool CanInspectGT(FPhysScene_Chaos* Scene) const {return SafeRemovalBoundary(Scene);}
    void EvidenceGT(FJsonObject& Out) const
    {
        check(IsInGameThread());
        Out.SetNumberField(TEXT("target"),State->Target);
        Out.SetNumberField(TEXT("completed_updates"),State->WitnessCompleted);
        Out.SetNumberField(TEXT("natural_boundaries"),Boundaries);
        Out.SetNumberField(TEXT("installed_solver_mask"),InstalledMask);
        Out.SetNumberField(TEXT("removed_solver_mask"),RemovedMask);
        Out.SetBoolField(TEXT("observer_registered"),bObserverEverRegistered);
        Out.SetBoolField(TEXT("native_initialized"),State->NativeInitialized.load(std::memory_order_acquire));
        Out.SetBoolField(TEXT("unregister_submitted"),bRemovalSubmittedEver);
        Out.SetBoolField(TEXT("callback_destroyed"),State->Destroyed.load(std::memory_order_acquire));
        Out.SetBoolField(TEXT("later_quiescent_boundary"),bLaterQuiescentBoundary);
        Out.SetBoolField(TEXT("abort_requested"),bAbortRequested);
        Out.SetBoolField(TEXT("invalidated"),State->Segment.failed());
        Out.SetBoolField(TEXT("solver_teardown_seen"),State->Teardown.load(std::memory_order_acquire));
        Out.SetNumberField(TEXT("detach_boundary"),DetachBoundary);
        Out.SetNumberField(TEXT("detach_frame"),DetachFrame);
        Out.SetNumberField(TEXT("release_boundary"),ReleaseBoundary);
        Out.SetNumberField(TEXT("release_frame"),ReleaseFrame);
    }
    bool CanReleaseGT(FPhysScene_Chaos* Scene) const
    {
        // Exactly the owner + FBoundarySession references must remain.
        // This is a supplementary check, not a substitute for quiescence
        // and acknowledged native callback/handle removal.
        return IsInGameThread() && bRemovalComplete && SafeRemovalBoundary(Scene) &&
               State.GetSharedReferenceCount()==2;
    }
    bool CanReleaseDestroyedWorldGT() const
    {
        // Called only after independently proved exact world destruction,
        // outside GC and all broadcasts; never access the saved solver.
        return IsInGameThread() && State->Segment.failed() &&
            (!bObserverEverRegistered||State->Destroyed.load(std::memory_order_acquire)) &&
            (!bTeardownEverInstalled||!TeardownHandle.IsValid()||State->Teardown.load(std::memory_order_acquire)) &&
            State.GetSharedReferenceCount()==2;
    }
    bool CanExportGT(FPhysScene_Chaos* Scene) const
    {
        return CanReleaseGT(Scene) && SafeBoundary(Scene) && State->Segment.phase()==CS::SegmentPhase::Sealed &&
               !State->Segment.failed() && SameOriginalPins(*Scene);
    }
    void OnWorldCleanupGT(FPhysScene_Chaos* Scene)
    {
        RequestAbortGT();
        // Engine OnWorldCleanup is after its own WaitPhysScenes. This is
        // only an abort/removal path, never a successful seal boundary.
        if(!SafeRemovalBoundary(Scene)) return;
        const auto P=State->Segment.phase();
        if(P==CS::SegmentPhase::WaitingInit || P==CS::SegmentPhase::Recording ||
           P==CS::SegmentPhase::TargetReached) Detach(*State->Expected,true);
    }
    void OnScenePreTick(FPhysScene_Chaos* Scene, float /*NotPhysicsDt*/)
    {
        // Only a native boundary invocation counts. No arbitrary GT call,
        // waiting, forcing a tick, changing async mode or pause state.
        if (!SafeRemovalBoundary(Scene)) { State->Invalidate(); return; }
        // A mode/settings transition permanently invalidates measurement,
        // but must not prevent safe cleanup at a later quiescent boundary.
        if (!SafeBoundary(Scene)) RequestAbortGT();
        ++Boundaries;
        auto& S = *State->Expected;
        const auto P = State->Segment.phase();
        // Re-resolve the current original BI and incarnation under the scene
        // lock at every natural GT boundary, including the final one.
        // A missing/replaced owner invalidates data, not the cleanup path.
        if (P != CS::SegmentPhase::Sealed && !SameOriginalPins(*Scene)) State->Invalidate();
        if (P == CS::SegmentPhase::Dormant)
        {
            if(bAbortRequested || State->Segment.failed()) { bRemovalComplete=true; return; }
            Attach(S);
            return;
        }
        if (P == CS::SegmentPhase::WaitingInit || P == CS::SegmentPhase::Recording ||
            P == CS::SegmentPhase::TargetReached)
        {
            if (P == CS::SegmentPhase::TargetReached || State->Segment.failed() || bAbortRequested || Boundaries >= 1024)
                Detach(S,bAbortRequested || State->Segment.failed() || P != CS::SegmentPhase::TargetReached);
            return;
        }
        if (P == CS::SegmentPhase::Detaching) FinishDetachAtBoundary(S);
        // Scene-hook removal and packet copy happen outside this broadcast.
    }
};

namespace
{
using J = TSharedRef<FJsonObject>;
using A = TArray<TSharedPtr<FJsonValue>>;
J Obj(){return MakeShared<FJsonObject>();}
TSharedPtr<FJsonValue> O(const J& V){return MakeShared<FJsonValueObject>(V);}
void Vec(const J& Jt,const TCHAR* Key,const CS::Vec3& V)
{
    Jt->SetArrayField(Key,{MakeShared<FJsonValueNumber>(V[0]),
                           MakeShared<FJsonValueNumber>(V[1]),
                           MakeShared<FJsonValueNumber>(V[2])});
}
bool Token(const FString& V)
{
    if(V.IsEmpty() || V.Len()>64) return false;
    for(TCHAR C:V) if(!((C>=TEXT('A')&&C<=TEXT('Z'))||(C>=TEXT('a')&&C<=TEXT('z'))||
                       (C>=TEXT('0')&&C<=TEXT('9'))||C==TEXT('_')||C==TEXT('-'))) return false;
    return true;
}
FString ReceiptToken(TCHAR Prefix,uint64 Id)
{
    return FString::Printf(TEXT("%c%llu"),Prefix,static_cast<unsigned long long>(Id));
}
constexpr const TCHAR* Phases[]={TEXT("PRE_SIMULATE"),TEXT("PRE_INTEGRATE"),
    TEXT("POST_INTEGRATE"),TEXT("POST_SOLVE"),TEXT("PRE_BUFFER"),TEXT("POST_ADVANCE")};
J InputJson(const FC::IntegrationInput& X,const TCHAR* Role)
{
    J V=Obj();V->SetStringField(TEXT("role"),Role);V->SetBoolField(TEXT("valid"),X.valid);
    if(!X.valid)return V; // never manufacture zero values on missing input
    V->SetStringField(TEXT("body_token"),ReceiptToken(TEXT('b'),X.token));
    V->SetNumberField(TEXT("frame"),X.frame);
    V->SetStringField(TEXT("phase"),X.phase==FC::Phase::PreIntegrate?TEXT("PRE_INTEGRATE"):TEXT("POST_INTEGRATE"));
    Vec(V,TEXT("v_cm_s"),X.v);Vec(V,TEXT("w_rad_s"),X.w);
    if(X.phase==FC::Phase::PostIntegrate){Vec(V,TEXT("saved_pre_v_cm_s"),X.savedV);Vec(V,TEXT("saved_pre_w_rad_s"),X.savedW);}
    Vec(V,TEXT("acceleration_cm_s2"),X.acceleration);Vec(V,TEXT("angular_acceleration_rad_s2"),X.angularAcceleration);
    Vec(V,TEXT("linear_impulse_velocity_cm_s"),X.linearImpulseVelocity);Vec(V,TEXT("angular_impulse_velocity_rad_s"),X.angularImpulseVelocity);
    V->SetNumberField(TEXT("linear_drag"),X.linearDrag);V->SetNumberField(TEXT("angular_drag"),X.angularDrag);
    V->SetNumberField(TEXT("max_linear_speed_sq"),X.maxLinearSpeedSq);V->SetNumberField(TEXT("max_angular_speed_sq"),X.maxAngularSpeedSq);
    V->SetBoolField(TEXT("gravity_enabled"),X.gravity);V->SetBoolField(TEXT("gyro_enabled"),X.gyro);
    return V;
}
J ListJson(const FC::ListSummary& L)
{
    J V=Obj();V->SetNumberField(TEXT("expected_slots"),L.expected);V->SetNumberField(TEXT("visited_slots"),L.visited);
    V->SetNumberField(TEXT("null_slots"),L.nullSlots);V->SetNumberField(TEXT("invalid_slots"),L.invalidSlots);
    V->SetNumberField(TEXT("rod_foreign"),L.rodForeign);V->SetNumberField(TEXT("payload_foreign"),L.payloadForeign);
    V->SetNumberField(TEXT("rod_payload"),L.rodPayload);V->SetNumberField(TEXT("other"),L.other);
    V->SetNumberField(TEXT("enabled_target_entries"),L.enabledTargetEntries);V->SetNumberField(TEXT("active_target_points"),L.activeTargetPoints);
    V->SetNumberField(TEXT("max_target_raw_component"),L.maxTargetRawComponent);
    V->SetBoolField(TEXT("overflow"),L.overflow);V->SetBoolField(TEXT("complete_view"),L.completeView());return V;
}
J JointJson(const FJointWitness& W,const CS::Binding& Binding,uint64 AnchorToken)
{
    J Out=Obj();Out->SetBoolField(TEXT("complete_proxy_view"),W.Complete);
    Out->SetNumberField(TEXT("slots"),W.Slots);Out->SetNumberField(TEXT("visited"),W.Visited);
    Out->SetBoolField(TEXT("current_step_writer_proven"),false);
    A Rows;
    if(W.Complete)for(std::size_t I=0;I<2;++I)
    {
        const auto& S=W.Rows[I];J V=Obj();V->SetStringField(TEXT("id"),I==0?TEXT("AnchorJoint"):TEXT("PayloadJoint"));
        V->SetStringField(TEXT("a"),ReceiptToken(TEXT('b'),Binding.rod));V->SetStringField(TEXT("b"),ReceiptToken(TEXT('b'),I==0?AnchorToken:Binding.payload));
        V->SetNumberField(TEXT("frame"),S.Frame);V->SetBoolField(TEXT("enabled"),S.Enabled);
        V->SetBoolField(TEXT("broken"),S.Broken);V->SetBoolField(TEXT("breaking"),S.Breaking);
        V->SetBoolField(TEXT("collision_enabled"),S.CollisionEnabled);V->SetBoolField(TEXT("linear_solver"),S.LinearSolver);
        Vec(V,TEXT("linear_solver_result_raw"),S.LinearRaw);Vec(V,TEXT("angular_solver_result_raw"),S.AngularRaw);
        V->SetNumberField(TEXT("linear_violation_raw"),S.LinearViolation);V->SetNumberField(TEXT("angular_violation_raw"),S.AngularViolation);
        Rows.Add(O(V));
    }
    Out->SetArrayField(TEXT("rows"),Rows);return Out;
}
J ContactJson(const FC::PostSolveSnapshot& C)
{
    J V=Obj();V->SetBoolField(TEXT("original_pins_verified"),C.originalPinsVerified);
    V->SetBoolField(TEXT("complete_views"),C.completeViews());V->SetBoolField(TEXT("isolation_proven"),false);
    if(C.originalPinsVerified)
    {
        V->SetNumberField(TEXT("frame"),C.frame);V->SetNumberField(TEXT("allocator_epoch"),C.allocatorEpoch);
        V->SetObjectField(TEXT("ordinary"),ListJson(C.ordinary));V->SetObjectField(TEXT("ccd"),ListJson(C.ccd));
    }
    return V;
}
}

// A GT owner is retained by its future module/fixture controller until
// CanRelease is actually observed. Hooks use weak references, not raw this.
// This candidate intentionally has no module construction/call site.
class FClockSessionOwner final : public TSharedFromThis<FClockSessionOwner,ESPMode::ThreadSafe>
{
    TWeakObjectPtr<UWorld> World;
    FObjectKey WorldKey;
    FPhysScene_Chaos* SceneIdentity=nullptr; // compare only; re-resolve through live world
    TSharedPtr<FState,ESPMode::ThreadSafe> State;
    TUniquePtr<FBoundarySession> Session;
    FString Run,Nonce,WorldPath;
    FDelegateHandle SceneHook,CleanupHook,TearDownHook,FinishDestroyHook;
    bool bStopped=false, bHooksRemoved=false, bExportEligible=false, bPacketTaken=false;
    bool bHooksRemovalAttempted=false;
    bool bWorldEnding=false, bFinishDestroySeen=false, bDestroyedWorldClosure=false;
    unsigned InstalledSceneMask=0,RemovedSceneMask=0;

    bool ExactWorldEvent(UWorld* W) const
    {return IsInGameThread()&&W&&FObjectKey(W)==WorldKey;}

    FPhysScene_Chaos* LiveScene() const
    {
        UWorld* W=World.Get();
        return IsValid(W) && W->GetPhysicsScene()==SceneIdentity ? W->GetPhysicsScene():nullptr;
    }
    void Ending(UWorld* W)
    {
        if(!ExactWorldEvent(W)) return;
        bWorldEnding=true;
        if(Session) Session->RequestAbortGT();
    }
    void Cleanup(UWorld* W)
    {
        if(!ExactWorldEvent(W)) return;
        Ending(W);
        if(Session) Session->OnWorldCleanupGT(LiveScene());
    }
    void FinishDestroy(UWorld* W)
    {
        if(!ExactWorldEvent(W)) return;
        Ending(W);
        bFinishDestroySeen=true;
    }
    void PreTick(FPhysScene_Chaos* Scene,float Dt)
    {
        if(!IsInGameThread() || bStopped || !Session || Scene!=LiveScene()) return;
        if(bWorldEnding) Session->RequestAbortGT();
        Session->OnScenePreTick(Scene,Dt);
    }
    bool RemoveHooksGT(FPhysScene_Chaos* Scene,bool bWorldGone=false)
    {
        if(!IsInGameThread()||IsGarbageCollecting()||bHooksRemovalAttempted||
           (!bWorldGone&&(!Scene||Scene!=LiveScene()))||
           (bWorldGone&&(!bFinishDestroySeen||WorldKey.ResolveObjectPtrEvenIfUnreachable()!=nullptr)))return false;
        bStopped=true;bHooksRemovalAttempted=true;
        // Exact scene destruction is independently proved before using the
        // world-gone path. Never dereference a stale scene pointer. Its own
        // delegate storage was destroyed with the scene, unlike global hooks.
        const bool A0=bWorldGone||!SceneHook.IsValid()||Scene->OnPhysScenePreTick.Remove(SceneHook);
        const bool A1=!CleanupHook.IsValid() || FWorldDelegates::OnWorldCleanup.Remove(CleanupHook);
        const bool A2=!TearDownHook.IsValid() || FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHook);
        const bool A3=!FinishDestroyHook.IsValid() || FWorldDelegates::OnPreWorldFinishDestroy.Remove(FinishDestroyHook);
        // Count only successful removal of a previously installed handle.
        // Destroyed scene storage is not an explicit Remove acknowledgement.
        if(A0){if(!bWorldGone&&SceneHook.IsValid())RemovedSceneMask|=1u;SceneHook.Reset();}
        if(A1){if(CleanupHook.IsValid())RemovedSceneMask|=2u;CleanupHook.Reset();}
        if(A2){if(TearDownHook.IsValid())RemovedSceneMask|=4u;TearDownHook.Reset();}
        if(A3){if(FinishDestroyHook.IsValid())RemovedSceneMask|=8u;FinishDestroyHook.Reset();}
        bHooksRemoved=A0&&A1&&A2&&A3;
        if(!bHooksRemoved && State) State->Invalidate();
        return bHooksRemoved;
    }
public:
    // Only one owner per independently authorized disposable fixture/run.
    // The future controller must call this outside a physics dispatch and
    // retain the instance until PollClosedGT confirms release; no hot unload.
    bool StartGT(AActor* Pendulum,AActor* Payload,CS::Binding Binding,std::size_t Target)
    {
        if(!IsInGameThread()||State||!IsValid(Pendulum)||!IsValid(Payload)||
           !CS::validBinding(Binding)||Target<1||Target>256||
           !FParse::Param(FCommandLine::Get(),TEXT("GP020MeasurementClock")))
            return false;
        UWorld* W=Pendulum->GetWorld();
        if(!IsValid(W)||W->bIsTearingDown||Payload->GetWorld()!=W||!W->GetPhysicsScene())return false;
        auto* Scene=W->GetPhysicsScene();
        auto* S=Scene->GetSolver();
        if(!S||S->IsShuttingDown()||S->IsGameThreadFrozen()||S->GetRewindData()||
           !S->IsPendingTasksComplete()||S->AreAnyTasksPending()||!CS::validSettings(ReadSettingsPT(*S)))return false;

        // Reuse the single shared original fixture guard, not a second map/actor
        // whitelist. Only a fully collected M0 receipt with its intentional
        // unresolved clock/contact marker can enter this candidate.
        TSharedPtr<FJsonObject> M0;
        const FString Raw=UGP020MeasurementLibrary::CapturePendulum(Pendulum,Payload);
        auto Reader=TJsonReaderFactory<TCHAR>::Create(Raw);
        if(!FJsonSerializer::Deserialize(Reader,M0)||!M0.IsValid())return false;
        FString Schema,Mode,Role,Status,Gap,ActualPendulum,ActualPayload;
        const A* Issues=nullptr;
        if(!M0->TryGetStringField(TEXT("schema"),Schema)||Schema!=TEXT("GP020Measurement.v1")||
           !M0->TryGetStringField(TEXT("mode"),Mode)||Mode!=TEXT("PENDULUM")||
           !M0->TryGetStringField(TEXT("role"),Role)||Role!=TEXT("authority_sp")||
           !M0->TryGetStringField(TEXT("status"),Status)||Status!=TEXT("PARTIAL_OR_BLOCKED")||
           !M0->TryGetStringField(TEXT("world"),WorldPath)||WorldPath!=W->GetPathName()||
           !M0->TryGetStringField(TEXT("pendulum"),ActualPendulum)||ActualPendulum!=Pendulum->GetPathName()||
           !M0->TryGetStringField(TEXT("payload"),ActualPayload)||ActualPayload!=Payload->GetPathName()||
           !M0->TryGetStringField(TEXT("run"),Run)||!Token(Run)||
           !M0->TryGetStringField(TEXT("nonce"),Nonce)||!Token(Nonce)||
           !M0->TryGetArrayField(TEXT("issues"),Issues)||!Issues||Issues->Num()!=1||
           !(*Issues)[0].IsValid()||!(*Issues)[0]->TryGetString(Gap)||
           Gap!=TEXT("CONTACT_FORCE_WRITER_AND_SOLVER_CLOCK_UNVERIFIED"))return false;
        UStaticMeshComponent *Rod=nullptr,*Bob=nullptr;
        TArray<UStaticMeshComponent*> Components;
        Pendulum->GetComponents<UStaticMeshComponent>(Components);
        for(auto* C:Components) if(IsValid(C)&&C->GetFName()==FName(TEXT("PhysicsRod")))
        {if(Rod)return false; Rod=C;}
        Bob=Cast<UStaticMeshComponent>(Payload->GetRootComponent());
        FPin R{},P{};FJointPins J;
        if(!ResolvePairGT(*Scene,Rod,Bob,Binding,R,P)||!ResolveJointPinsGT(*Scene,Rod,Bob,R,P,J))return false;
        World=W;WorldKey=FObjectKey(W);SceneIdentity=Scene;
        State=MakeShared<FState,ESPMode::ThreadSafe>(S,MoveTemp(R),MoveTemp(P),MoveTemp(J),Binding,
            FName(TEXT("GP020NativeClock")),Target);
        Session=MakeUnique<FBoundarySession>(State.ToSharedRef(),Rod,Bob);
        TWeakPtr<FClockSessionOwner,ESPMode::ThreadSafe> Weak=AsShared();
        SceneHook=Scene->OnPhysScenePreTick.AddLambda([Weak](FPhysScene_Chaos* Sc,float Dt)
        {if(auto Self=Weak.Pin())Self->PreTick(Sc,Dt);});
        CleanupHook=FWorldDelegates::OnWorldCleanup.AddLambda([Weak](UWorld* A0,bool,bool)
        {if(auto Self=Weak.Pin())Self->Cleanup(A0);});
        TearDownHook=FWorldDelegates::OnWorldBeginTearDown.AddLambda([Weak](UWorld* A0)
        {if(auto Self=Weak.Pin())Self->Ending(A0);});
        FinishDestroyHook=FWorldDelegates::OnPreWorldFinishDestroy.AddLambda([Weak](UWorld* A0)
        {if(auto Self=Weak.Pin())Self->FinishDestroy(A0);});
        InstalledSceneMask=(SceneHook.IsValid()?1u:0u)|(CleanupHook.IsValid()?2u:0u)|
            (TearDownHook.IsValid()?4u:0u)|(FinishDestroyHook.IsValid()?8u:0u);
        if(!SceneHook.IsValid()||!CleanupHook.IsValid()||!TearDownHook.IsValid()||!FinishDestroyHook.IsValid())
        {
            // No solver observer has yet been registered. Clean up the
            // partially installed GT hooks synchronously outside broadcast.
            Session->RequestAbortGT();
            (void)RemoveHooksGT(Scene);
            return false;
        }
        return true;
    }
    void AbortGT()
    {
        if(IsInGameThread()&&Session)Session->RequestAbortGT();
    }
    // Called outside any delegate broadcast by the future GT controller.
    // If shutdown or mode changes prevent a proven clean release, return
    // false, retain the module and owner, and do not export.
    bool PollClosedGT()
    {
        if(!IsInGameThread()||IsGarbageCollecting()||!Session||!State)return false;
        if(bHooksRemoved)return true;
        if(bFinishDestroySeen)
        {
            // UWorld::FinishDestroy broadcasts BEFORE synchronous scene
            // deletion. The even-if-unreachable key must later resolve null
            // outside GC, with no remaining native state references and real
            // observer destruction (if registered). Never seal/export here.
            if(WorldKey.ResolveObjectPtrEvenIfUnreachable()!=nullptr||!Session->CanReleaseDestroyedWorldGT())return false;
            bExportEligible=false;
            bDestroyedWorldClosure=RemoveHooksGT(nullptr,true);
            return bDestroyedWorldClosure;
        }
        auto* Scene=LiveScene();
        if(!Session->CanReleaseGT(Scene))return false;
        bExportEligible=!bWorldEnding&&Session->CanExportGT(Scene);
        return RemoveHooksGT(Scene);
    }
    bool HasNativeSessionGT() const {return IsInGameThread()&&State.IsValid();}
    bool ClosedGT() const {return IsInGameThread()&&bHooksRemoved;}
    bool DestroyedWorldClosureGT() const {return ClosedGT()&&bDestroyedWorldClosure;}
    TSharedPtr<FJsonObject> LifecycleGT() const
    {
        if(!IsInGameThread()||IsGarbageCollecting()||!Session||!State)return {};
        // Once exact hooks and state references are detached there are no
        // remaining native producers. Otherwise require current natural
        // scheduler quiescence. Omit the witness when not inspectable.
        if(!bHooksRemoved&&!Session->CanInspectGT(LiveScene()))return {};
        auto R=MakeShared<FJsonObject>();
        R->SetStringField(TEXT("schema"),TEXT("GP020.ClockLifecycle.v1"));
        R->SetStringField(TEXT("run"),Run);R->SetStringField(TEXT("nonce"),Nonce);
        R->SetStringField(TEXT("world"),WorldPath);
        R->SetBoolField(TEXT("quiescent_snapshot"),true);
        R->SetBoolField(TEXT("scene_hooks_closed"),bHooksRemoved);
        R->SetBoolField(TEXT("destroyed_world_closure"),bDestroyedWorldClosure);
        R->SetNumberField(TEXT("installed_scene_mask"),InstalledSceneMask);
        R->SetNumberField(TEXT("removed_scene_mask"),RemovedSceneMask);
        Session->EvidenceGT(*R);return R;
    }
    // Produces the same existing receiver schema, not a second clock or
    // calibration pipeline. No file write and no physical mutation.
    FString TakePacketGT()
    {
        if(!IsInGameThread()||!bHooksRemoved||!bExportEligible||bPacketTaken||
           !Session||!State||!World.IsValid()||World->bIsTearingDown||!Session->CanExportGT(LiveScene()))return {};
        const auto Updates=State->Segment.snapshot();
        if(Updates.empty()||Updates.size()>256||State->WitnessCompleted!=Updates.size())return {};
        for(std::size_t I=0;I<Updates.size();++I)if(State->Witness[I].Frame!=Updates[I].events[0].frame)return {};
        J Root=Obj();
        Root->SetStringField(TEXT("schema"),TEXT("GP020.CompletedStepReview.v1"));
        Root->SetNumberField(TEXT("engine_cl"),56057345);
        Root->SetStringField(TEXT("solver_source_sha256"),TEXT("fd4babbb48126a16336de46900845f70f8530acc3afa210117f658252e765525"));
        Root->SetStringField(TEXT("evolution_source_sha256"),TEXT("c4095c6681f4480a1141de4e05a692a3977b5445e64608d9d7eb0bf3d301e42a"));
        Root->SetStringField(TEXT("world"),WorldPath);Root->SetStringField(TEXT("role"),TEXT("authority_sp"));
        Root->SetStringField(TEXT("run"),Run);Root->SetStringField(TEXT("nonce"),Nonce);
        Root->SetStringField(TEXT("solver_token"),ReceiptToken(TEXT('s'),State->Binding.solver));
        J Ids=Obj();
        Ids->SetStringField(TEXT("rod"),ReceiptToken(TEXT('b'),State->Binding.rod));
        Ids->SetStringField(TEXT("payload"),ReceiptToken(TEXT('b'),State->Binding.payload));
        Root->SetObjectField(TEXT("body_tokens"),Ids);
        Root->SetBoolField(TEXT("observation_only"),true);
        Root->SetStringField(TEXT("source_phase"),TEXT("PT_POST_ADVANCE_BUFFERED"));
        Root->SetBoolField(TEXT("force_free_proven"),false);Root->SetBoolField(TEXT("admission"),false);
        Root->SetNumberField(TEXT("dropped_events"),0);
        Root->SetBoolField(TEXT("overflow"),false);Root->SetBoolField(TEXT("teardown_invalidated"),false);
        Root->SetBoolField(TEXT("settings_change_observed"),false);Root->SetBoolField(TEXT("async_results"),false);
        Root->SetBoolField(TEXT("scene_hooks_detached"),true);
        Root->SetBoolField(TEXT("solver_delegates_detached"),true);
        Root->SetBoolField(TEXT("callback_destroyed"),true);
        Root->SetNumberField(TEXT("recorded_updates"),double(Updates.size()));
        A Rows,WitnessRows;
        Root->SetStringField(TEXT("force_contact_schema"),TEXT("GP020.ForceContactWitness.v1"));
        Root->SetStringField(TEXT("joint_witness_schema"),TEXT("GP020.JointPostSolveWitness.v1"));
        Root->SetStringField(TEXT("anchor_token"),ReceiptToken(TEXT('b'),State->Joints.Anchor.Token));
        Root->SetBoolField(TEXT("contact_absence_proven"),false);
        Root->SetBoolField(TEXT("force_writer_closure_proven"),false);
        for(const auto& U:Updates)
        {
            J Row=Obj();Row->SetNumberField(TEXT("sequence"),U.sequence);
            A Events;
            for(std::size_t I=0;I<U.events.size();++I)
            {
                const auto& E=U.events[I];J V=Obj();
                V->SetStringField(TEXT("phase"),Phases[I]);
                V->SetStringField(TEXT("solver_token"),ReceiptToken(TEXT('s'),E.solver));
                V->SetNumberField(TEXT("frame"),E.frame);V->SetNumberField(TEXT("time_s"),E.time);
                V->SetNumberField(TEXT("outer_dt_s"),E.outerDt);
                V->SetNumberField(TEXT("min_dt_s"),E.settings.minDt);V->SetNumberField(TEXT("max_dt_s"),E.settings.maxDt);
                V->SetNumberField(TEXT("max_substeps"),E.settings.maxSubsteps);
                V->SetBoolField(TEXT("async_results"),E.settings.asyncResults);V->SetBoolField(TEXT("resim"),E.resim);
                V->SetStringField(TEXT("threading_mode"),E.settings.threading==CS::Threading::SingleThread?
                    TEXT("SingleThread"):TEXT("TaskGraph"));
                if(I>=4)
                {
                    A Bodies;
                    for(std::size_t K=0;K<E.bodies.size();++K)
                    {
                        const auto& B=E.bodies[K];J Body=Obj();
                        Body->SetStringField(TEXT("role"),K==0?TEXT("rod"):TEXT("payload"));
                        Body->SetStringField(TEXT("body_token"),ReceiptToken(TEXT('b'),B.token));
                        Body->SetStringField(TEXT("state"),TEXT("DYNAMIC"));
                        Body->SetBoolField(TEXT("valid"),B.valid);
                        Body->SetBoolField(TEXT("original_owner_verified"),B.ownerVerified);
                        Body->SetBoolField(TEXT("same_solver_verified"),B.sameSolver);
                        Body->SetBoolField(TEXT("disabled"),B.disabled);
                        Vec(Body,TEXT("v_cm_s"),B.v);Vec(Body,TEXT("w_rad_s"),B.w);
                        Bodies.Add(O(Body));
                    }
                    V->SetArrayField(TEXT("bodies"),Bodies);
                }
                Events.Add(O(V));
            }
            Row->SetArrayField(TEXT("events"),Events);Rows.Add(O(Row));
            const auto& W=State->Witness[U.sequence];J WR=Obj();
            WR->SetNumberField(TEXT("sequence"),U.sequence);WR->SetNumberField(TEXT("frame"),W.Frame);
            WR->SetArrayField(TEXT("pre_integrate"),{O(InputJson(W.Pre[0],TEXT("rod"))),O(InputJson(W.Pre[1],TEXT("payload")))});
            WR->SetArrayField(TEXT("post_integrate"),{O(InputJson(W.Post[0],TEXT("rod"))),O(InputJson(W.Post[1],TEXT("payload")))});
            WR->SetObjectField(TEXT("post_solve"),ContactJson(W.Contact));
            WR->SetObjectField(TEXT("joint_post_solve"),JointJson(W.Joints,State->Binding,State->Joints.Anchor.Token));WitnessRows.Add(O(WR));
        }
        Root->SetArrayField(TEXT("updates"),Rows);
        Root->SetArrayField(TEXT("force_contact_witness"),WitnessRows);
        FString Out;
        auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
        if(!FJsonSerializer::Serialize(Root,Writer)||FTCHARToUTF8(*Out).Length()>4*1024*1024)return {};
        bPacketTaken=true;
        return Out;
    }
};

namespace
{
FString ControlStatus(const TCHAR* Status,bool bClosed,bool bDestroyedWorld=false,TSharedPtr<FJsonObject> Lifecycle={})
{
    J R=Obj();
    R->SetStringField(TEXT("schema"),TEXT("GP020.ClockControl.v1"));
    R->SetStringField(TEXT("status"),Status);
    R->SetBoolField(TEXT("closed"),bClosed);
    R->SetBoolField(TEXT("destroyed_world_closure"),bDestroyedWorld);
    R->SetBoolField(TEXT("admission"),false);R->SetBoolField(TEXT("force_free_proven"),false);
    if(Lifecycle.IsValid())R->SetObjectField(TEXT("lifecycle"),Lifecycle);
    FString Out;auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
    FJsonSerializer::Serialize(R,Writer);return Out;
}
bool ExplicitControlIdentity(const FString& Run,const FString& Nonce)
{
    if(!IsInGameThread()||IsGarbageCollecting()||!Token(Run)||!Token(Nonce)||
       !FParse::Param(FCommandLine::Get(),TEXT("GP020Measurement"))||
       !FParse::Param(FCommandLine::Get(),TEXT("GP020MeasurementClock")))return false;
    FString R,N;
    return FParse::Value(FCommandLine::Get(),TEXT("GP020MeasurementRun="),R)&&
           FParse::Value(FCommandLine::Get(),TEXT("GP020MeasurementNonce="),N)&&R==Run&&N==Nonce;
}
}
class FClockControl final : public IClockControl, public TSharedFromThis<FClockControl,ESPMode::ThreadSafe>
{
    TSharedPtr<FClockSessionOwner,ESPMode::ThreadSafe> Owner;
    FString Run,Nonce,Packet;
    FDelegateHandle EndFrameHook,PreExitHook;
    bool bAttempted=false,bClosed=false,bDelivered=false,bEnding=false,bStartAccepted=false;
    bool bHookRemovalFailed=false,bExplicitAbort=false;
    unsigned InstalledControlMask=0,RemovedControlMask=0;
    FString Status(const TCHAR* Code,bool bStatusClosed) const
    {
        auto L=Owner?Owner->LifecycleGT():TSharedPtr<FJsonObject>{};
        if(L.IsValid())
        {
            L->SetBoolField(TEXT("explicit_abort_sent"),bExplicitAbort);
            L->SetNumberField(TEXT("installed_control_mask"),InstalledControlMask);
            L->SetNumberField(TEXT("removed_control_mask"),RemovedControlMask);
        }
        return ControlStatus(Code,bStatusClosed,Owner&&Owner->DestroyedWorldClosureGT(),L);
    }
    bool Matches(const FString& R,const FString& N) const
    {return ExplicitControlIdentity(R,N)&&bAttempted&&R==Run&&N==Nonce;}
    void TickGT()
    {
        if(!IsInGameThread()||IsGarbageCollecting()||!Owner||bClosed)return;
        if(!Owner->PollClosedGT())return;
        bClosed=true;
        if(!bEnding&&bStartAccepted)Packet=Owner->TakePacketGT();
    }
    void EngineEndingGT()
    {
        if(!IsInGameThread())return;
        bEnding=true;
        if(Owner&&!bClosed)Owner->AbortGT();
    }
    // Never call from these hooks' own broadcast. The natural end-frame
    // hook may mark closure; explicit poll/shutdown acknowledges removal.
    bool RemoveControlHooksGT()
    {
        if(!IsInGameThread()||bHookRemovalFailed)return false;
        const bool E=!EndFrameHook.IsValid()||FCoreDelegates::OnEndFrame.Remove(EndFrameHook);
        const bool P=!PreExitHook.IsValid()||FCoreDelegates::OnEnginePreExit.Remove(PreExitHook);
        if(E){if(EndFrameHook.IsValid())RemovedControlMask|=1u;EndFrameHook.Reset();}
        if(P){if(PreExitHook.IsValid())RemovedControlMask|=2u;PreExitHook.Reset();}
        bHookRemovalFailed=!E||!P;
        return !bHookRemovalFailed;
    }
public:
    FString Start(AActor* Pendulum,AActor* Payload,int32 Target,const FString& R,const FString& N) override
    {
        if(!ExplicitControlIdentity(R,N)||bEnding||bAttempted||Target<1||Target>256)
            return ControlStatus(TEXT("START_DENIED"),false);
        bAttempted=true;Run=R;Nonce=N;
        Owner=MakeShared<FClockSessionOwner,ESPMode::ThreadSafe>();
        // Fixed receipt-local IDs; the independent tester must declare s1,
        // b2, b3 in its expectation before seeing the native packet.
        bStartAccepted=Owner->StartGT(Pendulum,Payload,CS::Binding{1,2,3},std::size_t(Target));
        if(!Owner->HasNativeSessionGT())
        {
            Owner.Reset();bClosed=true;
            return ControlStatus(TEXT("START_DENIED_NO_NATIVE_SESSION"),true);
        }
        TWeakPtr<FClockControl,ESPMode::ThreadSafe> Weak=AsShared();
        EndFrameHook=FCoreDelegates::OnEndFrame.AddLambda([Weak]()
        {if(auto Self=Weak.Pin())Self->TickGT();});
        PreExitHook=FCoreDelegates::OnEnginePreExit.AddLambda([Weak]()
        {if(auto Self=Weak.Pin())Self->EngineEndingGT();});
        InstalledControlMask=(EndFrameHook.IsValid()?1u:0u)|(PreExitHook.IsValid()?2u:0u);
        if(!EndFrameHook.IsValid()||!PreExitHook.IsValid())
        {bStartAccepted=false;Owner->AbortGT();}
        // A partially attached owner is retained and cannot be restarted.
        return Status(bStartAccepted?TEXT("START_ACCEPTED_PENDING"):TEXT("START_FAILED_CLEANUP_PENDING"),false);
    }
    FString Poll(const FString& R,const FString& N) override
    {
        if(!Matches(R,N))return ControlStatus(TEXT("POLL_DENIED"),false);
        TickGT();
        if(!bClosed)return Status(bEnding?TEXT("ABORT_CLEANUP_PENDING"):TEXT("OBSERVATION_OR_CLEANUP_PENDING"),false);
        if(!RemoveControlHooksGT())return Status(TEXT("CONTROL_HOOK_REMOVAL_UNVERIFIED"),false);
        if(!Packet.IsEmpty()&&!bDelivered&&!bEnding)
        {
            // Stamp only AFTER both actual control-hook removals succeeded.
            // This preserves the sealed native record values, and the tester
            // hashes the final delivered UTF-8 bytes independently.
            TSharedPtr<FJsonObject> Root;
            auto Reader=TJsonReaderFactory<TCHAR>::Create(Packet);
            FString Out;
            if(FJsonSerializer::Deserialize(Reader,Root)&&Root.IsValid())
            {
                Root->SetBoolField(TEXT("control_hooks_detached"),true);
                Root->SetBoolField(TEXT("one_shot_controller"),true);
                auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
                if(!FJsonSerializer::Serialize(Root,Writer)||FTCHARToUTF8(*Out).Length()>4*1024*1024)Out.Reset();
            }
            Packet.Reset();
            if(!Out.IsEmpty()){bDelivered=true;return Out;}
            return Status(TEXT("CLOSED_PACKET_SERIALIZATION_FAILED"),true);
        }
        return Status(bDelivered?TEXT("PACKET_ALREADY_TAKEN"):TEXT("CLOSED_WITHOUT_PACKET"),true);
    }
    FString Abort(const FString& R,const FString& N) override
    {
        if(!Matches(R,N)||bDelivered||bExplicitAbort)return ControlStatus(TEXT("ABORT_DENIED"),false);
        bExplicitAbort=true;bEnding=true;Packet.Reset();
        if(Owner&&!bClosed)Owner->AbortGT();
        return Poll(R,N);
    }
    bool ShutdownGT() override
    {
        if(!IsInGameThread())return false;
        // Late module shutdown may follow UObject/physics shutdown: do not
        // dereference the world, wait, force a tick or claim missing closure.
        const bool Closed=!Owner||bClosed;
        if(!Closed&&Owner)Owner->AbortGT(); // atomic invalidation, no UObject access
        const bool Hooks=RemoveControlHooksGT();
        return Closed&&Hooks;
    }
};
TSharedRef<IClockControl,ESPMode::ThreadSafe> MakeClockControl()
{
    return MakeShared<FClockControl,ESPMode::ThreadSafe>();
}
}
