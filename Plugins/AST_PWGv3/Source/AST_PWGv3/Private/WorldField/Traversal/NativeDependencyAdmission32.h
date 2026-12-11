// NP10 local historical dependency admission. No network, motor or clock owner.
#pragma once
#include "NativeObjectInventory32.h"
#include "Traversal/GroundObstacleMeasure.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"

namespace d32::terrain::j3::traversalwire {
inline std::optional<NativeFrontWitness> NativeFrontWitness::prove(
        const TerrainActionDependency& d,const Definition& trusted,
        const GeometryClosure& closure,const ObjectAdmission& contract,
        const wire::Packet& historical,const Roster& roster,uint64_t recipient,
        const pwg::field::traversal32::FieldFrame& field,
        tr::FeatureCoverage coverage,const std::function<bool(Key)>& binding){
    namespace N=pwg::field::traversal32;
    const auto plan=bindNativeFront(d,trusted,closure);
    const auto canonical=encode(d,wire::TraversalReceipt::Version2Owners);
    if(!plan||!canonical||!closure.matches(historical)||!contract.descriptor(historical,roster,recipient)||
       !field.field||field.field->lease()!=closure.bound()||!binding||
       historical.geometry!=closure.stamp()||historical.seed.frame>=d.start||
       d.start-historical.seed.frame>120)return {};
    const auto& view=field.field->view();
    if(view.scope!=d.scope||view.profile!=d.profile||view.tick!=historical.seed.frame||
       view.receipt!=closure.bound()->id.content.job||!view.coherent)return {};
    const auto m=std::find_if(roster.begin(),roster.end(),[&](const auto& x){
        return x.player==d.scope.pawn&&x.generation==d.scope.pawnEpoch&&x.capsule.epoch==d.scope.domainEpoch;
    });
    if(m==roster.end())return {};
    const auto body=std::find_if(historical.seed.bodies.begin(),historical.seed.bodies.end(),
        [&](const auto& x){return x.key==m->capsule;});
    if(body==historical.seed.bodies.end()||body->shape!=topology::Shape::Capsule||
       !field.capsuleCenter.finite()||field.capsuleCenter.x!=body->pose.p.x||
       field.capsuleCenter.z!=body->pose.p.z)return {};
    // Reconstruct from the actual independent ledger and native binding.
    // In particular no caller can hand us an obstacle list with an omitted
    // body, stale pose or invented target capability.
    const auto inventory=N::nativeObjectInventory(historical.seed,contract);
    const auto moving=inventory?N::movingFrame(field,historical.seed,m->capsule,coverage,*inventory,true,binding):std::nullopt;
    if(!moving)return {};
    const auto evidence=N::historicalNativeTarget(*d.nativeFront,contract,historical,*moving,d.scope,d.profile);
    if(!evidence)return {};
    // The independently authored body inventory currently exposes a single
    // top edge. Only its actual outward corner is a fresh Catch candidate.
    // POI requires its own independent authored binding, not body aliasing.
    const auto& target=*d.nativeFront;
    const int side=d.definition%2?1:-1;
    if(evidence->anchor.nz<=0.)return {};
    const tr::CapsuleProfile cap{d.profile,m->radius,m->half,.01};
    if(target.ref.source==tr::Source::POI){
        if((d.asset!=1&&d.asset!=2)||!N::nativeMantleMeasure(target,contract,historical,*moving,
            d.scope,d.profile,field.capsuleCenter,cap.halfHeightCm,side))return {};
    }else{
        const auto style=N::nativeCatchStyle(field,*moving,target,cap.halfHeightCm,side);
        if(!style||d.asset!=uint64_t(94+*style))return {};
    }
    const auto offset=trusted.action.gripOffsets[unsigned(tr::Phase::Attached)];
    if(!cap.valid()||side*offset.x<=cap.radiusCm||offset.z>=0.)return {};
    const auto relative=tr::nativeRelativeOffset(evidence->anchor,offset);
    const tr::Vec2 hang{evidence->anchor.x+relative.x,evidence->anchor.z+relative.z};
    if(std::hypot(hang.x-field.capsuleCenter.x,hang.z-field.capsuleCenter.z)>120.||
       moving->sweepAtFrame(cap,field.capsuleCenter,hang)!=tr::Availability::Valid||
       tr::sweepCapsulePath(view,cap,{{field.capsuleCenter,0},{hang,0}},
           field.field->geometry(),1).evidence.status!=tr::Availability::Valid)return {};
    // This witness pins admission geometry at a completed native frame.
    // Future relative sweeps and motor acceptance remain separate mandatory
    // checks; it is not permission to move or to reuse a historical pose.
    return NativeFrontWitness(closure.stamp(),m->capsule,historical.seed.frame,*canonical,*plan);
}
// Presentation is derived from the exact published action frame, never
// from a cached terrain anchor or the current actor transform. The caller
// supplies the same independently admitted roster/geometry/native contract.
inline std::optional<tr::Anchor> nativeFrontVisualAnchor(
        const TerrainActionDependency& offer,const Definition& trusted,
        const tr::ActionState& action,const GeometryClosure& closure,
        const ObjectAdmission& contract,const wire::Packet& packet,
        const Roster& roster,uint64_t recipient,
        const std::function<bool(Key)>& binding){
    namespace N=pwg::field::traversal32;
    if(!offer.nativeFront||!action.ticket.active||action.suspended||
       !tr::visible(action.clip.phase)||!closure.matches(packet)||
       !contract.descriptor(packet,roster,recipient)||!binding)return {};
    const auto plan=bindNativeFront(offer,trusted,closure,offer.start<closure.bound()->id.activationTick);
    if(!plan)return {};
    auto exact=action;exact.ticket.plan=plan->plan;exact.definition=plan->definition;
    if(!sameAction(exact,action))return {};
    const auto m=std::find_if(packet.seed.members.begin(),packet.seed.members.end(),[&](const auto& x){
        return x.player==offer.scope.pawn&&x.generation==offer.scope.pawnEpoch&&
            x.capsule.epoch==offer.scope.domainEpoch&&!x.rig;});
    if(m==packet.seed.members.end()||!m->action||!sameAction(*m->action,action)||
       !validActionState(action,m->capsule,packet.seed.frame))return {};
    const auto body=std::find_if(packet.seed.bodies.begin(),packet.seed.bodies.end(),[&](const auto& x){
        return x.key==m->capsule&&x.shape==topology::Shape::Capsule;});
    if(body==packet.seed.bodies.end())return {};
    const tr::Vec2 center{body->pose.p.x,body->pose.p.z};
    const tr::FeatureCoverage coverage{{center.x-300,center.z-300},{center.x+300,center.z+300}};
    const tr::CapsuleProfile cap{offer.profile,body->half.x,body->half.z,.01};
    const auto b=closure.bound();
    const auto field=N::seedField({b,closure.stamp(),packet.seed.frame},b,packet.seed,m->capsule,
        offer.scope,cap,coverage,[](const pwg::field::Material& x){return x.solid?uint64_t(x.traversal):0;},binding);
    const auto inventory=N::nativeObjectInventory(packet.seed,contract);
    const auto moving=inventory?N::movingFrame(field,packet.seed,m->capsule,coverage,*inventory,true,binding):std::nullopt;
    const auto evidence=moving?N::historicalNativeTarget(*offer.nativeFront,contract,packet,*moving,
        offer.scope,offer.profile):std::nullopt;
    if(!evidence||evidence->anchor.nz<=0.)return {};
    return evidence->anchor;
}
// One read-only current/restored native motor frame shared by authority
// and AP. The exact action and capsule are checked against the completed
// domain receipt before restamping evidence for the next command. No
// prediction of future support pose and no mutable state/clock owner.
class NativeFrontStep final:public tr::Provider{
    wire::ActionDependency action_;
    pwg::field::traversal32::FieldFrame field_;
    pwg::field::traversal32::NativeMovingFrame moving_;
    NativeActionTarget32 target_;
    Key pawn_;
    Pose pose_;
    tr::CapsuleProfile cap_;
    tr::Evidence evidence_;
    tr::View view_;
    tr::Vec2 center_,hang_;
    std::optional<tr::CollisionEdge> floor_;
    tr::Availability terrainClear(tr::Vec2 end)const{
        return tr::sweepCapsulePath(field_.field->view(),cap_,{{center_,0},{end,0}},
            field_.field->geometry(),1,65536,1.e7,floor_?&*floor_:nullptr).evidence.status;
    }
    // Actual historical ground contact must resolve to the exact admitted
    // upward segment. Do not select by proximity or reuse a previous tick.
    static std::optional<tr::CollisionEdge> floorWitness(const pwg::field::traversal32::FieldFrame& field,
        const wire::Packet& packet,Key pawn,const tr::CapsuleProfile& cap,const ContactView& contact,
        const std::function<bool(Key)>& binding){
        namespace N=pwg::field::traversal32;
        const auto lease=field.field->lease();
        const auto ground=N::clientView({lease,N::stampOf(lease),packet.seed.frame},lease,packet.seed,
            contact,pawn,{cap.radiusCm,cap.halfHeightCm},binding);
        if(ground.status!=N::Status::Ready||!ground.handle||ground.space!=N::Space::Clear)return {};
        const auto& k=ground.handle->feature;const auto& run=ground.handle->run;
        const auto& cfg=lease->finalRoot->config();const auto& origin=lease->id.content.origin;
        const auto x=pwg::field::relativeAxis(k.owner.x,origin.chunk.x,0,cfg.side,origin.radius);
        const auto z=pwg::field::relativeAxis(k.owner.z,origin.chunk.z,0,cfg.side,origin.radius);
        if(!x||!z)return {};
        const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
        tr::CollisionEdge edge{{double(*x+run.a.x)*cell,double(*z+run.a.z)*cell},
                               {double(*x+run.b.x)*cell,double(*z+run.b.z)*cell}};
        const auto center=field.capsuleCenter;
        if(edge.a.z!=edge.b.z||edge.a.x<=edge.b.x||center.x<edge.b.x||center.x>edge.a.x||
           std::abs(center.z-cap.halfHeightCm-edge.a.z)>.05)return {};
        const auto& edges=field.field->geometry().edges();
        if(std::count_if(edges.begin(),edges.end(),[&](const auto& e){
            return e.a.x==edge.a.x&&e.a.z==edge.a.z&&e.b.x==edge.b.x&&e.b.z==edge.b.z;
        })!=1)return {};
        return edge;
    }
    NativeFrontStep(wire::ActionDependency action,pwg::field::traversal32::FieldFrame field,
        pwg::field::traversal32::NativeMovingFrame moving,NativeActionTarget32 target,Key pawn,
        Pose pose,tr::CapsuleProfile cap,tr::Evidence evidence,tr::View view,tr::Vec2 center,tr::Vec2 hang):
        action_(std::move(action)),field_(std::move(field)),moving_(std::move(moving)),
        target_(std::move(target)),pawn_(pawn),pose_(pose),cap_(cap),evidence_(evidence),
        view_(view),center_(center),hang_(hang){}
    bool sameView(const tr::View& v)const{
        return v.coherent&&v.scope==view_.scope&&v.tick==view_.tick&&
            v.profile==view_.profile&&v.receipt==view_.receipt;
    }
    bool samePlan(const tr::Plan& p)const{
        const auto& q=action_.plan;
        if(p.scope!=q.scope||p.sequence!=q.sequence||p.startTick!=q.startTick||p.expiresTick!=q.expiresTick||
           p.profile!=q.profile||p.required!=q.required||p.grips!=q.grips||p.predecessor!=q.predecessor)return false;
        for(unsigned i=0;i<tr::RoleCount;++i)if(!sameRef(p.targets[i],q.targets[i]))return false;
        return true;
    }
public:
    const tr::Plan& plan()const{return action_.plan;}
    const tr::ActionDefinition& definition()const{return action_.definition;}
    const tr::View& view()const{return view_;}
    const Pose& pose()const{return pose_;}
    tr::Vec2 hang()const{return hang_;}
    const tr::Anchor& anchor()const{return evidence_.anchor;}
    bool clear(tr::Vec2 end)const{
        return moving_.sweepAtFrame(cap_,center_,end)==tr::Availability::Valid&&
            terrainClear(end)==tr::Availability::Valid;
    }
    tr::Evidence resolve(const tr::Ref& ref,const tr::View& v)const override{
        if(!sameView(v)||!sameRef(ref,target_.ref))return {};
        auto e=evidence_;e.tick=v.tick;e.receipt=v.receipt;return e;
    }
    tr::Clearance clearance(const tr::Plan& p,tr::Phase phase,uint8_t required,
        const std::array<tr::Anchor,tr::RoleCount>& anchors,const tr::View& v)const override{
        if(!sameView(v)||!samePlan(p)||unsigned(phase)>unsigned(tr::Phase::Attached)||
           required!=tr::bit(tr::Role::Front)||!sameAnchor(anchors[0],evidence_.anchor))return {};
        return {clear(hang_)?tr::Availability::Valid:tr::Availability::Removed,v.tick,v.receipt};
    }
    static std::optional<NativeFrontStep> prepare(const TerrainActionDependency& offer,const Definition& trusted,
        const GeometryClosure& closure,const ObjectAdmission& contract,const wire::Packet& packet,
        const Roster& roster,uint64_t recipient,Key pawn,
        const pwg::field::traversal32::FieldFrame& field,tr::FeatureCoverage coverage,
        const tr::ActionState* old,const std::function<bool(Key)>& binding,const char** failure=nullptr,const ContactView* ground=nullptr){
        auto stage=[&](const char* s){if(failure)*failure=s;};
        stage("bind_offer");
        namespace N=pwg::field::traversal32;
        const auto action=bindNativeFront(offer,trusted,closure,old&&offer.start<closure.bound()->id.activationTick);
        if(!action||!offer.nativeFront||!field.field||field.field->lease()!=closure.bound()||
           !closure.matches(packet)||!contract.descriptor(packet,roster,recipient)||!binding)return {};
        stage("receipt_tick");
        const auto tick=packet.seed.frame;
        if(tick==UINT64_MAX||tick+1>=offer.expires)return {};
        const auto m=std::find_if(packet.seed.members.begin(),packet.seed.members.end(),[&](const auto& x){
            return x.capsule==pawn&&x.player==offer.scope.pawn&&x.generation==offer.scope.pawnEpoch&&!x.rig;});
        if(m==packet.seed.members.end())return {};
        stage("exact_action");
        if(old){
            auto exact=*old;exact.ticket.plan=action->plan;exact.definition=action->definition;
            if(!m->action||!sameAction(*m->action,*old)||!old->ticket.active||old->suspended||
               !validActionState(*old,pawn,tick)||!sameAction(exact,*old))return {};
        }else if(tick+1!=offer.start||(m->action&&m->action->ticket.active))return {};
        const auto body=std::find_if(packet.seed.bodies.begin(),packet.seed.bodies.end(),[&](const auto& x){
            return x.key==pawn&&x.shape==topology::Shape::Capsule;});
        if(body==packet.seed.bodies.end())return {};
        stage("exact_frame");
        const auto& fv=field.field->view();
        const tr::Vec2 center{body->pose.p.x,body->pose.p.z};
        if(fv.scope!=offer.scope||fv.tick!=tick||fv.profile!=offer.profile||
           fv.receipt!=closure.bound()->id.content.job||!fv.coherent||
           field.capsuleCenter.x!=center.x||field.capsuleCenter.z!=center.z)return {};
        const auto inventory=N::nativeObjectInventory(packet.seed,contract);
        stage("inventory");
        auto moving=inventory?N::movingFrame(field,packet.seed,pawn,coverage,*inventory,true,binding):std::nullopt;
        if(!moving)return {};
        const auto evidence=N::historicalNativeTarget(*offer.nativeFront,contract,packet,*moving,offer.scope,offer.profile);
        stage("historical_target");
        const auto& target=*offer.nativeFront;
        const int side=offer.definition%2?1:-1;
        const tr::CapsuleProfile cap{offer.profile,body->half.x,body->half.z,.01};
        const auto offset=trusted.action.gripOffsets[unsigned(tr::Phase::Attached)];
        if(!evidence||!cap.valid()||evidence->anchor.nz<=0.||
           side*offset.x<=cap.radiusCm||offset.z>=0.)return {};
        if(target.ref.source==tr::Source::POI){
            if((offer.asset!=1&&offer.asset!=2)||!N::nativeMantleFeature(contract,target,side))return {};
            if(!old&&!N::nativeMantleMeasure(target,contract,packet,*moving,
                offer.scope,offer.profile,center,cap.halfHeightCm,side))return {};
        }else{
            if(target.ref.source!=tr::Source::Body||target.ref.feature!=1||
               !(target.capabilities&uint64_t(1))||target.ref.parameter!=(side>0?1.:0.))return {};
            if(!old){
                const auto style=N::nativeCatchStyle(field,*moving,target,cap.halfHeightCm,side);
                if(!style||offer.asset!=uint64_t(94+*style))return {};
            }
        }
        stage("hang_clearance");
        const auto relative=tr::nativeRelativeOffset(evidence->anchor,offset);
        const tr::Vec2 hang{evidence->anchor.x+relative.x,evidence->anchor.z+relative.z};
        if(!old&&std::hypot(hang.x-center.x,hang.z-center.z)>120.)return {};
        const tr::View view{offer.scope,tick+1,offer.profile,fv.receipt,true};
        NativeFrontStep out(*action,field,std::move(*moving),target,pawn,body->pose,cap,*evidence,view,center,hang);
        if(ground&&target.ref.source==tr::Source::POI&&(!old||old->ticket.phase==tr::Phase::Approach))
            out.floor_=floorWitness(field,packet,pawn,cap,*ground,binding);
        stage("hang_moving_sweep");
        if(out.moving_.sweepAtFrame(cap,center,hang)!=tr::Availability::Valid)return {};
        stage("hang_terrain_sweep");
        if(out.terrainClear(hang)!=tr::Availability::Valid)return {};
        stage("ready");
        return out;
    }
    std::optional<AcceptedTraversalFrame> accept(const tr::ActionStep& step,const char** failure=nullptr)const{
        auto stage=[&](const char* s){if(failure)*failure=s;};
        stage("action_step");
        if(step.status!=tr::ActionStatus::Ready||step.recover||step.drive.status!=tr::DriveStatus::Ready||
           !samePlan(step.next.ticket.plan))return {};
        stage("definition");
        auto exact=step.next;exact.definition=action_.definition;
        if(!sameAction(exact,step.next))return {};
        stage("drive_anchor");
        auto drive=step.drive.command;
        if(!sameAnchor(drive.anchor,evidence_.anchor)||drive.receipt!=view_.receipt)return {};
        auto wanted=drive.relativeVelocity;
        if(drive.mode==tr::DriveMode::Grip)wanted=wanted+(hang_-center_)*drive.limits.gripGainPerS;
        const double speed=std::hypot(wanted.x,wanted.z);
        if(!std::isfinite(speed))return {};
        if(speed>drive.limits.maxSpeedCmS)wanted=wanted*(drive.limits.maxSpeedCmS/speed);
        auto delta=wanted*(1./60.);
        const auto& fieldView=field_.field->view();
        const auto& geometry=field_.field->geometry();
        auto terrainClearDelta=[&](tr::Vec2 movement){return terrainClear(center_+movement);};
        stage("intended_terrain_sweep");
        auto terrain=terrainClearDelta(delta);
        // Original ground Mantle may first request inward floor motion.
        // Reuse the already verified AST ground contact projection; only
        // a real canonical upward floor can remove the downward component.
        // No projection onto a native obstacle, no clearance bypass, and
        // no relaxation for airborne Body Catch or attached Grip.
        if(terrain==tr::Availability::Removed&&target_.ref.source==tr::Source::POI&&
           drive.mode==tr::DriveMode::Supported&&step.next.ticket.phase==tr::Phase::Approach&&
           (action_.definition.asset==1||action_.definition.asset==2)&&delta.z<0.){
            const int side=action_.definition.id%2?1:-1;
            const auto floor=tr::constrainGroundApproach(fieldView,cap_,geometry,center_,delta,
                {evidence_.anchor.x,evidence_.anchor.z},side);
            // At a proven current floor, only remove inward Z. Still sweep
            // the entire tangent against all terrain and moving obstacles.
            const tr::Vec2 tangent{delta.x,0.};
            if((floor_|| (floor.status==tr::Availability::Valid&&floor.blocked==2&&
                floor.delta.x==delta.x&&floor.delta.z==0.))&&terrainClearDelta(tangent)==tr::Availability::Valid){
                delta=tangent;
                drive.relativeVelocity=delta*60.;
                terrain=tr::Availability::Valid;
            }
        }
        if(terrain!=tr::Availability::Valid)return {};
        stage("intended_moving_sweep");
        if(moving_.sweepAtFrame(cap_,center_,center_+delta)!=tr::Availability::Valid)return {};
        stage("native_binding");
        AcceptedTraversalFrame frame{step.next,NativeTraversalDrive{drive,target_.body,
            {float(target_.localAnchor.x),float(target_.localAnchor.z)}}};
        if(target_.ref.source==tr::Source::POI){
            const auto it=std::find_if(moving_.bindings.begin(),moving_.bindings.end(),[&](const auto& b){
                return sameRef(b.ref,target_.ref)&&b.body==target_.body&&b.capabilities==4&&
                    b.normal.x==0.&&b.normal.z==1.;
            });
            if(it==moving_.bindings.end())return {};
            frame.drive->poi=NativePOIMotorBinding(drive,target_.body,frame.drive->localAnchor,it->half);
        }
        if(!validAcceptedTraversal(frame,pawn_,view_.tick))return {};
        stage("ready");return frame;
    }
};
// Compare the exact material footprint of the complete capsule/hand
// corridor and the actual support AABB. A nearby edit is conservatively
// denied even if the remaining silhouette happens to look equivalent.
// The extra single-step motion margin comes from the admitted definition,
// not a new movement parameter.
inline bool unchangedNativeGripFootprint(const j::BoundLease& old,const j::BoundLease& next,
        tr::Vec2 center,tr::Vec2 hang,const tr::Anchor& anchor,const topology::Body& support,
        const tr::CapsuleProfile& cap,double motionMargin){
    if(!old||!next||!old->finalRoot||!next->finalRoot||
       !center.finite()||!hang.finite()||!anchor.valid()||!cap.valid()||
       !std::isfinite(motionMargin)||motionMargin<0||motionMargin>100)return false;
    const auto& cfg=old->finalRoot->config();const auto& nc=next->finalRoot->config();
    if(cfg.side!=nc.side||cfg.cellCmNumerator!=nc.cellCmNumerator||
       cfg.cellCmDenominator!=nc.cellCmDenominator||!cfg.cellCmDenominator||
       old->id.content.origin!=next->id.content.origin||
       &old->finalRoot->registry()!=&next->finalRoot->registry())return false;
    const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    if(cell<=0||!std::isfinite(cell))return false;
    const double c=std::abs(std::cos(support.pose.angle)),s=std::abs(std::sin(support.pose.angle));
    const double hx=c*support.half.x+s*support.half.z,hz=s*support.half.x+c*support.half.z;
    const double pad=motionMargin+cell;
    const double loX=std::min({center.x-cap.radiusCm,hang.x-cap.radiusCm,anchor.x,support.pose.p.x-hx})-pad;
    const double hiX=std::max({center.x+cap.radiusCm,hang.x+cap.radiusCm,anchor.x,support.pose.p.x+hx})+pad;
    const double loZ=std::min({center.z-cap.halfHeightCm,hang.z-cap.halfHeightCm,anchor.z,support.pose.p.z-hz})-pad;
    const double hiZ=std::max({center.z+cap.halfHeightCm,hang.z+cap.halfHeightCm,anchor.z,support.pose.p.z+hz})+pad;
    if(!std::isfinite(loX)||!std::isfinite(hiX)||!std::isfinite(loZ)||!std::isfinite(hiZ)||
       loX/cell<INT32_MIN||loZ/cell<INT32_MIN||hiX/cell>INT32_MAX-1||hiZ/cell>INT32_MAX-1)return false;
    const int64_t x0=int64_t(std::floor(loX/cell)),x1=int64_t(std::floor(hiX/cell));
    const int64_t z0=int64_t(std::floor(loZ/cell)),z1=int64_t(std::floor(hiZ/cell));
    if(x1<x0||z1<z0||x1-x0>=65536||z1-z0>=65536||(x1-x0+1)*(z1-z0+1)>65536)return false;
    const auto& origin=old->id.content.origin;
    for(int64_t z=z0;z<=z1;++z)for(int64_t x=x0;x<=x1;++x){
        const auto a=f::offset(f::Address{origin.chunk,0,0},int32_t(x),int32_t(z),cfg.side);
        if(!a)return false;
        const auto read=[&](const j::Root& root)->std::optional<f::MaterialId>{
            const auto it=root->chunks().find(a->chunk);
            if(it==root->chunks().end()||!it->second||!root->derivedReady(a->chunk))return {};
            const auto m=it->second->at(a->x,a->z);
            return root->registry().find(m)?std::optional<f::MaterialId>(m):std::nullopt;
        };
        const auto before=read(old->finalRoot),after=read(next->finalRoot);
        if(!before||!after||*before!=*after)return false;
    }
    return true;
}
inline std::optional<NativeGripCutoverProof> NativeGripCutoverProof::prove(
        const TerrainActionDependency& offer,const Definition& trusted,const GeometryClosure& oldClosure,
        const GeometryClosure& nextClosure,const ObjectAdmission& contract,const wire::Packet& completed,
        const Roster& roster,uint64_t recipient,Key pawn,const std::function<bool(Key)>& binding){
    namespace N=pwg::field::traversal32;
    const auto old=oldClosure.bound(),next=nextClosure.bound();
    if(!offer.nativeFront||!old||!next||!oldClosure.matches(completed)||!binding||
       !contract.descriptor(completed,roster,recipient)||!nativeFrontDefinition(trusted)||
       offer.nativeFront->activation!=old->id||completed.seed.frame!=next->id.completedDomainTick||
       completed.seed.frame==UINT64_MAX||next->id.activationTick!=completed.seed.frame+1||
       next->id.content.baseTx!=old->id.content.nextTx||
       old->id.content.geometryRevision==UINT64_MAX||next->id.content.geometryRevision!=old->id.content.geometryRevision+1||
       next->id.content.origin!=old->id.content.origin||
       next->id.content.request.fieldEpoch!=old->id.content.request.fieldEpoch||
       next->id.content.request.world!=old->id.content.request.world||
       next->id.content.request.domainEpoch!=old->id.content.request.domainEpoch||
       next->source->base!=old->finalRoot||next->id.nativeOutputFrame<=old->id.nativeOutputFrame||
       oldClosure.transportProfile()!=wire::transport::Profile::Scaled||nextClosure.transportProfile()!=oldClosure.transportProfile())return {};
    const auto tick=completed.seed.frame;
    const auto member=std::find_if(completed.seed.members.begin(),completed.seed.members.end(),[&](const auto& m){return m.capsule==pawn;});
    if(member==completed.seed.members.end()||!member->action)return {};
    const auto& held=*member->action;
    if(!validActionState(held,pawn,tick)||!held.ticket.active||held.suspended||
       held.ticket.phase!=tr::Phase::Attached||held.ticket.held!=tr::bit(tr::Role::Front)||
       held.ticket.plan.predecessor||tick+1>=offer.expires)return {};
    const auto body=std::find_if(completed.seed.bodies.begin(),completed.seed.bodies.end(),[&](const auto& b){return b.key==pawn;});
    const auto support=std::find_if(completed.seed.bodies.begin(),completed.seed.bodies.end(),[&](const auto& b){return b.key==offer.nativeFront->body;});
    if(body==completed.seed.bodies.end()||support==completed.seed.bodies.end()||
       body->shape!=topology::Shape::Capsule||
       (support->shape!=topology::Shape::Box&&support->shape!=topology::Shape::StaticBox))return {};
    const tr::Vec2 center{body->pose.p.x,body->pose.p.z};
    const tr::FeatureCoverage coverage{{center.x-300,center.z-300},{center.x+300,center.z+300}};
    const tr::CapsuleProfile cap{offer.profile,body->half.x,body->half.z,.01};
    const auto materials=[](const f::Material& m){return m.solid?uint64_t(m.traversal):0;};
    const auto field=N::seedField({old,oldClosure.stamp(),tick},old,completed.seed,pawn,offer.scope,cap,coverage,materials,binding);
    const auto frame=NativeFrontStep::prepare(offer,trusted,oldClosure,contract,completed,roster,recipient,pawn,field,coverage,&held,binding);
    if(!frame)return {};
    auto rebound=offer;rebound.nativeFront->activation=next->id;
    const auto plan=bindNativeFront(rebound,trusted,nextClosure,true);
    if(!plan)return {};
    auto exact=held;exact.ticket.plan=plan->plan;exact.definition=plan->definition;
    if(!sameAction(exact,held))return {};
    const auto& limits=held.definition.limits[unsigned(tr::Phase::Attached)];
    const double margin=(limits.maxSpeedCmS+std::hypot(frame->anchor().vx,frame->anchor().vz))/60.;
    if(!unchangedNativeGripFootprint(old,next,center,frame->hang(),frame->anchor(),*support,cap,margin))return {};
    const tr::View view{offer.scope,tick+1,offer.profile,next->id.content.job,true};
    const auto newField=tr::BoundFieldTraversal::build(view,next,next,tick+1,coverage,materials);
    if(!newField||tr::sweepCapsulePath(view,cap,{{center,0},{frame->hang(),0}},newField->geometry(),1).evidence.status!=tr::Availability::Valid)return {};
    return NativeGripCutoverProof(offer,std::move(rebound),held,pawn,frame->anchor(),support->half);
}
}
