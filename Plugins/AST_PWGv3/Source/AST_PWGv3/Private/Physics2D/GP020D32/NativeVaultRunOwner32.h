#pragma once
#include "NativeVaultOwner32.h"
#include "NativeVaultRunMotor32.h"

// CP186: isolated canonical moving Vault owner. No live registration.
// The near warp landing retains the original 300 cm binding guard;
// the separately measured run-out requires one uninterrupted actual
// floor run, full coverage, and fresh native contact on every tail tick.
namespace d32::vaultowner {
struct DefinitionRun {
    Definition11 captured;
};
template<unsigned Type>
inline std::optional<DefinitionRun> CaptureRun(const T::FNativeAstAirCandidate& candidate,
        USkeletalMeshComponent* mesh,int side,double radius,double half,double mass){
    static_assert(Type==7||Type==8||Type==9||Type==10||Type==12||Type==13||Type==14||Type==15);
    constexpr bool Walk=Type==7||Type==8||Type==12||Type==13;
    constexpr bool ThinRun=Type==9||Type==10;
    constexpr bool ThinDirect=Type==7||ThinRun;
    constexpr double Width=(ThinDirect||Type==8)?20.:50.;
    DefinitionRun result;auto& d=result.captured;d.candidate=candidate;d.side=side;
    if constexpr(ThinDirect||Type==8){
        T::vault11::LegacyHurdleProfile legacy;
        if(!T::vault11::captureLegacyHurdle(candidate.Montage.Get(),mesh,Type,legacy)||bool(legacy.backCurve)!=(Type==8))return {};
        d.warp=MoveTemp(legacy.warp);
    }else if(!(Type==13?T::vault11::captureThreeWindow<true>(candidate.Montage.Get(),mesh,d.warp,T::vault11::AssetPath13):Type==12?T::vault11::captureThreeWindow(candidate.Montage.Get(),mesh,d.warp,T::vault11::AssetPath12):T::vault11::captureRunAudit(candidate.Montage.Get(),mesh,d.warp,Type)))return {};
    if(!T::vault11::buildDefinition<Type>(candidate,d.warp,side,radius,half,mass,d.trusted.action))return {};
    d.trusted.required.fill(V11::Roles);
    if constexpr(ThinDirect){if(!T::vault11::thinDirectTravel(d.warp,Type,Width,d.warpTravel))return {};}
    else d.warpTravel=T::vault11::landingTravel(d.warp);
    const vaultmotor::Binding11 b{{0,90},{-side*Width,90},{-side*(Width+d.warpTravel),86.02},side};
    const auto grid=vaultmotor::CaptureRunTail<Type==12,Type==13,Type==8,Type==7,ThinRun?Type:0>(d.warp,b,0.);
    if(!grid){if constexpr(ThinRun)UE_LOG(LogTemp,Warning,TEXT("GP040_THINRUN_CAPTURE type=%u stage=grid"),Type);return {};}
    // Certify every authored tail interval once at immutable catalogue
    // capture, not repeatedly in the fixed physics step.
    const auto frames=Type==10?120u:unsigned(std::ceil((d.warp.length-grid->begin)*60.));
    if(!frames||frames>(Type==13?200u:Walk?180u:120u))return {};
    double previous=0.;
    if(!vaultmotor::RunTailX(d.warp,*grid,grid->begin,previous))return {};
    for(unsigned i=1;i<=frames;++i){
        const double pos=i==frames?d.warp.length:grid->begin+grid->step*double(i);
        double x=0.;if(!vaultmotor::RunTailX(d.warp,*grid,pos,x))return {};
        const double speed=-side*(x-previous)*60.;
        if(!std::isfinite(speed)||speed<0.||speed>600.){
            if constexpr(ThinRun)UE_LOG(LogTemp,Warning,TEXT("GP040_THINRUN_CAPTURE type=%u stage=tail frame=%u/%u speed=%.9f pos=%.9f"),Type,i,frames,speed,pos);
            return {};
        }
        previous=x;
    }
    if(previous!=grid->endX)return {};
    d.terminalTravel=-side*grid->endX-Width;
    if(d.terminalTravel<=d.warpTravel||d.terminalTravel>1100.){
        if constexpr(ThinRun)UE_LOG(LogTemp,Warning,TEXT("GP040_THINRUN_CAPTURE type=%u stage=terminal travel=%.9f warp=%.9f"),Type,d.terminalTravel,d.warpTravel);
        return {};
    }
    return result;
}
inline bool SelectionRun(const DefinitionRun& run,const T::FNativeAstAirSelection& s){
    const auto& d=run.captured;auto* a=d.warp.asset.Get();
    return IsValid(a)&&s.Montage.Get()==a&&d.candidate.Montage.Get()==a&&
        J::vaultRunAsset(s.ParkourType)&&s.ParkourType==d.candidate.ParkourType&&s.InState==d.candidate.InState&&
        s.OutState==d.candidate.OutState&&s.ClimbStyle==d.candidate.ClimbStyle&&s.Section==1&&s.Rate==1.&&
        J::vaultRunStartSpeed(s.StartTime,s.ParkourType).has_value()&&s.StartTime<d.warp.windows[0].begin&&
        a->GetSectionIndexFromPosition(float(s.StartTime))==0;
}
struct ExactRun {
    Exact11 anchors;
    vaultmotor::RunTailGrid grid;
};
inline bool RunFloorCorridor(const T::BoundFieldTraversal& frame,const T::TerrainTargetDescriptor& floor,
        const vaultmotor::Binding11& b,const vaultmotor::RunTailGrid& grid,const T::CapsuleProfile& cap){
    auto r=frame.localRef(floor);if(!r)return false;
    r->parameter=0.;const auto d0=frame.describe(*r);r->parameter=1.;const auto d1=frame.describe(*r);
    if(!d0||!d1)return false;
    const auto a=frame.resolve(*d0),c=frame.resolve(*d1);const auto& v=frame.view();const auto& g=frame.geometry();
    const double z=b.landing.z-cap.halfHeightCm-2.*cap.contactToleranceCm;
    if(a.status!=T::Availability::Valid||c.status!=T::Availability::Valid||a.anchor.nz!=1.||c.anchor.nz!=1.||
       std::abs(a.anchor.z-z)>1.e-5||std::abs(c.anchor.z-z)>1.e-5||a.anchor.x<=c.anchor.x)return false;
    const auto lo=std::min(b.landing.x,grid.endX),hi=std::max(b.landing.x,grid.endX),margin=cap.radiusCm;
    if(lo-c.anchor.x<margin||a.anchor.x-hi<margin||
       b.side*(grid.endX-b.landing.x)>=0.||std::abs(grid.endX-b.landing.x)>1100.)return false;
    // Exact uninterrupted top segment and full swept upright capsule;
    // no nearest-edge or future terrain assumption.
    if(g.coverage({{lo-margin,z-.1},{hi+margin,b.landing.z+cap.halfHeightCm}},v)!=T::Availability::Valid)return false;
    if(T::sweepCapsulePath(v,cap,{{b.landing,0},{{grid.endX,b.landing.z},0}},g,1).evidence.status!=T::Availability::Valid)return false;
    // Each original interval must be finite, inward and <= the existing cap.
    return std::isfinite(grid.exitV)&&b.side*grid.exitV<0.&&std::abs(grid.exitV)<=600.;
}
template<class Binding>
std::optional<ExactRun> ResolveRun(const DefinitionRun& run,const J::TerrainActionDependency& offer,
        const T::BoundFieldTraversal& frame,const topology::Seed& seed,const T::CapsuleProfile& cap,Binding&& binding){
    const auto& d=run.captured;const auto& a=d.trusted.action;
    if(!J::vaultRunDependencyShape(offer)||
       !(offer.asset==7?V11::definition<7>(d.trusted,d.side,cap):offer.asset==8?V11::definition<8>(d.trusted,d.side,cap):offer.asset==9?V11::definition<9>(d.trusted,d.side,cap):offer.asset==10?V11::definition<10>(d.trusted,d.side,cap):offer.asset==12?V11::definition<12>(d.trusted,d.side,cap):offer.asset==13?V11::definition<13>(d.trusted,d.side,cap):offer.asset==14?V11::definition<14>(d.trusted,d.side,cap):V11::definition<15>(d.trusted,d.side,cap))||
       offer.scope!=frame.view().scope||offer.profile!=frame.view().profile||
       offer.definition!=a.id||offer.definitionRevision!=a.revision||offer.assetRevision!=a.assetRevision||
       !SelectionRun(run,ReceivedSelection11(d,offer)))return {};
    Exact11 out;out.geometry.side=d.side;
    std::array<T::Anchor,3> anchors;std::array<Key,3> supports;
    for(unsigned i=0;i<3;++i){
        const auto& target=*offer.targets[i];const auto ref=frame.localRef(target);
        const auto ev=frame.resolve(target);const auto support=F::seedFieldSupport(frame,target,seed,binding);
        if(!ref||!support||ev.status!=T::Availability::Valid||!T::sameView(ev.tick,ev.receipt,frame.view())||
           !ev.anchor.valid()||ev.anchor.nx!=0.||ev.anchor.nz!=1.||ev.anchor.vx!=0.||ev.anchor.vz!=0.)return {};
        anchors[i]=ev.anchor;out.refs[i]=*ref;supports[i]=*support;
    }
    const auto& front=anchors[0];const auto& back=anchors[1];const auto& floor=anchors[2];
    if(supports[0]!=supports[1]||supports[0]==supports[2]||front.z!=back.z||front.z-floor.z!=90.||
       d.side*(front.x-back.x)!=((offer.asset==7||offer.asset==8||offer.asset==9||offer.asset==10)?20.:50.)||std::abs(floor.x-(back.x-d.side*d.warpTravel))>1.e-5)return {};
    out.geometry.front={front.x,front.z};out.geometry.back={back.x,back.z};
    out.floorPoint={floor.x,floor.z};out.floor=supports[2];
    out.geometry.landing={floor.x,floor.z+cap.halfHeightCm+2.*cap.contactToleranceCm};
    const auto grid=offer.asset==7?vaultmotor::CaptureRunTail<false,false,false,true>(d.warp,out.geometry,floor.z):offer.asset==8?vaultmotor::CaptureRunTail<false,false,true>(d.warp,out.geometry,floor.z):offer.asset==9?vaultmotor::CaptureRunTail<false,false,false,false,9>(d.warp,out.geometry,floor.z):offer.asset==10?vaultmotor::CaptureRunTail<false,false,false,false,10>(d.warp,out.geometry,floor.z):offer.asset==12?vaultmotor::CaptureRunTail<true>(d.warp,out.geometry,floor.z):offer.asset==13?vaultmotor::CaptureRunTail<false,true>(d.warp,out.geometry,floor.z):vaultmotor::CaptureRunTail(d.warp,out.geometry,floor.z);
    if(!grid||std::abs(-d.side*(grid->endX-back.x)-d.terminalTravel)>1.e-4||
       !RunFloorCorridor(frame,*offer.targets[2],out.geometry,*grid,cap))return {};
    return ExactRun{out,*grid};
}
inline std::optional<J::TerrainActionDependency> RunDependency(const DefinitionRun& run,const T::BoundFieldTraversal& frame,
        const T::TerrainTargetDescriptor& front,T::Vec2 center,const T::CapsuleProfile& cap,
        uint64_t sequence,uint64_t start,uint64_t expires,double position){
    const auto& d=run.captured;
    if(!J::vaultRunStartSpeed(position,d.trusted.action.asset)||!sequence||start<=frame.view().tick||expires<=start||expires-start!=300)return {};
    auto m=T::measureNativeVaultLanding(frame,front,center,cap);
    if(m.status!=T::Availability::Valid||!m.front||!m.back||!m.landing||std::abs(m.wallHeightCm-90.)>.05||
       m.wallDepthCm!=((d.trusted.action.asset==7||d.trusted.action.asset==8||d.trusted.action.asset==9||d.trusted.action.asset==10)?20.:50.)||m.vaultHeightCm!=90.||m.side!=d.side)return {};
    const auto warp=T::bindNativeVaultWarpFloor(frame,m,d.warpTravel,cap);
    if(warp.status!=T::Availability::Valid||!warp.descriptor)return {};
    const auto& a=d.trusted.action;J::TerrainActionDependency out;
    out.scope=frame.view().scope;out.sequence=sequence;out.start=start;out.expires=expires;
    out.definition=a.id;out.definitionRevision=a.revision;out.asset=a.asset;out.assetRevision=a.assetRevision;out.profile=a.profile;
    out.targets[0]=m.front;out.targets[1]=m.back;out.targets[2]=warp.descriptor;
    out.initial=J::TerrainStartClip{1,position,1.};
    return W::encode(out)?std::optional<J::TerrainActionDependency>(out):std::nullopt;
}
// Source support is an exact native contact, not necessarily one material
// run. Allow a bounded approach corridor over *connected* horizontal top
// segments only, after Inventory11 has proved the complete canonical
// geometry/ghosts and bindings for the exact completed frame. No bridging
// holes, slopes, unknown terrain or unsupported endpoints. The ordinary
// actual start proof and full clearance sweep still run unchanged.
inline bool RunSourceCorridor(const topology::Seed& seed,const topology::Segment& source,
        double from,double to,double margin){
    if(!std::isfinite(from)||!std::isfinite(to)||!std::isfinite(margin)||margin<=0.||
       !source.oneSided||source.a.z!=source.b.z||source.a.x<=source.b.x||
       seed.segments.size()>512)return false;
    const double lo=std::min(from,to)-margin,hi=std::max(from,to)+margin;
    if(lo>=source.b.x&&hi<=source.a.x)return true;
    std::vector<const topology::Segment*> spans;spans.reserve(seed.segments.size());
    for(const auto& s:seed.segments)
        if(s.oneSided&&s.friction==source.friction&&s.key.epoch==source.key.epoch&&
           s.a.z==source.a.z&&s.b.z==source.b.z&&s.a.x>s.b.x&&s.a.x>=lo&&s.b.x<=hi)
            spans.push_back(&s);
    std::sort(spans.begin(),spans.end(),[](auto* a,auto* b){return a->b.x<b->b.x;});
    const auto at=std::find(spans.begin(),spans.end(),&source);
    if(at==spans.end())return false;
    // The ghost on either side must point along the same uninterrupted
    // top contour across the seam. Exact endpoints, never epsilon fill.
    auto joined=[](const topology::Segment& left,const topology::Segment& right){
        const auto z=left.a.z;
        return left.a.x==right.b.x&&left.a.z==right.b.z&&
            left.ghostBefore.z==z&&right.ghostAfter.z==z&&
            left.ghostBefore.x>left.a.x&&left.ghostBefore.x<=right.a.x&&
            right.ghostAfter.x<right.b.x&&right.ghostAfter.x>=left.b.x;
    };
    auto l=at,r=at;
    while(lo<(*l)->b.x){
        if(l==spans.begin()||!joined(**(l-1),**l))return false;
        --l;
    }
    while(hi>(*r)->a.x){
        if(r+1==spans.end()||!joined(**r,**(r+1)))return false;
        ++r;
    }
    return true;
}
inline bool WalkLeadEntry(double reach,uint64_t lead){
    if(!lead||lead>31||!std::isfinite(reach))return false;
    const double predicted=reach-165.*double(lead-1)/60.;
    return predicted>=110.&&predicted<=120.;
}
struct ProofRun {
    wire::ActionDependency bound;
    ExactRun exact;
    double speed=0.,predictedReach=0.;
};
template<class Binding>
std::optional<ProofRun> ProveRun(const DefinitionRun& run,const J::TerrainActionDependency& offer,
        const J::GeometryClosure& closure,const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,const TCHAR** why=nullptr,bool ConfirmedAckHistory=false,VaultInventoryAdmission admission={}){
    auto deny=[&](const TCHAR* reason)->std::optional<ProofRun>{if(why)*why=reason;return {};};
    const auto& d=run.captured;
    if(!field.field||closure.bound()!=field.field->lease()||!J::vaultRunDependencyShape(offer)||
       !contact.support.id||contact.support.epoch!=pawn.epoch||!binding(contact.support)||
       contact.pointVelocity.x!=0.||contact.pointVelocity.z!=0.||contact.nz<.9f)return deny(TEXT("identity_contact"));
    const auto& view=field.field->view();
    const uint64_t maxLead=ConfirmedAckHistory?31:30;
    if(view.tick>=offer.start||offer.start-view.tick>maxLead)return deny(TEXT("time"));
    const auto speed=J::vaultRunStartSpeed(offer.initial->position,offer.asset);if(!speed)return deny(TEXT("speed"));
    const auto inv=Inventory11(field,seed,pawn,contact,coverage,binding,admission);if(!inv)return deny(TEXT("inventory"));
    const auto source=std::find_if(seed.segments.begin(),seed.segments.end(),[&](const auto& s){return s.key==contact.support;});
    if(source==seed.segments.end()||!source->oneSided||source->a.z!=source->b.z||source->a.x<=source->b.x||
       std::abs(contact.point.z-source->a.z)>.05||contact.point.x<source->b.x-.05||contact.point.x>source->a.x+.05||
       std::abs(-d.side*inv->pose.v.x-*speed)>=5.||std::abs(inv->pose.v.z)>1.)return deny(TEXT("source_support"));
    const auto probe=offer.asset==7?Probe11<7>(*field.field,*inv,cap,d.side):offer.asset==8?Probe11<8>(*field.field,*inv,cap,d.side):offer.asset==9?Probe11<9>(*field.field,*inv,cap,d.side):offer.asset==10?Probe11<10>(*field.field,*inv,cap,d.side):offer.asset==12?Probe11<12>(*field.field,*inv,cap,d.side):offer.asset==13?Probe11<13>(*field.field,*inv,cap,d.side):offer.asset==14?Probe11<14>(*field.field,*inv,cap,d.side):Probe11<15>(*field.field,*inv,cap,d.side);
    if(!probe||probe->style!=d.candidate.ClimbStyle||!V11::sameTarget(probe->front,*offer.targets[0]))return deny(TEXT("probe"));
    const auto expected=RunDependency(run,*field.field,probe->front,field.capsuleCenter,cap,offer.sequence,offer.start,offer.expires,offer.initial->position);
    const auto a=expected?W::encode(*expected):std::nullopt,b=W::encode(offer);
    if(!a||!b||*a!=*b)return deny(TEXT("canonical_bytes"));
    const auto bound=J::bindTerrainAction(offer,d.trusted.action,d.trusted.required,d.trusted.grips,closure);
    const auto exact=ResolveRun(run,offer,*field.field,seed,cap,binding);
    if(!bound||!exact)return deny(TEXT("resolve"));
    for(unsigned i=0;i<3;++i)if(!sameRef(bound->plan.targets[i],exact->anchors.refs[i]))return deny(TEXT("refs"));
    const auto& g=exact->anchors.geometry;
    const T::Vec2 center=field.capsuleCenter;const double floorZ=exact->anchors.floorPoint.z;
    if(std::abs(center.z-floorZ-cap.halfHeightCm)>.05||std::abs(contact.point.z-floorZ)>.05)return deny(TEXT("floor_height"));
    const double reach=d.side*(center.x-g.front.x);
    const double predicted=reach-*speed*double(offer.start-view.tick-1)/60.;
    // Separate proposed pilot envelopes; must still be physically tested on
    // canonical terrain. 150 cm/s source cannot use the 230 cm request:
    // original trace reach is only 165 cm plus its capsule radius.
    // CP474 measured 375 gait needs a longer initial reach for the
    // unchanged 30-tick ACK lead. Still require the exact swept corridor,
    // start proof and full grounded source margin. Scope to the observed
    // type14 clip and test its native path before any live acceptance.
    if((offer.asset==7||offer.asset==8||offer.asset==12||offer.asset==13)?!WalkLeadEntry(reach,offer.start-view.tick):*speed==150.?(predicted<115.||predicted>130.):
       *speed==375.?(predicted<80.||predicted>115.):(predicted<70.||predicted>85.))
        return deny(TEXT("lead_envelope"));
    const T::Vec2 entry{g.front.x+d.side*predicted,center.z};
    const auto margin=cap.radiusCm;
    if(!RunSourceCorridor(seed,*source,center.x,entry.x,margin))return deny(TEXT("source_margin"));
    auto clear=[&](T::Vec2 from,T::Vec2 to){
        return Clear11(*inv,cap,from,to,view)&&T::sweepCapsulePath(view,cap,{{from,0},{to,0}},field.field->geometry(),1).evidence.status==T::Availability::Valid;
    };
    const T::Vec2 approach{g.front.x+d.side*40.,center.z},lift{approach.x,g.front.z+cap.halfHeightCm+8.};
    const T::Vec2 cross{g.back.x-d.side*(cap.radiusCm+12.),lift.z},overLanding{g.landing.x,lift.z};
    const T::Vec2 terminal{exact->grid.endX,g.landing.z};
    if(!clear(center,entry)||!clear(entry,approach)||!clear(approach,lift)||!clear(lift,cross)||
       !clear(cross,overLanding)||!clear(overLanding,g.landing)||!clear(g.landing,terminal))return deny(TEXT("sweep"));
    if(why)*why=TEXT("pass");
    return ProofRun{*bound,*exact,*speed,predicted};
}
template<class Binding>
std::optional<J::TerrainActionDependency> OfferRun(const DefinitionRun& run,const T::FNativeAstAirSelection& selected,
        const T::TerrainTargetDescriptor& front,uint64_t sequence,uint64_t start,uint64_t expires,
        const J::GeometryClosure& closure,const F::FieldFrame& field,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,Binding&& binding,VaultInventoryAdmission admission={}){
    if(!field.field||!SelectionRun(run,selected))return {};
    const auto offer=RunDependency(run,*field.field,front,field.capsuleCenter,cap,sequence,start,expires,selected.StartTime);
    return offer&&ProveRun(run,*offer,closure,field,seed,pawn,contact,cap,coverage,binding,nullptr,false,admission)?offer:std::nullopt;
}
template<class Binding>
std::optional<PreparedStep11> StepRun(const DefinitionRun& run,const J::TerrainActionDependency& offer,
        const J::GeometryClosure& closure,const F::FieldFrame& current,const topology::Seed& seed,Key pawn,
        const ContactView& contact,const T::CapsuleProfile& cap,T::FeatureCoverage coverage,
        const T::ActionState* old,Binding&& binding,VaultInventoryAdmission admission={}){
    const auto& d=run.captured;
    if(!current.field||closure.bound()!=current.field->lease()||!J::vaultRunDependencyShape(offer))return {};
    const auto& now=current.field->view();
    if(now.tick==UINT64_MAX||now.tick+1<offer.start||now.tick+1>=offer.expires)return {};
    const auto frame=Inventory11(current,seed,pawn,contact,coverage,binding,admission);
    const auto exact=ResolveRun(run,offer,*current.field,seed,cap,binding);
    const auto speed=J::vaultRunStartSpeed(offer.initial->position,offer.asset);
    if(!frame||!exact||!speed)return {};
    const auto next=current.field->nextSameLease(current.field->lease(),closure.bound(),now.tick+1);
    if(!next)return {};
    const auto& v=next->view();const auto& x=exact->anchors;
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
        if(old&&old->ticket.active)return {};
        const auto proof=ProveRun(run,offer,closure,current,seed,pawn,contact,cap,coverage,binding,nullptr,false,admission);if(!proof)return {};
        const auto s=ReceivedSelection11(d,offer);T::ClipSample clip;
        if(!T::MakeAcceptedAstAirClip(s,d.trusted.action,d.warp.asset.Get(),proof->bound.plan,v,clip))return {};
        step=T::beginAction(proof->bound.plan,d.trusted.action,clip,v,provider);
        step.drive=T::prepareDrive(step.decision,v,T::DriveMode::Supported,T::Role::Landing,
            {frame->pose.v.x,frame->pose.v.z},{},d.trusted.action.limits[0]);
    }else{
        if(!old||!old->ticket.active||old->suspended||old->ticket.lastTick!=now.tick||
           old->definition.id!=offer.definition||old->definition.revision!=offer.definitionRevision||
           old->definition.asset!=offer.asset||old->definition.assetRevision!=offer.assetRevision||
           old->ticket.plan.scope!=offer.scope||old->ticket.plan.sequence!=offer.sequence||
           old->ticket.plan.startTick!=offer.start||old->ticket.plan.expiresTick!=offer.expires||
           old->ticket.plan.profile!=offer.profile||old->ticket.plan.required!=d.trusted.required||
           old->ticket.plan.grips!=d.trusted.grips||old->ticket.plan.predecessor||old->ticket.plan.targets[3].valid())return {};
        for(unsigned i=0;i<3;++i)if(!sameRef(old->ticket.plan.targets[i],x.refs[i]))return {};
        step=offer.asset==7?vaultmotor::ContinueRunAudit<false,false,false,true>(*old,d.warp,x.geometry,exact->grid,*speed,frame->pose,contact,x.floor,v,provider,next->geometry(),cap,clear):
            offer.asset==8?vaultmotor::ContinueRunAudit<false,false,true>(*old,d.warp,x.geometry,exact->grid,*speed,frame->pose,contact,x.floor,v,provider,next->geometry(),cap,clear):
            offer.asset==9?vaultmotor::ContinueRunAudit<false,false,false,false,9>(*old,d.warp,x.geometry,exact->grid,*speed,frame->pose,contact,x.floor,v,provider,next->geometry(),cap,clear):
            offer.asset==10?vaultmotor::ContinueRunAudit<false,false,false,false,10>(*old,d.warp,x.geometry,exact->grid,*speed,frame->pose,contact,x.floor,v,provider,next->geometry(),cap,clear):
            // Earlier than the already certified .4f start needs the recovered crossing-clock budget.
            // Later starts retain their original motor clock, avoiding unnecessary animation holds.
            offer.asset==12?vaultmotor::ContinueRunAudit<true>(*old,d.warp,x.geometry,exact->grid,*speed,frame->pose,contact,x.floor,v,provider,next->geometry(),cap,clear,offer.initial->position<double(.4f)):
            offer.asset==13?vaultmotor::ContinueRunAudit<false,true>(*old,d.warp,x.geometry,exact->grid,*speed,frame->pose,contact,x.floor,v,provider,next->geometry(),cap,clear):
            vaultmotor::ContinueRunAudit(*old,d.warp,x.geometry,exact->grid,*speed,frame->pose,contact,x.floor,v,provider,next->geometry(),cap,clear);
    }
    if(step.status==T::ActionStatus::Ended&&step.decision.outcome==T::Outcome::Complete)
        return PreparedStep11{step,x.floor,x.floorPoint};
    if(step.status!=T::ActionStatus::Ready||step.recover||step.drive.status!=T::DriveStatus::Ready||
       step.drive.command.mode!=T::DriveMode::Supported)return {};
    const auto delta=step.drive.command.relativeVelocity*(1./60.);
    if(!clear(center,center+delta,v)||T::sweepCapsulePath(v,cap,{{center,0},{center+delta,0}},next->geometry(),1).evidence.status!=T::Availability::Valid)return {};
    return PreparedStep11{step,x.floor,x.floorPoint};
}
} // namespace d32::vaultowner

namespace d32::terrain::j3::traversalwire {
inline std::optional<StaticVaultWitness> StaticVaultWitness::prove(
        const TerrainActionDependency& d,const d32::vaultowner::DefinitionRun& run,
        const GeometryClosure& closure,const ObjectAdmission& contract,const wire::Packet& historical,
        const Roster& roster,uint64_t recipient,const pwg::field::traversal32::FieldFrame& field,
        tr::FeatureCoverage coverage,const ContactView& contact,const std::function<bool(Key)>& binding,
        bool confirmedAckHistory){
    namespace O=d32::vaultowner;
    if(d.nativeFront||!vaultRunAsset(d.asset)||!field.field||field.field->lease()!=closure.bound()||
       !closure.matches(historical)||!contract.descriptor(historical,roster,recipient)||!binding||
       field.field->view().tick!=historical.seed.frame||historical.seed.frame>=d.start)return {};
    const auto member=std::find_if(roster.begin(),roster.end(),[&](const auto& m){
        return m.player==d.scope.pawn&&m.generation==d.scope.pawnEpoch&&m.capsule.epoch==d.scope.domainEpoch;
    });
    if(member==roster.end())return {};
    const tr::CapsuleProfile cap{d.profile,member->radius,member->half,.01};
    const auto proof=O::ProveRun(run,d,closure,field,historical.seed,member->capsule,contact,cap,coverage,binding,
        nullptr,confirmedAckHistory,O::VaultInventoryAdmission{&contract,&roster});
    const auto bytes=encode(d,wire::TraversalReceipt::Version2Owners);
    if(!proof||!bytes)return {};
    return StaticVaultWitness(closure.stamp(),member->capsule,historical.seed.frame,*bytes,proof->bound);
}
}
