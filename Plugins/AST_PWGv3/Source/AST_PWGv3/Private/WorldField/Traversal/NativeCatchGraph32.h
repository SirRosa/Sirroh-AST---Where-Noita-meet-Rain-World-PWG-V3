// GP040 C18: bounded, directed, frame-local native Catch candidates.
// Reuse the terrain graph's dirty envelope/halo dependencies. The graph
// is a value, not a second authority, history owner, cache or solver.
#pragma once
#include "NativeDependencyAdmission32.h"
#include "Traversal/LocalDropGraph.h"

namespace d32::terrain::j3::traversalwire {
class NativeCatchGraph final {
public:
    enum class Kind:uint8_t{Air,Hang};
    struct Node{
        Kind kind;
        tr::Vec2 center;
        std::optional<NativeActionTarget32> target;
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
    Key pawn_;
    std::vector<topology::Body> bodies_;
    std::vector<topology::NativeObjectOwnerRecord> owners_;
    std::vector<Node> nodes_;
    std::vector<Edge> edges_;
    NativeCatchGraph()=default;
    static bool sameBody(const topology::Body& a,const topology::Body& b){
        return a.key==b.key&&a.shape==b.shape&&wire::eq(a.half,b.half)&&a.mass==b.mass&&
            a.friction==b.friction&&a.lock==b.lock&&a.noContacts==b.noContacts&&
            wire::eq(a.pose.p,b.pose.p)&&wire::eq(a.pose.v,b.pose.v)&&
            a.pose.angle==b.pose.angle&&a.pose.omega==b.pose.omega;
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
    // The existing air probe (70/20cm, 50cm radius, upward normal .99)
    // is preserved, rather than inventing a graph traversal envelope.
    static std::optional<NativeCatchGraph> build(const Definition& row,
        const GeometryClosure& closure,const ObjectAdmission& contract,const wire::Packet& packet,
        const Roster& roster,uint64_t recipient,
        const pwg::field::traversal32::FieldFrame& field,tr::FeatureCoverage coverage,
        const std::function<bool(Key)>& binding){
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
        g.nodes_.push_back({Kind::Air,center,{}});
        const tr::Vec2 probe{center.x-70*side,center.z+20};
        for(const auto& item:moving->bindings){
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
            const tr::Vec2 hang{e->anchor.x+offset.x,e->anchor.z+offset.z};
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
        const pwg::field::traversal32::FieldFrame& field)const{
        using G=tr::GraphFreshness;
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
        tr::FeatureCoverage coverage,const std::function<bool(Key)>& binding)const{
        if(freshness(i,closure,contract,packet,roster,recipient,field)!=tr::GraphFreshness::Current||
           !offer.nativeFront||offer.scope!=scope_)return {};
        const auto& target=nodes_[edges_[i].to].target;
        if(!target||!sameTarget(*offer.nativeFront,*target))return {};
        return NativeFrontWitness::prove(offer,row_,closure,contract,packet,roster,recipient,field,coverage,binding);
    }
};
}
