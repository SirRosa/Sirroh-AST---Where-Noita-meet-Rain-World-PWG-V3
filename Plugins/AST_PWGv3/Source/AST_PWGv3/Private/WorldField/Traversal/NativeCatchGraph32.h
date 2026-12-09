// GP040 C18: bounded, directed, frame-local native Catch/Mantle candidates.
// Reuse the terrain graph's dirty envelope/halo dependencies. The graph
// is a value, not a second authority, history owner, cache or solver.
#pragma once
#include "NativeDependencyAdmission32.h"
#include "Traversal/LocalDropGraph.h"

namespace d32::terrain::j3::traversalwire {
class NativeCatchGraph final {
public:
    enum class Kind:uint8_t{Air,Hang,Stand};
    struct Node{
        Kind kind;
        tr::Vec2 center;
        std::optional<NativeActionTarget32> target;
        std::optional<pwg::field::traversal32::NativeMantleMeasure> mantle{};
    };
    struct Edge{
        size_t from=0,to=0;
        tr::Anchor anchor;
        tr::Bounds2 footprint;
        std::vector<j::OwnerManifest> dependencies;
    };
private:
    j::ActivationId activation_;
    tr::Scope scope_;
    Definition row_;
    uint64_t frame_=0;
    Key pawn_,ground_;
    std::vector<topology::Body> bodies_;
    std::vector<topology::NativeObjectOwnerRecord> owners_;
    std::vector<ObjectAdmission::POIFeature> poi_;
    std::vector<Node> nodes_;
    std::vector<Edge> edges_;
    NativeCatchGraph()=default;
    static bool sameBody(const topology::Body& a,const topology::Body& b){
        return a.key==b.key&&a.shape==b.shape&&wire::eq(a.half,b.half)&&a.mass==b.mass&&
            a.friction==b.friction&&a.lock==b.lock&&a.noContacts==b.noContacts&&
            wire::eq(a.pose.p,b.pose.p)&&wire::eq(a.pose.v,b.pose.v)&&
            a.pose.angle==b.pose.angle&&a.pose.omega==b.pose.omega;
    }
    static bool samePOI(const ObjectAdmission::POIFeature& a,const ObjectAdmission::POIFeature& b){
        return a.instanceId==b.instanceId&&a.localId==b.localId&&sameRef(a.ref,b.ref)&&a.body==b.body&&
            a.shapeRevision==b.shapeRevision&&a.capabilities==b.capabilities&&sameVec(a.a,b.a)&&
            sameVec(a.b,b.b)&&sameVec(a.normal,b.normal)&&bool(a.lane)==bool(b.lane)&&
            (!a.lane||(a.lane->componentId==b.lane->componentId&&a.lane->kind==b.lane->kind&&
                a.lane->style==b.lane->style&&sameVec(a.lane->authoredPoint,b.lane->authoredPoint)));
    }
    static bool sameTarget(const NativeActionTarget32& a,const NativeActionTarget32& b){
        return a.activation==b.activation&&sameRef(a.ref,b.ref)&&a.body==b.body&&
            a.shapeRevision==b.shapeRevision&&a.capabilities==b.capabilities&&sameVec(a.localAnchor,b.localAnchor);
    }
public:
    const auto& nodes()const{return nodes_;}
    const auto& edges()const{return edges_;}
    uint64_t profile()const{return row_.action.profile;}
    // Called with actual admitted local packet and shape-matched AST row.
    // Existing air probe (70/20cm, 50cm radius, upward normal .99)
    // and ground trace envelope use their own directed source states.
    // POI Mantle requires an actual caller-proven ground contact.
    static std::optional<NativeCatchGraph> build(const Definition& row,
        const GeometryClosure& closure,const ObjectAdmission& contract,const wire::Packet& packet,
        const Roster& roster,uint64_t recipient,
        const pwg::field::traversal32::FieldFrame& field,tr::FeatureCoverage coverage,
        const std::function<bool(Key)>& binding,Key ground={}){
        namespace N=pwg::field::traversal32;
        if(!nativeFrontDefinition(row)||!field.field||field.field->lease()!=closure.bound()||
           !closure.matches(packet)||!contract.descriptor(packet,roster,recipient)||!binding)return {};
        const auto& v=field.field->view();
        if(!v.coherent||v.tick!=packet.seed.frame||v.profile!=row.action.profile||
           v.receipt!=closure.bound()->id.content.job)return {};
        const auto m=std::find_if(roster.begin(),roster.end(),[&](const auto& x){
            return x.player==v.scope.pawn&&x.generation==v.scope.pawnEpoch&&x.capsule.epoch==v.scope.domainEpoch;});
        if(m==roster.end())return {};
        const auto member=std::find_if(packet.seed.members.begin(),packet.seed.members.end(),[&](const auto& x){
            return x.capsule==m->capsule&&!x.rig;});
        if(member==packet.seed.members.end()||(member->action&&member->action->ticket.active))return {};
        const tr::CapsuleProfile cap{v.profile,m->radius,m->half,.01};
        if(!cap.valid()||!field.capsuleCenter.finite())return {};
        const auto offset=row.action.gripOffsets[unsigned(tr::Phase::Attached)];
        const int side=row.action.id%2?1:-1;
        if(side*offset.x<=cap.radiusCm||offset.z>=0)return {};
        std::vector<N::NativeObjectOwnerRecord> records;records.reserve(contract.objects.size());
        for(const auto& item:contract.objects)records.push_back(item.owner);
        const auto inventory=N::nativeObjectInventory(packet.seed,contract);
        const auto moving=inventory?N::movingFrame(field,packet.seed,m->capsule,coverage,*inventory,true,binding):std::nullopt;
        if(!moving)return {};
        NativeCatchGraph g;g.activation_=closure.bound()->id;g.scope_=v.scope;g.row_=row;
        g.frame_=packet.seed.frame;g.pawn_=m->capsule;g.bodies_=packet.seed.bodies;g.owners_=std::move(records);
        const auto center=field.capsuleCenter;
        const bool mantle=row.action.asset==1||row.action.asset==2;
        if(mantle){
            if(!ground.id||ground.epoch!=packet.seed.epoch||ground==m->capsule||!binding(ground)||
               (std::none_of(packet.seed.segments.begin(),packet.seed.segments.end(),[&](const auto& x){return x.key==ground;})&&
                std::none_of(packet.seed.bodies.begin(),packet.seed.bodies.end(),[&](const auto& x){return x.key==ground&&!x.noContacts;})))return {};
            g.ground_=ground;g.poi_=contract.poiFeatures;
        }else if(ground.id)return {};
        g.nodes_.push_back({mantle?Kind::Stand:Kind::Air,center,{},{}});
        const tr::Vec2 probe{center.x-70*side,center.z+20};
        for(const auto& item:moving->bindings){
            if(mantle){
                if(item.ref.source!=tr::Source::POI||item.body==ground||item.capabilities!=4)continue;
                const auto* poi=contract.poiFeature(item.ref);
                const auto local=moving->support(item.ref,v);if(!local||!poi)continue;
                const NativeActionTarget32 target{g.activation_,item.ref,local->first,
                    poi->shapeRevision,item.capabilities,local->second};
                const auto measure=N::nativeMantleMeasure(target,contract,packet,*moving,v.scope,v.profile,
                    center,cap.halfHeightCm,side);
                if(!measure)continue;
                const auto capsule=std::find_if(packet.seed.bodies.begin(),packet.seed.bodies.end(),
                    [&](const auto& x){return x.key==m->capsule;});
                if(capsule==packet.seed.bodies.end())return {};
                const double reach=75.+225.*std::clamp(std::abs(double(capsule->pose.v.x))/375.,0.,1.);
                const auto& a=measure->front;const auto& back=measure->back;
                const double end=center.x-side*reach;
                const double dx=a.x-std::clamp(a.x,std::min(center.x,end),std::max(center.x,end));
                const double dz=a.z-std::clamp(a.z,center.z-35.,center.z+135.);
                if(std::hypot(dx,dz)>35.)continue;
                const auto relative=tr::nativeRelativeOffset(a,offset);
                const tr::Vec2 hang{a.x+relative.x,a.z+relative.z};
                if(std::hypot(hang.x-center.x,hang.z-center.z)>120.||
                   moving->sweepAtFrame(cap,center,hang)!=tr::Availability::Valid||
                   tr::sweepCapsulePath(v,cap,{{center,0},{hang,0}},field.field->geometry(),1).evidence.status!=tr::Availability::Valid)continue;
                const tr::Vec2 frontPoint{a.x,a.z},backPoint{back.x,back.z};
                auto envelope=tr::joinBounds(tr::capsuleEnvelope(center,hang,cap),{frontPoint,frontPoint});
                envelope=tr::joinBounds(envelope,{backPoint,backPoint});
                auto deps=tr::graphDependencies(*field.field,envelope);if(!deps)return {};
                const size_t to=g.nodes_.size();
                g.nodes_.push_back({Kind::Hang,hang,target,*measure});
                g.edges_.push_back({0,to,a,envelope,std::move(*deps)});
                continue;
            }
            if(item.ref.source!=tr::Source::Body||item.ref.feature!=1||!(item.capabilities&uint64_t(1)))continue;
            auto ref=item.ref;ref.parameter=side>0?1.:0.;
            const auto local=moving->support(ref,v);
            if(!local)continue;
            const NativeActionTarget32 target{g.activation_,ref,local->first,ref.bundle,item.capabilities,local->second};
            const auto e=N::historicalNativeTarget(target,contract,packet,*moving,v.scope,v.profile);
            if(!e||e->anchor.nz<.99||std::hypot(e->anchor.x-probe.x,e->anchor.z-probe.z)>50.||
               side*(center.x-e->anchor.x)<=0)continue;
            const auto style=N::nativeCatchStyle(field,*moving,target,cap.halfHeightCm,side);
            if(!style||row.action.asset!=uint64_t(94+*style))continue;
            const auto relative=tr::nativeRelativeOffset(e->anchor,offset);
            const tr::Vec2 hang{e->anchor.x+relative.x,e->anchor.z+relative.z};
            if(std::hypot(hang.x-center.x,hang.z-center.z)>120.||
               moving->sweepAtFrame(cap,center,hang)!=tr::Availability::Valid||
               tr::sweepCapsulePath(v,cap,{{center,0},{hang,0}},field.field->geometry(),1).evidence.status!=tr::Availability::Valid)continue;
            // Include the actual classification foot probe as well as the
            // swept capsule footprint. Owners + their halo stamps are dirty hints.
            const tr::Vec2 foot{e->anchor.x-side,e->anchor.z-cap.halfHeightCm};
            const auto envelope=tr::joinBounds(tr::capsuleEnvelope(center,hang,cap),{foot,foot});
            auto deps=tr::graphDependencies(*field.field,envelope);if(!deps)return {};
            const size_t to=g.nodes_.size();
            g.nodes_.push_back({Kind::Hang,hang,target});
            g.edges_.push_back({0,to,e->anchor,envelope,std::move(*deps)});
        }
        return g;
    }
    // Same-field but next-tick or same-tick corrected body poses require
    // re-query. Geometry mutation checks the existing exact halo dependency
    // before comparing activation; unrelated mutations still need rebind.
    tr::GraphFreshness freshness(size_t i,const GeometryClosure& closure,const ObjectAdmission& contract,
        const wire::Packet& packet,const Roster& roster,uint64_t recipient,
        const pwg::field::traversal32::FieldFrame& field,Key ground={})const{
        using G=tr::GraphFreshness;
        if(ground!=ground_)return G::NeedsRecheck;
        if(i>=edges_.size()||!field.field||field.field->lease()!=closure.bound()||
           !closure.matches(packet)||!contract.descriptor(packet,roster,recipient))return G::Unavailable;
        const auto& next=closure.bound()->id;const auto& v=field.field->view();
        if(!v.coherent||v.scope!=scope_||v.profile!=profile()||v.tick!=packet.seed.frame||
           v.receipt!=next.content.job||packet.seed.frame<frame_||
           next.content.request.world!=activation_.content.request.world||
           next.content.request.fieldEpoch!=activation_.content.request.fieldEpoch||
           next.content.request.domainEpoch!=activation_.content.request.domainEpoch||
           next.content.origin!=activation_.content.origin||next.content.nextTx<activation_.content.nextTx)return G::Unavailable;
        for(const auto& dep:edges_[i].dependencies){
            const auto& all=closure.bound()->source->owners;
            const auto now=std::find_if(all.begin(),all.end(),[&](const auto& x){return x.key==dep.key;});
            if(now==all.end()||now->owner!=dep.owner||now->halo!=dep.halo)return G::Dirty;
        }
        if(packet.seed.objectOwners!=owners_)return G::Dirty;
        if(ground_.id&&(contract.poiFeatures.size()!=poi_.size()||
           !std::equal(poi_.begin(),poi_.end(),contract.poiFeatures.begin(),samePOI)))return G::Dirty;
        const auto m=std::find_if(packet.seed.members.begin(),packet.seed.members.end(),[&](const auto& x){
            return x.capsule==pawn_&&x.player==scope_.pawn&&x.generation==scope_.pawnEpoch&&!x.rig;});
        if(m==packet.seed.members.end())return G::Unavailable;
        if(next!=activation_||packet.seed.frame!=frame_||(m->action&&m->action->ticket.active)||
           !sameVec(nodes_.front().center,field.capsuleCenter)||
           packet.seed.bodies.size()!=bodies_.size()||
           !std::equal(bodies_.begin(),bodies_.end(),packet.seed.bodies.begin(),sameBody))return G::NeedsRecheck;
        return G::Current;
    }
    // Exact graph edge is still only a route candidate. The existing
    // witness independently rechecks owner, full clearance, canonical
    // dependency/clip and exact frame before it can enter the ACK queue.
    std::optional<NativeFrontWitness> witness(size_t i,const TerrainActionDependency& offer,
        const GeometryClosure& closure,const ObjectAdmission& contract,const wire::Packet& packet,
        const Roster& roster,uint64_t recipient,const pwg::field::traversal32::FieldFrame& field,
        tr::FeatureCoverage coverage,const std::function<bool(Key)>& binding,Key ground={})const{
        if(freshness(i,closure,contract,packet,roster,recipient,field,ground)!=tr::GraphFreshness::Current||
           !offer.nativeFront||offer.scope!=scope_)return {};
        const auto& target=nodes_[edges_[i].to].target;
        if(!target||!sameTarget(*offer.nativeFront,*target))return {};
        return NativeFrontWitness::prove(offer,row_,closure,contract,packet,roster,recipient,field,coverage,binding);
    }
};
}
