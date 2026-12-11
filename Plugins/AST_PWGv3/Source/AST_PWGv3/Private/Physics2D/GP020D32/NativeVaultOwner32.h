#pragma once
#include "NativeVaultMotor32.h"
#include "WorldField/Traversal/NativeVaultDependency32.h"
#include "WorldField/Traversal/NativeObjectInventory32.h"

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
    double warpTravel=0,terminalTravel=0;
};
template<unsigned Type=11>
inline std::optional<Definition11> Capture11(const T::FNativeAstAirCandidate& candidate,
        USkeletalMeshComponent* mesh,int side,double radius,double half,double mass){
    Definition11 out;out.candidate=candidate;out.side=side;
    if(!(Type==6?T::vault11::capture6(candidate.Montage.Get(),mesh,out.warp):T::vault11::capture(candidate.Montage.Get(),mesh,out.warp))||
       !T::vault11::buildDefinition<Type>(candidate,out.warp,side,radius,half,mass,out.trusted.action))return {};
    out.trusted.required.fill(V11::Roles);
    out.warpTravel=T::vault11::landingTravel(out.warp);
    if(!(Type==6?T::vault11::terminalTravel6(out.warp,side,out.terminalTravel):T::vault11::terminalTravel(out.warp,side,out.terminalTravel)))return {};
    return out;
}
// Authority only passes a real result from the original selector. The
// AP can reconstruct the immutable result from an authenticated offer,
// not rerun PoseSearch on its current animation during replay.
template<unsigned Type=11>
inline bool Selection11(const Definition11& def,const T::FNativeAstAirSelection& selection){
    auto* asset=def.warp.asset.Get();
    return IsValid(asset)&&selection.Montage.Get()==asset&&def.candidate.Montage.Get()==asset&&
        selection.ParkourType==Type&&def.candidate.ParkourType==Type&&selection.InState==def.candidate.InState&&
        selection.OutState==def.candidate.OutState&&selection.ClimbStyle==def.candidate.ClimbStyle&&
        selection.Section==1&&J::vault11StartPosition(selection.StartTime)&&selection.Rate==1.&&
        selection.StartTime<def.warp.windows[0].begin&&asset->GetSectionIndexFromPosition(float(selection.StartTime))==0;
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
template<unsigned Type=11,class Binding>
std::optional<Exact11> Resolve11(const Definition11& def,const J::TerrainActionDependency& offer,
        const T::BoundFieldTraversal& frame,const topology::Seed& seed,const T::CapsuleProfile& cap,Binding&& binding){
    const auto& a=def.trusted.action;
    if(!J::vault11DependencyShape<Type>(offer)||!V11::definition<Type>(def.trusted,def.side,cap)||
       offer.scope!=frame.view().scope||offer.profile!=frame.view().profile||
       offer.definition!=a.id||offer.definitionRevision!=a.revision||offer.assetRevision!=a.assetRevision||
       !Selection11<Type>(def,ReceivedSelection11(def,offer)))return {};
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
    if(supports[0]!=supports[1]||supports[0]==supports[2]||
       front.z!=back.z||front.z-floor.z!=90.||def.side*(front.x-back.x)!=(Type==6?20.:50.)||
       !std::isfinite(def.terminalTravel)||def.terminalTravel<=def.warpTravel||
       std::abs(floor.x-(back.x-def.side*def.terminalTravel))>1.e-5)return {};
    out.geometry.front={front.x,front.z};out.geometry.back={back.x,back.z};
    out.floorPoint={floor.x,floor.z};
    out.geometry.landing={floor.x,floor.z+cap.halfHeightCm+2.*cap.contactToleranceCm};
    out.floor=supports[2];return out;
}
struct Frame11 {
    F::NativeMovingFrame inventory;
    Pose pose;
    ContactView ground;
    bool nativeObjects=false;
};
// NP9 preserves the exact two-capsule contract. NP10 must prove every
// independently admitted object on this frame, including non-targetable
// physical obstacles. This context is local, never constructed from bytes.
struct VaultInventoryAdmission {
    const J::ObjectAdmission* objects=nullptr;
    const J::Roster* roster=nullptr;
};
template<class Binding>
std::optional<Frame11> Inventory11(const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& ground,T::FeatureCoverage coverage,Binding&& binding,VaultInventoryAdmission admission={}){
    if(!field.field||seed.members.size()!=2||!seed.joints.empty()||!seed.groups.empty()||
       bool(admission.objects)!=bool(admission.roster))return {};
    std::vector<F::MovingTargetBinding> targets;
    if(admission.objects){
        const wire::Packet historical{F::stampOf(field.field->lease()),seed,{}};
        if(!admission.objects->descriptor(historical,*admission.roster,seed.ownPlayer))return {};
        const auto admitted=F::nativeObjectInventory(seed,*admission.objects);
        if(!admitted)return {};
        targets=*admitted;
    }else{
        if(seed.bodies.size()!=2||!seed.objectOwners.empty())return {};
        for(const auto& body:seed.bodies){
            if(body.shape!=topology::Shape::Capsule||body.noContacts||
               std::count_if(seed.members.begin(),seed.members.end(),[&](const auto& m){return m.capsule==body.key&&!m.rig;})!=1)return {};
        }
    }
    const auto own=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& body){return body.key==pawn;});
    if(own==seed.bodies.end()||own->pose.p.x!=field.capsuleCenter.x||own->pose.p.z!=field.capsuleCenter.z)return {};
    auto inv=F::movingFrame(field,seed,pawn,coverage,targets,true,binding);
    if(!inv||inv->obstacles.size()!=seed.bodies.size()-1)return {};
    return Frame11{std::move(*inv),own->pose,ground,bool(admission.objects)};
}
// Original CheckParkour front capsule trace (+50 Z, radius35,
// half120) against the full canonical contour and actual other capsule.
// Require the unique first hit to be the selected convex wall/top;
// do not substitute the unrelated straight-to-hang query.
struct GroundProbe11 {
    T::TerrainTargetDescriptor front;
    T::VaultLandingMeasure measured;
    uint8_t style=0;
};
// ObserveActualGait is a read-only harness witness, never a motor proof.
template<unsigned Type=11,bool ObserveActualGait=false>
inline std::optional<GroundProbe11> Probe11(const T::BoundFieldTraversal& frame,const Frame11& inv,
        const T::CapsuleProfile& cap,int side){
    static_assert(!ObserveActualGait||Type==9||Type==14||Type==15);
    const T::Vec2 center{inv.pose.p.x,inv.pose.p.z};
    constexpr bool Walk=Type==7||Type==8||Type==12||Type==13;
    constexpr bool ThinRun=Type==9||Type==10;
    constexpr bool Moving=Walk||ThinRun||Type==14||Type==15;
    constexpr double SpeedA=Walk||ObserveActualGait?165.:ThinRun?300.:150.,SpeedB=Walk?165.:ObserveActualGait?375.:300.;
    // CP508 original selector actually chose type15 at the same measured gait.
    // The precise type15 clip, lead corridor and physical proof remain separate gates.
    // CP833/837 confirm original thin type10/type9 chooser at authored 375 gait.
    // Selected asset, exact pose grid, lead and swept path remain separately proved.
    const bool observed375=(Type==9||Type==10||Type==14||Type==15)&&std::abs(-side*inv.pose.v.x-375.)<5.;
    if((side!=-1&&side!=1)||!center.finite()||!cap.valid()||cap.revision!=frame.view().profile||
       !inv.ground.support.id||inv.ground.nz<.9f||
       (Moving?(std::abs(inv.pose.v.z)>1.||
           (std::abs(-side*inv.pose.v.x-SpeedA)>=5.&&std::abs(-side*inv.pose.v.x-SpeedB)>=5.&&!observed375)):
           std::hypot(inv.pose.v.x,inv.pose.v.z)>1.)||
       inv.inventory.obstacles.empty()||(!inv.nativeObjects&&inv.inventory.obstacles.size()!=1))return {};
    const auto& g=frame.geometry();const auto& v=frame.view();const auto& lease=frame.lease();
    const double reach=75.+225.*std::clamp(std::abs(double(inv.pose.v.x))/375.,0.,1.);
    const T::Vec2 from{center.x,center.z+50.},to{center.x-side*reach,center.z+50.};
    const T::Bounds2 envelope{{std::min(from.x,to.x)-35.,from.z-120.},{std::max(from.x,to.x)+35.,from.z+120.}};
    if(!lease||g.coverage(envelope,v)!=T::Availability::Valid||g.edges().size()>512)return {};
    // Horizontal sweep of the vertical capsule's exact stem; distance
    // to the edge's Z interval determines the horizontal contact radius.
    double first=reach+1.;
    auto hit=[&](const auto& e)->std::optional<double>{
        if(!e.a.finite()||!e.b.finite()||(e.a.x!=e.b.x&&e.a.z!=e.b.z))return {};
        const double lo=std::min(e.a.z,e.b.z),hi=std::max(e.a.z,e.b.z);
        const double z=std::max({0.,lo-(from.z+85.),(from.z-85.)-hi});
        if(z>35.)return {};
        const double dx=std::sqrt(std::max(0.,35.*35.-z*z));
        const double near=side*(from.x-(side>0?std::max(e.a.x,e.b.x):std::min(e.a.x,e.b.x)))-dx;
        const double far=side*(from.x-(side>0?std::min(e.a.x,e.b.x):std::max(e.a.x,e.b.x)))+dx;
        if(far<0.||near>reach)return {};
        return std::max(0.,near);
    };
    for(const auto& e:g.edges()){
        if(!e.a.finite()||!e.b.finite()||(e.a.x!=e.b.x&&e.a.z!=e.b.z))return {};
        if(const auto t=hit(e))first=std::min(first,*t);
    }
    if(first<=0.||first>reach)return {};
    std::optional<T::TerrainTargetDescriptor> front;T::Vec2 point{};size_t visited=0;
    for(size_t i=0;i<lease->source->owners.size();++i){
        const auto& o=lease->source->owners[i];const auto c=lease->finalRoot->derived(o.key);
        if(!c)return {};
        for(size_t k=0;k<c->runs.size();++k){
            if(++visited>512)return {};
            if(c->runs[k].direction!=2)continue;
            T::Ref ref{T::Source::Terrain,uint64_t(i+1),o.owner.revision,uint64_t(k+1),v.receipt,side>0?0.:1.};
            const auto d=frame.describe(ref);if(!d)return {};
            if(T::vaultOutwardSide(*d)!=side)continue;
            const auto e=frame.resolve(*d);
            if(e.status!=T::Availability::Valid)return {};
            const double x=side*(center.x-e.anchor.x);
            if(x<(Moving?70.:49.99)||x>(Walk?210.:Moving?((ObserveActualGait||observed375)?300.:235.):75.01)||std::abs(x-35.-first)>1.e-5||
               std::abs(e.anchor.z-from.z)>85.)continue;
            if(front)return {};
            front=*d;point={e.anchor.x,e.anchor.z};
        }
    }
    if(!front)return {};
    bool wall=false,top=false;
    for(const auto& e:g.edges())if(const auto t=hit(e);t&&std::abs(*t-first)<=1.e-5){
        const bool w=e.a.x==point.x&&e.b.x==point.x&&std::max(e.a.z,e.b.z)==point.z&&std::min(e.a.z,e.b.z)<point.z;
        const bool h=e.a.z==point.z&&e.b.z==point.z&&e.a.x>e.b.x&&(side>0?e.a.x==point.x:e.b.x==point.x);
        if(!w&&!h)return {};
        wall|=w;top|=h;
    }
    if(!wall||!top)return {};
    auto m=T::measureNativeVaultLanding(frame,*front,center,cap);
    if(m.status!=T::Availability::Valid||std::abs(m.wallHeightCm-90.)>.05||m.wallDepthCm!=((Type==6||Type==7||Type==8||ThinRun)?20.:50.)||(Type==5?!(m.vaultHeightCm>=200.):m.vaultHeightCm!=90.))return {};
    const T::Vec2 groundFrom{point.x+side*60.,point.z},groundTo{groundFrom.x,center.z-cap.halfHeightCm-20.};
    const T::Vec2 pathFrom{center.x+side*60.,center.z+50.};
    const auto ground=T::sweepGroundSphere(frame,groundFrom,groundTo,25.);
    const auto path=T::sweepGroundSphere(frame,pathFrom,point,15.);
    if(ground.status!=T::Availability::Valid||!ground.hit||ground.time<=0.||
       path.status!=T::Availability::Valid||!path.hit||path.time<=0.||
       std::hypot(path.impact.x-point.x,path.impact.z-point.z)>=25.)return {};
    // Complete actual two-capsule inventory for all original traces,
    // including the initial capsule sweep and the two vault spheres.
    auto clear=[&](T::Vec2 a,T::Vec2 b,double radius,double extra=0.){
        if(inv.nativeObjects){
            const T::CapsuleProfile trace{cap.revision,radius,radius+extra,cap.contactToleranceCm};
            return inv.inventory.sweepAtFrame(trace,a,b)==T::Availability::Valid;
        }
        const auto& o=inv.inventory.obstacles.front();
        const T::Vec2 oc{o.pose.p.x,o.pose.p.z};
        const double stem=double(o.half.z)-double(o.half.x);
        return oc.finite()&&std::isfinite(stem)&&stem>=0.&&
          T::detail::segmentDistance(a,b,{oc.x,oc.z-stem-extra},{oc.x,oc.z+stem+extra})>radius+o.half.x;
    };
    const T::Vec2 backFrom{point.x-side*150.,point.z},floorFrom{m.backPoint.x-side*55.,m.backPoint.z};
    if(!clear(from,to,35.,85.)||!clear(groundFrom,groundTo,25.)||!clear(pathFrom,point,15.)||
       !clear(backFrom,point,35.)||!clear(floorFrom,{floorFrom.x,floorFrom.z-250.},35.))return {};
    const auto interior=g.interior({point.x-side,point.z-cap.halfHeightCm},v);
    if(interior==T::Interior::Unknown)return {};
    return GroundProbe11{*front,std::move(m),uint8_t(interior==T::Interior::Air)};
}
inline bool Clear11(const Frame11& frame,const T::CapsuleProfile& cap,T::Vec2 from,T::Vec2 to,const T::View& view){
    const auto& now=frame.inventory.view;
    return view.coherent&&now.coherent&&view.scope==now.scope&&view.profile==now.profile&&view.receipt==now.receipt&&
        (view.tick==now.tick||(now.tick!=UINT64_MAX&&view.tick==now.tick+1))&&
        (frame.nativeObjects?frame.inventory.sweepAtFrame(cap,from,to):
            frame.inventory.sweepFrozenCapsulePair(cap,from,to))==T::Availability::Valid;
}
struct Proof11 {
    wire::ActionDependency bound;
    Exact11 exact;
    unsigned intervals=0,holds=0;
};
// Shared admission/ACK and actual start (tick=start-1) proof. Validate
// real source contact against the exact admitted segment inventory,
// reconstruct canonical bytes, then run bounded frozen geometry witness.
template<unsigned Type=11,class Binding>
std::optional<Proof11> Prove11(const Definition11& def,const J::TerrainActionDependency& offer,
        const J::GeometryClosure& closure,const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,VaultInventoryAdmission admission={}){
    if(!field.field||!contact.support.id||contact.support.epoch!=pawn.epoch||!binding(contact.support)||
       contact.pointVelocity.x!=0.||contact.pointVelocity.z!=0.)return {};
    const auto frame=Inventory11(field,seed,pawn,contact,coverage,binding,admission);
    if(!frame)return {};
    const auto support=std::find_if(seed.segments.begin(),seed.segments.end(),[&](const auto& s){return s.key==contact.support;});
    if(support==seed.segments.end()||!support->oneSided||support->a.z!=support->b.z||
       support->a.x<=support->b.x||std::abs(contact.point.z-support->a.z)>.05||
       contact.point.x<std::min(support->a.x,support->b.x)-.05||
       contact.point.x>std::max(support->a.x,support->b.x)+.05)return {};
    const auto probe=Probe11<Type>(*field.field,*frame,cap,def.side);
    if(!probe||probe->style!=def.candidate.ClimbStyle||!offer.targets[0]||
       !V11::sameTarget(probe->front,*offer.targets[0]))return {};
    const auto bound=(V11::verify<Type>)(offer,closure,*field.field,field.capsuleCenter,cap,
        def.warpTravel,def.terminalTravel,def.trusted);
    const auto exact=Resolve11<Type>(def,offer,*field.field,seed,cap,binding);
    if(!bound||!exact)return {};
    Proof11 proof{*bound,*exact};
    for(unsigned i=0;i<3;++i)if(!sameRef(proof.bound.plan.targets[i],proof.exact.refs[i]))return {};
    auto clear=[&](T::Vec2 from,T::Vec2 to,const T::View& v){return Clear11(*frame,cap,from,to,v);};
    if(!vaultmotor::RootWitness11<Type>(def.warp,proof.exact.geometry,frame->pose,contact,contact.support,
        offer.initial->position,field.field->view(),field.field->geometry(),cap,clear,proof.intervals,proof.holds))return {};
    return proof;
}
// Build only an offered value. A real request must independently pass
// all original CheckParkour trace/selection checks before this seam.
template<unsigned Type=11,class Binding>
std::optional<J::TerrainActionDependency> Offer11(const Definition11& def,const T::FNativeAstAirSelection& selected,
        const T::TerrainTargetDescriptor& front,uint64_t sequence,uint64_t start,uint64_t expires,
        const J::GeometryClosure& closure,const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,VaultInventoryAdmission admission={}){
    if(!field.field||!Selection11<Type>(def,selected))return {};
    auto offer=V11::dependency<Type>(*field.field,front,field.capsuleCenter,cap,
        def.warpTravel,def.terminalTravel,def.trusted,sequence,start,expires,selected.StartTime);
    return offer&&Prove11<Type>(def,*offer,closure,field,seed,pawn,contact,cap,coverage,binding,admission)?offer:std::nullopt;
}
struct PreparedStep11 {
    T::ActionStep step;
    Key floor;
    T::Vec2 floorPoint;
};
// Both forward authority and historical AP call with exact restored
// seed and native contact. The returned command is consumed only by
// the pre-existing action transaction, never written here.
template<unsigned Type=11,class Binding>
std::optional<PreparedStep11> Step11(const Definition11& def,const J::TerrainActionDependency& offer,
        const J::GeometryClosure& closure,const F::FieldFrame& current,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,
        const T::ActionState* old,Binding&& binding,VaultInventoryAdmission admission={}){
    if(!current.field||closure.bound()!=current.field->lease())return {};
    const auto& now=current.field->view();
    if(now.tick==UINT64_MAX||now.tick+1<offer.start||now.tick+1>=offer.expires)return {};
    const auto frame=Inventory11(current,seed,pawn,contact,coverage,binding,admission);
    const auto exact=Resolve11<Type>(def,offer,*current.field,seed,cap,binding);
    if(!frame||!exact)return {};
    const auto next=current.field->nextSameLease(current.field->lease(),closure.bound(),now.tick+1);
    if(!next)return {};
    const auto& v=next->view();
    auto clear=[&](T::Vec2 from,T::Vec2 to,const T::View& view){return Clear11(*frame,cap,from,to,view);};
    const T::Vec2 center{frame->pose.p.x,frame->pose.p.z};
    T::IndexedProvider provider(next->geometry().features(),[&](const T::Plan&,T::Phase,uint8_t,
            const std::array<T::Anchor,T::RoleCount>&,const T::View& requested){
        const bool ok=clear(center,center,requested)&&T::sweepCapsulePath(requested,cap,
            {{center,0},{center,0}},next->geometry(),1).evidence.status==T::Availability::Valid;
        return T::Clearance{ok?T::Availability::Valid:T::Availability::Removed,requested.tick,requested.receipt};
    });
    T::ActionStep step;
    if(v.tick==offer.start){
        // No preexisting active action may be silently overwritten.
        if(old&&old->ticket.active)return {};
        const auto proof=Prove11<Type>(def,offer,closure,current,seed,pawn,contact,cap,coverage,binding,admission);
        if(!proof)return {};
        const auto s=ReceivedSelection11(def,offer);
        T::ClipSample clip;
        if(!T::MakeAcceptedAstAirClip(s,def.trusted.action,def.warp.asset.Get(),proof->bound.plan,v,clip))return {};
        step=T::beginAction(proof->bound.plan,def.trusted.action,clip,v,provider);
    }else{
        if(!old||!old->ticket.active||old->suspended||old->ticket.lastTick!=now.tick||
           old->definition.id!=offer.definition||old->definition.revision!=offer.definitionRevision||
           old->definition.asset!=offer.asset||old->definition.assetRevision!=offer.assetRevision||
           old->ticket.plan.scope!=offer.scope||old->ticket.plan.sequence!=offer.sequence||
           old->ticket.plan.startTick!=offer.start||old->ticket.plan.expiresTick!=offer.expires||
           old->ticket.plan.profile!=offer.profile||old->ticket.plan.required!=def.trusted.required||
           old->ticket.plan.grips!=def.trusted.grips||old->ticket.plan.predecessor||
           old->ticket.plan.targets[3].valid())return {};
        for(unsigned i=0;i<3;++i)if(!sameRef(old->ticket.plan.targets[i],exact->refs[i]))return {};
        step=vaultmotor::Continue11<Type>(*old,def.warp,exact->geometry,frame->pose,contact,exact->floor,
            v,provider,next->geometry(),cap,clear);
    }
    if(step.status==T::ActionStatus::Ended&&step.decision.outcome==T::Outcome::Complete)
        return PreparedStep11{step,exact->floor,exact->floorPoint};
    if(step.status!=T::ActionStatus::Ready||step.recover||step.drive.status!=T::DriveStatus::Ready||
       step.drive.command.mode!=T::DriveMode::Supported)return {};
    const auto delta=step.drive.command.relativeVelocity*(1./60.);
    if(!clear(center,center+delta,v)||T::sweepCapsulePath(v,cap,
        {{center,0},{center+delta,0}},next->geometry(),1).evidence.status!=T::Availability::Valid)return {};
    return PreparedStep11{step,exact->floor,exact->floorPoint};
}
// CP171: dispatch only locally captured, explicitly supported asset identities.
template<class... Args>
auto StepVault(const Definition11& def,Args&&... args)->std::optional<PreparedStep11>{
    if(def.trusted.action.asset==6)return Step11<6>(def,std::forward<Args>(args)...);
    if(def.trusted.action.asset==11)return Step11(def,std::forward<Args>(args)...);
    return {};
}
template<class... Args>
auto ProveVault(const Definition11& def,Args&&... args)->std::optional<Proof11>{
    if(def.trusted.action.asset==6)return Prove11<6>(def,std::forward<Args>(args)...);
    if(def.trusted.action.asset==11)return Prove11(def,std::forward<Args>(args)...);
    return {};
}
template<class... Args>
auto OfferVault(const Definition11& def,Args&&... args)->std::optional<J::TerrainActionDependency>{
    if(def.trusted.action.asset==6)return Offer11<6>(def,std::forward<Args>(args)...);
    if(def.trusted.action.asset==11)return Offer11(def,std::forward<Args>(args)...);
    return {};
}
inline bool SelectionVault(const Definition11& def,const T::FNativeAstAirSelection& selected){
    return def.trusted.action.asset==6?Selection11<6>(def,selected):
           def.trusted.action.asset==11&&Selection11(def,selected);
}
} // namespace d32::vaultowner
