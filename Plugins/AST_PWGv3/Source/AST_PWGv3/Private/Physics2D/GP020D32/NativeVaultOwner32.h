#pragma once
#include "NativeVaultMotor32.h"
#include "WorldField/Traversal/NativeVaultDependency32.h"
#include "WorldField/Traversal/NativeMovingTraversal32.h"

// CP132: common exact-frame Vault11 owner adapter, intentionally not
// registered until authority, RPC acknowledgement, AP and presentation
// all consume it. No clock, RPC, mutable history or physics writer here.
namespace d32::vaultowner {
namespace T=pwg::traversal;
namespace F=pwg::field::traversal32;
namespace V11=F::vault11;
namespace J=d32::terrain::j3;
namespace W=J::traversalwire;

struct Definition11 {
    T::FNativeAstAirCandidate candidate;
    T::vault11::Profile warp;
    W::Definition trusted;
    int side=0;
};
inline std::optional<Definition11> Capture11(const T::FNativeAstAirCandidate& candidate,
        USkeletalMeshComponent* mesh,int side,double radius,double half,double mass){
    Definition11 out;out.candidate=candidate;out.side=side;
    if(!T::vault11::capture(candidate.Montage.Get(),mesh,out.warp)||
       !T::vault11::buildDefinition(candidate,out.warp,side,radius,half,mass,out.trusted.action))return {};
    out.trusted.required.fill(V11::Roles);
    return out;
}
// Authority only passes a real result from the original selector. The
// AP can reconstruct the immutable result from an authenticated offer,
// not rerun PoseSearch on its current animation during replay.
inline bool Selection11(const Definition11& def,const T::FNativeAstAirSelection& selection){
    auto* asset=def.warp.asset.Get();
    return IsValid(asset)&&selection.Montage.Get()==asset&&def.candidate.Montage.Get()==asset&&
        selection.ParkourType==11&&selection.InState==def.candidate.InState&&
        selection.OutState==def.candidate.OutState&&selection.ClimbStyle==def.candidate.ClimbStyle&&
        selection.Section==1&&selection.StartTime==0.&&selection.Rate==1.&&
        asset->GetSectionIndexFromPosition(0.f)==0;
}
inline T::FNativeAstAirSelection ReceivedSelection11(const Definition11& def,const J::TerrainActionDependency& offer){
    T::FNativeAstAirSelection s;
    if(!offer.initial)return s;
    s.Montage=def.candidate.Montage;s.ParkourType=def.candidate.ParkourType;
    s.InState=def.candidate.InState;s.OutState=def.candidate.OutState;s.ClimbStyle=def.candidate.ClimbStyle;
    s.Section=offer.initial->section;s.StartTime=offer.initial->position;s.Rate=offer.initial->rate;
    return s;
}
struct Exact11 {
    vaultmotor::Binding11 geometry;
    std::array<T::Ref,3> refs;
    Key floor;
    T::Vec2 floorPoint;
};
// Resolve all targets against the same current or historical lease. In
// particular never supply the front ledge as the native supported drive.
template<class Binding>
std::optional<Exact11> Resolve11(const Definition11& def,const J::TerrainActionDependency& offer,
        const T::BoundFieldTraversal& frame,const topology::Seed& seed,const T::CapsuleProfile& cap,Binding&& binding){
    const auto& a=def.trusted.action;
    if(!J::vault11DependencyShape(offer)||!V11::definition(def.trusted,def.side,cap)||
       offer.scope!=frame.view().scope||offer.profile!=frame.view().profile||
       offer.definition!=a.id||offer.definitionRevision!=a.revision||offer.assetRevision!=a.assetRevision||
       !Selection11(def,ReceivedSelection11(def,offer)))return {};
    Exact11 out;out.geometry.side=def.side;
    std::array<T::Anchor,3> anchors;std::array<Key,3> supports;
    for(unsigned i=0;i<3;++i){
        const auto& target=*offer.targets[i];const auto ref=frame.localRef(target);
        const auto ev=frame.resolve(target);
        const auto support=F::seedFieldSupport(frame,target,seed,binding);
        if(!ref||!support||ev.status!=T::Availability::Valid||
           !T::sameView(ev.tick,ev.receipt,frame.view())||!ev.anchor.valid()||
           ev.anchor.nx!=0.||ev.anchor.nz!=1.||ev.anchor.vx!=0.||ev.anchor.vz!=0.)return {};
        anchors[i]=ev.anchor;out.refs[i]=*ref;supports[i]=*support;
    }
    const auto& front=anchors[0];const auto& back=anchors[1];const auto& floor=anchors[2];
    double travel=0.;
    if(supports[0]!=supports[1]||supports[0]==supports[2]||
       front.z!=back.z||front.z-floor.z!=90.||def.side*(front.x-back.x)!=50.||
       !T::vault11::terminalTravel(def.warp,def.side,travel)||
       std::abs(floor.x-(back.x-def.side*travel))>1.e-5)return {};
    out.geometry.front={front.x,front.z};out.geometry.back={back.x,back.z};
    out.floorPoint={floor.x,floor.z};
    out.geometry.landing={floor.x,floor.z+cap.halfHeightCm+2.*cap.contactToleranceCm};
    out.floor=supports[2];return out;
}
struct Frame11 {
    F::NativeMovingFrame inventory;
    Pose pose;
    ContactView ground;
};
// Reuse the same admitted terrain-only two-capsule inventory contract
// as Catch. No dynamic POI or third body is silently ignored.
template<class Binding>
std::optional<Frame11> Inventory11(const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& ground,T::FeatureCoverage coverage,Binding&& binding){
    if(!field.field||seed.bodies.size()!=2||seed.members.size()!=2||!seed.joints.empty()||!seed.groups.empty())return {};
    for(const auto& body:seed.bodies){
        if(body.shape!=topology::Shape::Capsule||body.noContacts||
           std::count_if(seed.members.begin(),seed.members.end(),[&](const auto& m){return m.capsule==body.key&&!m.rig;})!=1)return {};
    }
    const auto own=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& body){return body.key==pawn;});
    if(own==seed.bodies.end()||own->pose.p.x!=field.capsuleCenter.x||own->pose.p.z!=field.capsuleCenter.z)return {};
    auto inv=F::movingFrame(field,seed,pawn,coverage,{},true,binding);
    if(!inv||inv->obstacles.size()!=1)return {};
    return Frame11{std::move(*inv),own->pose,ground};
}
inline bool Clear11(const Frame11& frame,const T::CapsuleProfile& cap,T::Vec2 from,T::Vec2 to,const T::View& view){
    const auto& now=frame.inventory.view;
    return view.coherent&&now.coherent&&view.scope==now.scope&&view.profile==now.profile&&view.receipt==now.receipt&&
        (view.tick==now.tick||(now.tick!=UINT64_MAX&&view.tick==now.tick+1))&&
        frame.inventory.sweepFrozenCapsulePair(cap,from,to)==T::Availability::Valid;
}
struct Proof11 {
    wire::ActionDependency bound;
    Exact11 exact;
    unsigned intervals=0,holds=0;
};
// Shared admission/ACK and actual start (tick=start-1) proof. Validate
// real source contact against the exact admitted segment inventory,
// reconstruct canonical bytes, then run bounded frozen geometry witness.
template<class Binding>
std::optional<Proof11> Prove11(const Definition11& def,const J::TerrainActionDependency& offer,
        const J::GeometryClosure& closure,const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding){
    if(!field.field||!contact.support.id||contact.support.epoch!=pawn.epoch||!binding(contact.support)||
       contact.pointVelocity.x!=0.||contact.pointVelocity.z!=0.)return {};
    const auto frame=Inventory11(field,seed,pawn,contact,coverage,binding);
    if(!frame)return {};
    const auto support=std::find_if(seed.segments.begin(),seed.segments.end(),[&](const auto& s){return s.key==contact.support;});
    if(support==seed.segments.end()||!support->oneSided||support->a.z!=support->b.z||
       support->a.x<=support->b.x||std::abs(contact.point.z-support->a.z)>.05||
       contact.point.x<std::min(support->a.x,support->b.x)-.05||
       contact.point.x>std::max(support->a.x,support->b.x)+.05)return {};
    double travel=0.;
    if(!T::vault11::terminalTravel(def.warp,def.side,travel))return {};
    const auto bound=V11::verify(offer,closure,*field.field,field.capsuleCenter,cap,
        T::vault11::landingTravel(def.warp),travel,def.trusted);
    const auto exact=Resolve11(def,offer,*field.field,seed,cap,binding);
    if(!bound||!exact)return {};
    Proof11 proof{*bound,*exact};
    for(unsigned i=0;i<3;++i)if(!sameRef(proof.bound.plan.targets[i],proof.exact.refs[i]))return {};
    auto clear=[&](T::Vec2 from,T::Vec2 to,const T::View& v){return Clear11(*frame,cap,from,to,v);};
    if(!vaultmotor::RootWitness11(def.warp,proof.exact.geometry,frame->pose,contact,contact.support,
        offer.initial->position,field.field->view(),field.field->geometry(),cap,clear,proof.intervals,proof.holds))return {};
    return proof;
}
// Build only an offered value. A real request must independently pass
// all original CheckParkour trace/selection checks before this seam.
template<class Binding>
std::optional<J::TerrainActionDependency> Offer11(const Definition11& def,const T::FNativeAstAirSelection& selected,
        const T::TerrainTargetDescriptor& front,uint64_t sequence,uint64_t start,uint64_t expires,
        const J::GeometryClosure& closure,const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding){
    if(!field.field||!Selection11(def,selected))return {};
    double travel=0.;
    if(!T::vault11::terminalTravel(def.warp,def.side,travel))return {};
    auto offer=V11::dependency(*field.field,front,field.capsuleCenter,cap,
        T::vault11::landingTravel(def.warp),travel,def.trusted,sequence,start,expires);
    return offer&&Prove11(def,*offer,closure,field,seed,pawn,contact,cap,coverage,binding)?offer:std::nullopt;
}
} // namespace d32::vaultowner
