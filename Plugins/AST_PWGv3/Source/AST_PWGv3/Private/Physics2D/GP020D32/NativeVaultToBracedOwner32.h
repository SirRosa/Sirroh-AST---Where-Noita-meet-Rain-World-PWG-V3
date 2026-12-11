#pragma once
#include "NativeVaultToBraced32.h"
#include "NativeVaultOwner32.h"

// CP646: exact terrain-backed type5 admission and shared forward/replay step.
// No runtime ingress registration, no new clock or writer.
namespace d32::vaultbraced {
namespace F=pwg::field::traversal32;
namespace J=d32::terrain::j3;
namespace W=J::traversalwire;
struct Exact5 {
    Binding5 geometry;
    std::array<T::Ref,2> refs; // rear, source
    Key support;
};
inline bool Selection5(const Definition5& d,const T::FNativeAstAirSelection& s){
    auto* a=d.warp.active.asset.Get();
    return IsValid(a)&&s.Montage.Get()==a&&s.ParkourType==5&&s.InState==4&&s.OutState==3&&s.ClimbStyle==1&&
        s.Section==1&&J::vault5StartPosition(s.StartTime)&&s.Rate==1.&&
        d.warp.active.windows.Num()==2&&s.StartTime<d.warp.active.windows[0].end&&
        a->GetSectionIndexFromPosition(float(s.StartTime))==0;
}
inline T::FNativeAstAirSelection Received5(const Definition5& d,const J::TerrainActionDependency& offer){
    T::FNativeAstAirSelection s;
    if(!offer.initial)return s;
    s.Montage=d.warp.active.asset;s.ParkourType=5;s.InState=4;s.OutState=3;s.ClimbStyle=1;
    s.Section=offer.initial->section;s.StartTime=offer.initial->position;s.Rate=offer.initial->rate;return s;
}
template<class Binding>
std::optional<Exact5> Resolve5(const Definition5& d,const J::TerrainActionDependency& offer,
    const T::BoundFieldTraversal& frame,const topology::Seed& seed,const T::CapsuleProfile& cap,Binding&& binding){
    const auto& a=d.action;
    if(!J::vault5DependencyShape(offer)||offer.scope!=frame.view().scope||offer.profile!=frame.view().profile||
       offer.definition!=a.id||offer.definitionRevision!=a.revision||offer.assetRevision!=a.assetRevision||
       !Selection5(d,Received5(d,offer)))return {};
    Exact5 out;std::array<T::Vec2,2> points{};
    for(unsigned i=0;i<2;++i){
        const auto& t=*offer.targets[i?3:0];const auto ref=frame.localRef(t);const auto e=frame.resolve(t);
        const auto support=F::seedFieldSupport(frame,t,seed,binding);
        if(!ref||!support||T::vaultOutwardSide(t)!=(i?-d.side:d.side)||e.status!=T::Availability::Valid||
           !T::sameView(e.tick,e.receipt,frame.view())||!e.anchor.valid()||e.anchor.nx!=0.||
           e.anchor.nz!=1.||e.anchor.vx!=0.||e.anchor.vz!=0.)return {};
        if(i&&out.support!=*support)return {};
        out.support=*support;out.refs[i]=*ref;points[i]={e.anchor.x,e.anchor.z};
    }
    out.geometry={points[1],points[0]};
    return geometry5(d,out.geometry,cap)?std::optional<Exact5>(out):std::nullopt;
}
inline std::optional<J::TerrainActionDependency> Draft5(const Definition5& d,const T::FNativeAstAirSelection& selected,
    const T::BoundFieldTraversal& frame,const T::TerrainTargetDescriptor& source,uint64 sequence,uint64 start,uint64 expires){
    if(!Selection5(d,selected)||T::vaultOutwardSide(source)!=-d.side||!sequence||start<=frame.view().tick)return {};
    auto ref=frame.localRef(source);if(!ref)return {};
    ref->parameter=source.parameter==0?1.:0.;const auto rear=frame.describe(*ref);if(!rear)return {};
    const auto& a=d.action;J::TerrainActionDependency offer;
    offer.scope=frame.view().scope;offer.sequence=sequence;offer.start=start;offer.expires=expires;
    offer.definition=a.id;offer.definitionRevision=a.revision;offer.asset=a.asset;offer.assetRevision=a.assetRevision;offer.profile=a.profile;
    offer.initial=J::TerrainStartClip{selected.Section,selected.StartTime,selected.Rate};offer.targets[0]=*rear;offer.targets[3]=source;
    return W::encode(offer)?std::optional<J::TerrainActionDependency>(offer):std::nullopt;
}
struct Proof5 {wire::ActionDependency bound;Exact5 exact;};
template<class Binding>
std::optional<Proof5> Prove5(const Definition5& d,const J::TerrainActionDependency& offer,
    const J::GeometryClosure& closure,const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
    const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,
    vaultowner::VaultInventoryAdmission admission={}){
    if(!field.field||closure.bound()!=field.field->lease()||!contact.support.id||contact.support.epoch!=pawn.epoch||
       !binding(contact.support)||contact.nz<.9f||contact.pointVelocity.x!=0.||contact.pointVelocity.z!=0.)return {};
    const auto& f=*field.field;const auto exact=Resolve5(d,offer,f,seed,cap,binding);
    const auto frame=vaultowner::Inventory11(field,seed,pawn,contact,coverage,binding,admission);
    if(!exact||!frame||contact.support==exact->support)return {};
    const auto support=std::find_if(seed.segments.begin(),seed.segments.end(),[&](const auto& s){return s.key==contact.support;});
    if(support==seed.segments.end()||!support->oneSided||support->a.z!=support->b.z||support->a.x<=support->b.x||
       std::abs(contact.point.z-support->a.z)>.05||contact.point.x<support->b.x-.05||contact.point.x>support->a.x+.05||
       std::hypot(frame->pose.v.x,frame->pose.v.z)>1.)return {};
    const auto& b=exact->geometry;const auto center=field.capsuleCenter;
    const auto m=T::measureGroundObstacle(f,*offer.targets[3],center,cap);
    const double reach=-d.side*(center.x-b.source.x);
    if(m.status!=T::Availability::Valid||!sameVec(m.front,b.source)||!sameVec(m.back,b.rear)||
       std::abs(m.heightCm-90.)>.05||reach<49.99||reach>75.01||std::abs(center.z-support->a.z-cap.halfHeightCm)>.05)return {};
    const auto back=T::sweepGroundSphere(f,{b.source.x+d.side*150.,b.source.z},b.source,35.);
    if(back.status!=T::Availability::Valid||!back.hit||back.time<=0.||!sameVec(back.impact,b.rear))return {};
    const T::Vec2 goal=b.rear+d.action.gripOffsets[1];
    // No floor is used as terminal support. The exact corridor is certified
    // against the same immutable field and full frozen inventory.
    const std::array<T::Vec2,4> path{center,{center.x,b.source.z+cap.halfHeightCm+8.},
        {goal.x,b.source.z+cap.halfHeightCm+8.},goal};
    for(unsigned i=0;i+1<path.size();++i)
        if(!vaultowner::Clear11(*frame,cap,path[i],path[i+1],f.view())||
           T::sweepCapsulePath(f.view(),cap,{{path[i],0},{path[i+1],0}},f.geometry(),1).evidence.status!=T::Availability::Valid)return {};
    const auto bound=J::bindTerrainAction(offer,d.action,Required,Grips,closure);
    if(!bound||!sameRef(bound->plan.targets[0],exact->refs[0])||!sameRef(bound->plan.targets[3],exact->refs[1]))return {};
    return Proof5{*bound,*exact};
}
struct Prepared5 {T::ActionStep step;Key support;T::Vec2 point;};
template<class Binding>
std::optional<Prepared5> Step5(const Definition5& d,const J::TerrainActionDependency& offer,
    const J::GeometryClosure& closure,const F::FieldFrame& current,const topology::Seed& seed,Key pawn,
    const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,
    const T::ActionState* old,Binding&& binding,vaultowner::VaultInventoryAdmission admission={}){
    if(!current.field||closure.bound()!=current.field->lease())return {};
    const auto& now=current.field->view();
    if(now.tick==UINT64_MAX||now.tick+1<offer.start||now.tick+1>=offer.expires)return {};
    const auto frame=vaultowner::Inventory11(current,seed,pawn,contact,coverage,binding,admission);
    const auto exact=Resolve5(d,offer,*current.field,seed,cap,binding);
    if(!frame||!exact)return {};
    const auto next=current.field->nextSameLease(current.field->lease(),closure.bound(),now.tick+1);
    if(!next)return {};
    const auto& v=next->view();const auto center=current.capsuleCenter;
    auto clear=[&](T::Vec2 from,T::Vec2 to,const T::View& view){return vaultowner::Clear11(*frame,cap,from,to,view);};
    T::IndexedProvider provider(next->geometry().features(),[&](const T::Plan&,T::Phase,uint8_t,
        const std::array<T::Anchor,T::RoleCount>&,const T::View& view){
        const bool ok=clear(center,center,view)&&T::sweepCapsulePath(view,cap,{{center,0},{center,0}},next->geometry(),1).evidence.status==T::Availability::Valid;
        return T::Clearance{ok?T::Availability::Valid:T::Availability::Removed,view.tick,view.receipt};});
    T::ActionStep step;
    if(v.tick==offer.start){
        if(old&&old->ticket.active)return {};
        const auto proof=Prove5(d,offer,closure,current,seed,pawn,contact,cap,coverage,binding,admission);
        if(!proof)return {};
        T::ClipSample clip;
        if(!T::MakeAcceptedAstAirClip(Received5(d,offer),d.action,d.warp.active.asset.Get(),proof->bound.plan,v,clip))return {};
        step=T::beginAction(proof->bound.plan,d.action,clip,v,provider);
    }else{
        if(!old||!old->ticket.active||old->ticket.lastTick!=now.tick||
           old->ticket.plan.sequence!=offer.sequence||old->ticket.plan.startTick!=offer.start||old->ticket.plan.expiresTick!=offer.expires||
           !sameRef(old->ticket.plan.targets[0],exact->refs[0])||!sameRef(old->ticket.plan.targets[3],exact->refs[1]))return {};
        step=Continue5(d,exact->geometry,*old,frame->pose,v,provider,next->geometry(),cap,clear);
    }
    if(step.status==T::ActionStatus::Ended&&step.decision.outcome==T::Outcome::Abort)return Prepared5{step,{},{}};
    if(step.status!=T::ActionStatus::Ready||step.recover||step.drive.status!=T::DriveStatus::Ready)return {};
    const auto role=step.drive.command.supportRole;
    if(role!=T::Role::Front&&role!=T::Role::Support)return {};
    return Prepared5{step,exact->support,role==T::Role::Front?exact->geometry.rear:exact->geometry.source};
}
} // namespace d32::vaultbraced
