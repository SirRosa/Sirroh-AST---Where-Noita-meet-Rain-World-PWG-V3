#pragma once
// Source review candidate only, not included in CLOCKRIG R02, not registered.
// Call only from the same existing observer, after fresh exact PT body
// incarnation checks. Never expose a separate solver or clock.
#include "PBDRigidsSolver.h"
#include "Chaos/PBDRigidsEvolutionGBF.h"
#include "Chaos/PBDCollisionConstraints.h"
#include "Chaos/Collision/PBDCollisionConstraint.h"
#include "ForceContactSummary.h"

namespace GP020NativeForceContact
{
namespace FC=gp020::force_contact;
template<class V> FC::Vec Vec(const V& X)
{return {double(X.X),double(X.Y),double(X.Z)};}

inline FC::IntegrationInput ReadIntegrationPT(
    const Chaos::FPBDRigidParticleHandle& Body,uint64 Token,int32 Frame,FC::Phase Phase)
{
    FC::IntegrationInput Out;
    if(!Token||Frame<0||Body.Disabled()||Body.ObjectState()!=Chaos::EObjectStateType::Dynamic||
       (Phase!=FC::Phase::PreIntegrate&&Phase!=FC::Phase::PostIntegrate))return Out;
    Out.phase=Phase;Out.token=Token;Out.frame=Frame;
    Out.v=Vec(Body.GetV());Out.w=Vec(Body.GetW());
    // Saved values are only meaningful after the actual integration worker
    // has completed; pre-integrate saved fields can be from a prior step.
    if(Phase==FC::Phase::PostIntegrate)
    {
        Out.savedV=Vec(Body.GetPreV());Out.savedW=Vec(Body.GetPreW());
    }
    Out.acceleration=Vec(Body.Acceleration());Out.angularAcceleration=Vec(Body.AngularAcceleration());
    Out.linearImpulseVelocity=Vec(Body.LinearImpulseVelocity());Out.angularImpulseVelocity=Vec(Body.AngularImpulseVelocity());
    Out.linearDrag=Body.LinearEtherDrag();Out.angularDrag=Body.AngularEtherDrag();
    Out.maxLinearSpeedSq=Body.MaxLinearSpeedSq();Out.maxAngularSpeedSq=Body.MaxAngularSpeedSq();
    Out.gravity=Body.GravityEnabled();Out.gyro=Body.GyroscopicTorqueEnabled();
    Out.valid=FC::finite(Out.v)&&FC::finite(Out.w)&&FC::finite(Out.savedV)&&FC::finite(Out.savedW)&&
        FC::finite(Out.acceleration)&&FC::finite(Out.angularAcceleration)&&FC::finite(Out.linearImpulseVelocity)&&
        FC::finite(Out.angularImpulseVelocity)&&std::isfinite(Out.linearDrag)&&std::isfinite(Out.angularDrag)&&
        std::isfinite(Out.maxLinearSpeedSq)&&std::isfinite(Out.maxAngularSpeedSq);
    return Out;
}

// Native source: collision detection and CCD occur before PreSolve; the
// PostSolve callback occurs after island solve and CCD projection but before
// sleep/clustering/position publication. Never use these views in collision
// detection, before current solver phase, or on GT. No retained pointers.
template<class View> void ScanList(const View& Rows,
    const Chaos::FGeometryParticleHandle* Rod,const Chaos::FGeometryParticleHandle* Payload,
    FC::ListSummary& Out)
{
    Out.begin(unsigned(Rows.Num()));
    if(Out.overflow)return;
    auto Role=[&](const Chaos::FGeometryParticleHandle* P)
    {
        if(!P)return FC::Role::Unknown;
        if(P==Rod)return FC::Role::Rod;
        if(P==Payload)return FC::Role::Payload;
        return FC::Role::Foreign;
    };
    for(const auto* C:Rows)
    {
        if(!C){Out.nullSlot();continue;}
        FC::Pair P;
        const auto* A=C->GetParticle0();const auto* B=C->GetParticle1();
        P.a=Role(A);P.b=Role(B);P.distinct=A&&B&&A!=B;
        P.shapesPresent=C->GetShape(0)&&C->GetShape(1);
        P.enabled=C->IsEnabled();P.ccd=C->GetCCDEnabled();
        P.points=unsigned(C->NumManifoldPoints());
        if(P.points<=FC::ListSummary::maxPoints)
            for(unsigned I=0;I<P.points;++I)if(C->IsManifoldPointActive(int32(I)))++P.activePoints;
        P.accumulatedRaw=Vec(C->AccumulatedImpulse);
        Out.add(P);
    }
}
inline FC::PostSolveSnapshot ReadPostSolvePT(Chaos::FPBDRigidsSolver& Solver,
    const Chaos::FPBDRigidParticleHandle* Rod,const Chaos::FPBDRigidParticleHandle* Payload)
{
    FC::PostSolveSnapshot Out;
    // The existing native pin resolver is responsible for current identity,
    // lifetime and solver-table validation immediately before this call.
    if(!Rod||!Payload||Rod==Payload||Rod->Disabled()||Payload->Disabled()||
       Rod->ObjectState()!=Chaos::EObjectStateType::Dynamic||Payload->ObjectState()!=Chaos::EObjectStateType::Dynamic||
       static_cast<const Chaos::FPhysicsSolverBase&>(Solver).IsResimming()||!Solver.GetEvolution())return Out;
    // This local helper cannot attest original BI/incarnation identity by
    // itself. Leave originalPinsVerified false; the existing exact pin
    // resolver must supply that evidence when integrated at the call site.
    Out.frame=Solver.GetCurrentFrame();
    auto& Alloc=Solver.GetEvolution()->GetCollisionConstraints().GetConstraintAllocator();
    Out.allocatorEpoch=Alloc.GetCurrentEpoch();
    ScanList(Alloc.GetConstraints(),Rod,Payload,Out.ordinary);
    ScanList(Alloc.GetCCDConstraints(),Rod,Payload,Out.ccd);
    return Out;
}
}
