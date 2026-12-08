#pragma once
#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Traversal/GroundObstacleMeasure.h"

namespace d32::catchmotor {
// Scoped vertical Hop target evidence on the actual frozen terrain lease.
// Original LedgeMovement/Hop Check uses +90 cm, grid 7x7 at 16 cm,
// inward sphere sweeps +25..+85 cm radius 8. X/Z collapses the Y columns.
// Far reach preview shares the exact geometric evidence, but remains separate from motor admission.
inline bool VerticalHopTarget32(const pwg::traversal::BoundFieldTraversal& Field,
    const pwg::traversal::TerrainTargetDescriptor& Source,const pwg::traversal::TerrainTargetDescriptor& Target,
    const pwg::traversal::CapsuleProfile& Capsule,int Side,pwg::traversal::Vec2 Center,int DestinationStyle=-1,bool Down=false,bool Far=false){
    namespace T=pwg::traversal;
    if((Side!=-1&&Side!=1)||!Center.finite()||Source.activation!=Target.activation)return false;
    const auto S=Field.localRef(Source),D=Field.localRef(Target);
    const auto A=Field.resolve(Source),B=Field.resolve(Target);
    if(!S||!D||d32::sameRef(*S,*D)||A.status!=T::Availability::Valid||B.status!=T::Availability::Valid)return false;
    const double Rise=(B.anchor.z-A.anchor.z)*(Down?-1.:1.);
    if(std::abs(B.anchor.x-A.anchor.x)>.01||(Far?(Rise<=110.||Rise>146.):(Rise<34.||Rise>110.))||
       A.anchor.nz<.99||B.anchor.nz<.99)return false;
    // Both must be actual convex endpoints on the same facing side, not
    // an arbitrary top run parameter. The current native braced foot probe
    // must resolve solid on the admitted terrain for the target.
    auto Corner=[&](const T::TerrainTargetDescriptor& X){
        const auto& R=X.run;
        if(R.direction!=2||R.a.z!=R.b.z||R.a.x<=R.b.x)return false;
        return Side>0?(X.parameter==0&&R.ghostBefore.x==R.a.x&&R.ghostBefore.z<R.a.z):
            (X.parameter==T::ParameterOne&&R.ghostAfter.x==R.b.x&&R.ghostAfter.z<R.b.z);
    };
    const auto Interior=Field.geometry().interior({B.anchor.x-Side,B.anchor.z-Capsule.halfHeightCm},Field.view());
    if(!Corner(Source)||!Corner(Target)||Interior==T::Interior::Unknown||
       (DestinationStyle!=-1&&DestinationStyle!=int(Interior==T::Interior::Air)))return false;
    // Exact 2D adaptation of the authored gap capsule (35,88), on the
    // outward side; no legacy Chaos trace or guessed spline.
    const T::CapsuleProfile Gap{Capsule.revision,35,88,Capsule.contactToleranceCm};
    const T::Vec2 GapCenter{B.anchor.x+Side*55.,B.anchor.z-75.};
    if(T::sweepCapsulePath(Field.view(),Gap,{{GapCenter,0},{GapCenter,0}},Field.geometry(),1).evidence.status!=T::Availability::Valid)return false;
    bool Witness=false;
    for(int I=-3;I<=3;++I){
        const double Z=A.anchor.z+(Down?-90.:90.)+16.*I;
        const auto Hit=T::sweepGroundSphere(Field,{Center.x-Side*25.,Z},{Center.x-Side*85.,Z},8.);
        if(Hit.status!=T::Availability::Valid)return false;
        if(Hit.hit&&Hit.time>0&&std::hypot(Hit.impact.x-B.anchor.x,Hit.impact.z-B.anchor.z)<=8.)Witness=true;
    }
    return Witness;
}
}
