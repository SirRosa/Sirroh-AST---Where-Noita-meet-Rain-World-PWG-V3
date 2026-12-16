#pragma once
#include "Traversal/LedgeCapability.h"
namespace pwg::traversal {
// C18 local directed candidate graph. Value-only: no new history, actor,
// component, gameplay authority, persistent root, or second field store.
// An interval is a valid standing range; a particular action still has
// an exact launch parameter. Hang is a degenerate interval at a corner.
// Air is an exact current capsule sample, with no terrain feature.
enum class LocalNodeKind:uint8_t {Stand,Hang,Air};
struct LocalNode {
    LocalNodeKind kind=LocalNodeKind::Stand;
    TerrainTargetDescriptor feature;
    uint64_t first=0,last=0;
    Vec2 centerA,centerB;
    std::vector<j1::OwnerManifest> dependencies;
};
struct LocalDropEdge {
    size_t from=0,to=0;
    Vec2 launch,terminal;
    Bounds2 geometryEnvelope;
    std::vector<j1::OwnerManifest> dependencies;
};
struct StandSample {TerrainTargetDescriptor support;Vec2 center;};
enum class GraphFreshness:uint8_t {Current,NeedsRecheck,Dirty,Unavailable};
inline bool sameFeature(const TerrainTargetDescriptor& a,const TerrainTargetDescriptor& b){
    return a.activation==b.activation&&a.feature==b.feature&&equalRun(a.run,b.run);
}
inline Bounds2 capsuleEnvelope(Vec2 a,Vec2 b,const CapsuleProfile& capsule){
    return {{std::min(a.x,b.x)-capsule.radiusCm,std::min(a.z,b.z)-capsule.halfHeightCm},
            {std::max(a.x,b.x)+capsule.radiusCm,std::max(a.z,b.z)+capsule.halfHeightCm}};
}
inline Bounds2 joinBounds(Bounds2 a,Bounds2 b){
    return {{std::min(a.min.x,b.min.x),std::min(a.min.z,b.min.z)},
            {std::max(a.max.x,b.max.x),std::max(a.max.z,b.max.z)}};
}
// Local dependency closure (owner + actual nine halo stamps) of a geometry
// footprint. This is a conservative dirty hint, NEVER a rebind proof.
inline std::optional<std::vector<j1::OwnerManifest>> graphDependencies(
    const BoundFieldTraversal& frame,const Bounds2& bounds){
    if(frame.geometry().coverage(bounds,frame.view())!=Availability::Valid)return {};
    const auto& lease=frame.lease();
    const auto& cfg=lease->finalRoot->config();
    const auto& origin=lease->id.content.origin;
    const double cm=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    std::vector<j1::OwnerManifest> result;
    for(const auto& o:lease->source->owners){
        const auto x=field::relativeAxis(o.key.x,origin.chunk.x,0,cfg.side,origin.radius);
        const auto z=field::relativeAxis(o.key.z,origin.chunk.z,0,cfg.side,origin.radius);
        if(!x||!z)return {};
        if(double(*x+cfg.side)*cm<bounds.min.x||double(*x)*cm>bounds.max.x||
           double(*z+cfg.side)*cm<bounds.min.z||double(*z)*cm>bounds.max.z)continue;
        result.push_back(o);
    }
    return result.empty()?std::nullopt:std::optional<std::vector<j1::OwnerManifest>>(std::move(result));
}
inline bool addFeatureDependency(const BoundFieldTraversal& frame,const TerrainTargetDescriptor& feature,std::vector<j1::OwnerManifest>& deps){
    const auto& owners=frame.lease()->source->owners;
    auto owner=std::find_if(owners.begin(),owners.end(),[&](const auto& o){return o.key==feature.feature.owner&&o.halo==feature.feature.halo;});
    if(owner==owners.end())return false;
    if(std::none_of(deps.begin(),deps.end(),[&](const auto& o){return o.key==owner->key;}))deps.push_back(*owner);
    return true;
}
inline void addGraphDependencies(std::vector<j1::OwnerManifest>& dest,const std::vector<j1::OwnerManifest>& src){
    for(const auto& o:src)if(std::none_of(dest.begin(),dest.end(),[&](const auto& x){return x.key==o.key;}))
        dest.push_back(o);
    std::sort(dest.begin(),dest.end(),[](const auto& a,const auto& b){return a.key<b.key;});
}
// Shape-only local node: no action eligibility, gait transition or native
// admission is implied. Callers must bind the actual current capsule first.
inline std::optional<LocalNode> localStandNode(const BoundFieldTraversal& frame,
    const CapsuleProfile& capsule,const StandSample& s){
    if(!capsule.valid()||capsule.revision!=frame.view().profile)return {};
    const auto& v=frame.view();const auto& geom=frame.geometry();
    const auto a=frame.resolve(s.support);
    if(a.status!=Availability::Valid||a.anchor.nz!=1.||!s.center.finite()||
       std::abs(s.center.x-a.anchor.x)>1.e-5||
       std::abs(s.center.z-capsule.halfHeightCm-a.anchor.z)>capsule.contactToleranceCm||
       s.support.run.direction!=2||s.support.run.a.z!=s.support.run.b.z)return {};
    auto right=s.support,left=s.support;right.parameter=0;left.parameter=ParameterOne;
    const auto er=frame.resolve(right),el=frame.resolve(left);
    if(er.status!=Availability::Valid||el.status!=Availability::Valid||
       er.anchor.z!=el.anchor.z||er.anchor.x<=el.anchor.x)return {};
    const double lo=el.anchor.x+capsule.radiusCm,hi=er.anchor.x-capsule.radiusCm;
    if(s.center.x<lo||s.center.x>hi)return {};
    const auto clear=[&](Vec2 from,Vec2 to){
        return sweepCapsulePath(v,capsule,{{from,0},{to,0}},geom,1).evidence.status;
    };
    if(clear(s.center,s.center)!=Availability::Valid)return {};
    // Use the entire uninterrupted run only when the full upright
    // capsule sweep is clear; otherwise retain the exact sampled point.
    LocalNode n{LocalNodeKind::Stand,s.support,s.support.parameter,s.support.parameter,s.center,s.center,{}};
    const Vec2 start{hi,s.center.z},end{lo,s.center.z};
    if(clear(start,end)==Availability::Valid){
        const auto length=er.anchor.x-el.anchor.x;
        const auto u=encodeParameter((er.anchor.x-hi)/length),w=encodeParameter((er.anchor.x-lo)/length);
        if(!u||!w||*u>*w)return {};
        // Round inward, never expand support beyond the capsule margin.
        n.first=*u;n.last=*w;
        while(er.anchor.x-length*decodeParameter(n.first)>hi&&n.first<n.last)++n.first;
        while(er.anchor.x-length*decodeParameter(n.last)<lo&&n.last>n.first)--n.last;
        n.centerA={er.anchor.x-length*decodeParameter(n.first),s.center.z};
        n.centerB={er.anchor.x-length*decodeParameter(n.last),s.center.z};
    }
    const auto deps=graphDependencies(frame,capsuleEnvelope(n.centerA,n.centerB,capsule));
    if(!deps)return {};
    n.dependencies=*deps;
    if(!addFeatureDependency(frame,n.feature,n.dependencies))return {};
    return n;
}
class LocalDropGraph {
    j1::ActivationId activation_;
    Scope scope_;
    LedgeCapability row_;
    std::vector<LocalNode> nodes_;
    std::vector<LocalDropEdge> edges_;
    LocalDropGraph()=default;
    GraphFreshness freshness(const BoundFieldTraversal& frame,const std::vector<j1::OwnerManifest>& deps)const{
        const auto& lease=frame.lease();
        if(!lease||frame.view().profile!=row_.capsule.revision||frame.view().scope!=scope_||
           lease->id.content.request.world!=activation_.content.request.world||
           lease->id.content.request.fieldEpoch!=activation_.content.request.fieldEpoch||
           lease->id.content.request.domainEpoch!=activation_.content.request.domainEpoch||
           lease->id.content.origin!=activation_.content.origin||
           lease->id.content.nextTx<activation_.content.nextTx)return GraphFreshness::Unavailable;
        for(const auto& dep:deps){
            const auto& owners=lease->source->owners;
            auto next=std::find_if(owners.begin(),owners.end(),[&](const auto& o){return o.key==dep.key;});
            if(next==owners.end()||next->owner!=dep.owner||next->halo!=dep.halo)return GraphFreshness::Dirty;
        }
        // Unchanged dependencies are not permission to substitute a new
        // ActivationId. Rebuild the affected query on the exact new lease.
        return lease->id==activation_?GraphFreshness::Current:GraphFreshness::NeedsRecheck;
    }
    static std::optional<LocalNode> standNode(const BoundFieldTraversal& frame,
        const LedgeCapability& row,const StandSample& s){return localStandNode(frame,row.capsule,s);}
public:
    const auto& nodes()const{return nodes_;}
    const auto& edges()const{return edges_;}
    const LedgeCapability& capability()const{return row_;}
    GraphFreshness nodeFreshness(size_t i,const BoundFieldTraversal& frame)const{
        return i<nodes_.size()?freshness(frame,nodes_[i].dependencies):GraphFreshness::Unavailable;
    }
    GraphFreshness edgeFreshness(size_t i,const BoundFieldTraversal& frame)const{
        return i<edges_.size()?freshness(frame,edges_[i].dependencies):GraphFreshness::Unavailable;
    }
    // Explicit, bounded stand samples; no unbounded all-pairs or guessed
    // input/chooser. For now only the real 78/79 contract contributes edges.
    static std::optional<LocalDropGraph> build(const BoundFieldTraversal& frame,
        const LedgeCapability& row,const std::vector<StandSample>& sources,size_t budget=128){
        if(!row.valid()||!nativeLowerDropAsset(row.definition.asset)||
           row.capsule.revision!=frame.view().profile||!budget||budget>128||sources.size()>budget)return {};
        LocalDropGraph out;out.activation_=frame.lease()->id;out.scope_=frame.view().scope;out.row_=row;
        for(const auto& s:sources){
            auto stand=standNode(frame,row,s);if(!stand)return {};
            const size_t from=out.nodes_.size();out.nodes_.push_back(*stand);
            const auto ground=frame.resolve(s.support);
            auto q=lowerDropGeometry(frame,row,s.center,ground.anchor.z);
            if(q.status==Availability::Removed)continue;
            if(q.status!=Availability::Valid||!q.target)return {};
            const auto& t=*q.target;
            // Runtime requires the same installed support feature, not just
            // another ledge with the same height. No seam identity guessing.
            if(!sameFeature(s.support,t.descriptor))continue;
            if(!(t.hangCenter.z<s.center.z))return {};
            LocalNode hang{LocalNodeKind::Hang,t.descriptor,t.descriptor.parameter,
                t.descriptor.parameter,t.hangCenter,t.hangCenter,{}};
            const auto hd=graphDependencies(frame,capsuleEnvelope(t.hangCenter,t.hangCenter,row.capsule));
            if(!hd)return {};
            hang.dependencies=*hd;
            if(!addFeatureDependency(frame,hang.feature,hang.dependencies))return {};
            const size_t to=out.nodes_.size();out.nodes_.push_back(hang);
            // Union of stand, terminal, original Lower Drop sweep envelope
            // and measured top span. Full authored root path is checked
            // separately at query time; it is NOT implied by this envelope.
            const double x=s.center.x+row.side*75.,z=s.center.z-90.;
            Bounds2 footprint{{std::min(s.center.x,x)-35.,z-35.},{std::max(s.center.x,x)+35.,z+35.}};
            footprint=joinBounds(footprint,capsuleEnvelope(s.center,t.hangCenter,row.capsule));
            footprint=joinBounds(footprint,{{std::min(q.obstacle.front.x,q.obstacle.back.x)-row.capsule.radiusCm,q.obstacle.front.z-row.capsule.halfHeightCm},
                {std::max(q.obstacle.front.x,q.obstacle.back.x)+row.capsule.radiusCm,q.obstacle.front.z+row.capsule.halfHeightCm}});
            const Vec2 gap{t.anchor.x+row.side*55.,t.anchor.z-75.};
            footprint=joinBounds(footprint,capsuleEnvelope(gap,gap,{row.capsule.revision,35.,88.,row.capsule.contactToleranceCm}));
            auto deps=graphDependencies(frame,footprint);if(!deps)return {};
            addGraphDependencies(*deps,stand->dependencies);addGraphDependencies(*deps,hang.dependencies);
            out.edges_.push_back({from,to,s.center,t.hangCenter,footprint,std::move(*deps)});
        }
        return out;
    }
    // This graph intentionally exposes no cached traversable/reachable bit.
    // The existing native owner must supply its real full-root and obstacle
    // witness (and actual start/selection constraints) on the current frame.
    // A caller may use this result only as a witnessed local route candidate;
    // authority/AP still validate the accepted command and each motor tick.
    template<class FullWitness>
    Availability revalidate(size_t i,const BoundFieldTraversal& frame,const StandSample& actual,
                            FullWitness&& fullWitness)const{
        if(i>=edges_.size())return Availability::Invalid;
        if(edgeFreshness(i,frame)!=GraphFreshness::Current)return Availability::Stale;
        const auto& e=edges_[i];
        if(!exactTerrainTarget(actual.support,nodes_[e.from].feature)||
           actual.center.x!=e.launch.x||actual.center.z!=e.launch.z)return Availability::Removed;
        const auto stand=standNode(frame,row_,actual);if(!stand)return Availability::Unavailable;
        const auto q=lowerDropGeometry(frame,row_,actual.center,frame.resolve(actual.support).anchor.z);
        if(q.status!=Availability::Valid)return q.status;
        if(!q.target||!exactTerrainTarget(q.target->descriptor,nodes_[e.to].feature))return Availability::Removed;
        return fullWitness(row_,actual,*q.target,frame);
    }
};
// Exact stand sample projected onto the already selected terrain support
// (no nearest-run search). The owner separately verifies its actual native
// contact key, normal and velocity. No snapping of the physical capsule.
struct LocalDropRoute {
    LocalDropGraph graph;
    StandSample stand;
    template<class FullWitness>
    Availability revalidate(const BoundFieldTraversal& frame,FullWitness&& witness)const{
        return graph.revalidate(0,frame,stand,std::forward<FullWitness>(witness));
    }
};
inline std::optional<LocalDropRoute> localDropRoute(const BoundFieldTraversal& frame,
        const LedgeCapability& row,const TerrainTargetDescriptor& expected,
        Vec2 actualCenter,double supportZ){
    if(!row.valid()||!nativeLowerDropAsset(row.definition.asset)||!actualCenter.finite()||!std::isfinite(supportZ))return {};
    auto right=expected,left=expected;right.parameter=0;left.parameter=ParameterOne;
    const auto er=frame.resolve(right),el=frame.resolve(left);
    if(er.status!=Availability::Valid||el.status!=Availability::Valid||
       er.anchor.nz!=1.||el.anchor.nz!=1.||er.anchor.z!=el.anchor.z||er.anchor.x<=el.anchor.x||
       std::abs(supportZ-er.anchor.z)>3.)return {};
    auto sample=expected;
    const auto parameter=encodeParameter((er.anchor.x-actualCenter.x)/(er.anchor.x-el.anchor.x));
    if(!parameter)return {};
    sample.parameter=*parameter;
    StandSample stand{sample,actualCenter};
    auto graph=LocalDropGraph::build(frame,row,{stand},1);
    if(!graph||graph->edges().size()!=1||graph->nodes().size()!=2||
       !exactTerrainTarget(graph->nodes()[graph->edges()[0].to].feature,expected))return {};
    return LocalDropRoute{std::move(*graph),stand};
}

// Directed exact-frame projection of an existing owner witness. Value only:
// no retained lease, simulated body, or second gameplay admission.
struct LocalDirectedRoute {
    Scope scope;
    CapsuleProfile capsule;
    j1::ActivationId activation;
    uint64_t tick=0,asset=0,sequence=0,predecessor=0;
    std::array<LocalNode,2> nodes;
    LocalDropEdge edge;
    GraphFreshness terrainFreshness(const BoundFieldTraversal& frame)const{
        const auto& lease=frame.lease();
        if(!lease||frame.view().scope!=scope||frame.view().profile!=capsule.revision||frame.view().tick<tick||
           lease->id.content.request.world!=activation.content.request.world||
           lease->id.content.request.fieldEpoch!=activation.content.request.fieldEpoch||
           lease->id.content.request.domainEpoch!=activation.content.request.domainEpoch||
           lease->id.content.origin!=activation.content.origin||
           lease->id.content.nextTx<activation.content.nextTx)return GraphFreshness::Unavailable;
        for(const auto& dep:edge.dependencies){
            const auto& owners=lease->source->owners;
            const auto now=std::find_if(owners.begin(),owners.end(),[&](const auto& o){return o.key==dep.key;});
            if(now==owners.end()||now->owner!=dep.owner||now->halo!=dep.halo)return GraphFreshness::Dirty;
        }
        return lease->id==activation&&frame.view().tick==tick?GraphFreshness::Current:GraphFreshness::NeedsRecheck;
    }
};
using LocalHopRoute=LocalDirectedRoute;
struct LocalHopWitness {
    bool ownerAccepted=false;
    std::optional<LocalHopRoute> graph;
};
namespace local_graph_detail {
// Call only after a real action-specific frozen owner witness. Exact source
// and destination must be valid; a different parameter on the same run may
// be a distinct directed action (e.g. Hang -> Stand on a ledge top).
inline std::optional<LocalDirectedRoute> project(const BoundFieldTraversal& frame,const CapsuleProfile& capsule,
        const TerrainTargetDescriptor& source,const TerrainTargetDescriptor& target,
        Vec2 launch,Vec2 terminal,Bounds2 coverage,uint64_t asset,uint64_t sequence,uint64_t predecessor,
        LocalNodeKind destination){
    if(!capsule.valid()||capsule.revision!=frame.view().profile||
       !asset||!predecessor||sequence<=predecessor||!launch.finite()||!terminal.finite()||
       source.activation!=frame.lease()->id||target.activation!=frame.lease()->id||exactTerrainTarget(source,target)||
       frame.resolve(source).status!=Availability::Valid||frame.resolve(target).status!=Availability::Valid)return {};
    auto deps=graphDependencies(frame,coverage);
    auto src=graphDependencies(frame,capsuleEnvelope(launch,launch,capsule));
    auto dst=graphDependencies(frame,capsuleEnvelope(terminal,terminal,capsule));
    if(!deps||!src||!dst||!addFeatureDependency(frame,source,*src)||!addFeatureDependency(frame,target,*dst))return {};
    addGraphDependencies(*deps,*src);addGraphDependencies(*deps,*dst);
    return LocalDirectedRoute{frame.view().scope,capsule,frame.lease()->id,frame.view().tick,asset,sequence,predecessor,
        {LocalNode{LocalNodeKind::Hang,source,source.parameter,source.parameter,launch,launch,std::move(*src)},
         LocalNode{destination,target,target.parameter,target.parameter,terminal,terminal,std::move(*dst)}},
        LocalDropEdge{0,1,launch,terminal,coverage,std::move(*deps)}};
}
}
// Always invoke the same Hop root witness once, even when projection fails.
// A preflight or far preview cannot create this edge.
template<class FullWitness>
LocalHopWitness witnessLocalHop(const BoundFieldTraversal& frame,const CapsuleProfile& capsule,
        const TerrainTargetDescriptor& source,const TerrainTargetDescriptor& target,
        Vec2 launch,Vec2 terminal,Bounds2 coverage,uint64_t asset,uint64_t sequence,uint64_t predecessor,
        FullWitness&& fullWitness){
    LocalHopWitness result;result.ownerAccepted=bool(fullWitness());
    if(result.ownerAccepted&&nativeLedgeHopAsset(asset))
        result.graph=local_graph_detail::project(frame,capsule,source,target,launch,terminal,coverage,asset,sequence,predecessor,LocalNodeKind::Hang);
    return result;
}
// HangUp has a different authored root/landing witness. Do not reverse a
// Lower Drop edge. The current native support is checked by the owner; the
// standing endpoint must be on that exact top feature, not a nearby run.
template<class FullWitness>
std::optional<LocalDirectedRoute> witnessLocalClimb(const BoundFieldTraversal& frame,const CapsuleProfile& capsule,
        const TerrainTargetDescriptor& source,Vec2 launch,Vec2 terminal,Bounds2 coverage,
        uint64_t asset,uint64_t sequence,uint64_t predecessor,FullWitness&& fullWitness){
    if((asset!=25&&asset!=26)||!capsule.valid()||capsule.revision!=frame.view().profile||
       !launch.finite()||!terminal.finite()||source.run.direction!=2||
       !predecessor||sequence<=predecessor||source.activation!=frame.lease()->id)return {};
    auto right=source,left=source;right.parameter=0;left.parameter=ParameterOne;
    const auto a=frame.resolve(left),b=frame.resolve(right);
    if(a.status!=Availability::Valid||b.status!=Availability::Valid||a.anchor.nz!=1.||b.anchor.nz!=1.||
       a.anchor.z!=b.anchor.z||b.anchor.x<=a.anchor.x||terminal.x<a.anchor.x+capsule.radiusCm||
       terminal.x>b.anchor.x-capsule.radiusCm||
       std::abs(terminal.z-a.anchor.z-capsule.halfHeightCm)>.05)return {};
    const auto u=encodeParameter((b.anchor.x-terminal.x)/(b.anchor.x-a.anchor.x));if(!u)return {};
    auto target=source;target.parameter=*u;
    if(!fullWitness())return {};
    return local_graph_detail::project(frame,capsule,source,target,launch,terminal,coverage,asset,sequence,predecessor,LocalNodeKind::Stand);
}

// GP-060: source handhold and final foot support may be different
// contour runs. Still require real authored clearance and exact,
// independently resolved footing from the same immutable field.
template<class FullWitness>
std::optional<LocalDirectedRoute> witnessLocalUnevenClimb(const BoundFieldTraversal& frame,const CapsuleProfile& capsule,
        const TerrainTargetDescriptor& source,Vec2 launch,Vec2 terminal,Bounds2 coverage,
        uint64_t asset,uint64_t sequence,uint64_t predecessor,FullWitness&& fullWitness){
    if((asset!=25&&asset!=26)||!capsule.valid()||capsule.revision!=frame.view().profile||
       !launch.finite()||!terminal.finite()||!predecessor||sequence<=predecessor||
       source.run.direction!=2||(source.parameter!=0&&source.parameter!=ParameterOne)||
       !frame.lease()||source.activation!=frame.lease()->id)return {};
    const int side=source.parameter==0?1:-1;
    if(frame.convexGripCorner(source,side)!=LedgeStatus::Ready)return {};
    const auto foot=frame.exactTopSupportAt({terminal.x,terminal.z-capsule.halfHeightCm-.05});
    if(!foot||!fullWitness())return {};
    return local_graph_detail::project(frame,capsule,source,*foot,launch,terminal,coverage,asset,
        sequence,predecessor,LocalNodeKind::Stand);
}

// A fresh static Catch/Mantle approach is not a held successor. Air is
// explicitly featureless; a Stand node requires an exact owner-supplied
// standing sample from the current native support. Never invent a floor
// from the destination ledge or treat an air sample as a stand interval.
template<class FullWitness>
std::optional<LocalDirectedRoute> witnessLocalApproach(const BoundFieldTraversal& frame,
        const CapsuleProfile& capsule,const std::optional<StandSample>& stand,
        const TerrainTargetDescriptor& target,Vec2 launch,Vec2 terminal,
        Bounds2 coverage,const ActionDefinition& definition,uint64_t sequence,FullWitness&& fullWitness){
    const auto asset=definition.asset;
    const bool ground=asset>=1&&asset<=4;
    if((!ground&&asset!=94&&asset!=95)||ground!=bool(stand)||!sequence||
       !capsule.valid()||capsule.revision!=frame.view().profile||!definition.valid()||
       definition.profile!=capsule.revision||definition.modes[0]!=DriveMode::Supported||
       definition.modes[1]!=DriveMode::Grip||definition.supportRoles[0]!=Role::Front||
       definition.supportRoles[1]!=Role::Front||
       !launch.finite()||!terminal.finite()||target.activation!=frame.lease()->id||
       target.run.direction!=2||(target.parameter!=0&&target.parameter!=ParameterOne)||
       frame.resolve(target).status!=Availability::Valid)return {};
    const auto anchor=frame.resolve(target).anchor;
    const int side=target.parameter==0?1:-1;
    const auto offset=definition.gripOffsets[1];
    if(anchor.nx!=0.||anchor.nz!=1.||definition.id!=asset*2+uint64_t(side>0)||
       side*offset.x<=capsule.radiusCm||offset.z>=0||
       std::hypot(terminal.x-anchor.x-offset.x,terminal.z-anchor.z-offset.z)>1.e-5||
       frame.convexGripCorner(target,side)!=LedgeStatus::Ready)return {};
    if(stand&&(std::abs(stand->center.x-launch.x)>1.e-5||
       std::abs(stand->center.z-launch.z)>capsule.contactToleranceCm||
       exactTerrainTarget(stand->support,target)))return {};
    auto deps=graphDependencies(frame,coverage);
    auto src=graphDependencies(frame,capsuleEnvelope(launch,launch,capsule));
    auto dst=graphDependencies(frame,capsuleEnvelope(terminal,terminal,capsule));
    if(!deps||!src||!dst||!addFeatureDependency(frame,target,*dst))return {};
    LocalNode from{LocalNodeKind::Air,{},0,0,launch,launch,std::move(*src)};
    if(stand){
        auto actual=localStandNode(frame,capsule,*stand);
        if(!actual)return {};
        from=std::move(*actual);
    }
    if(!fullWitness())return {};
    addGraphDependencies(*deps,from.dependencies);addGraphDependencies(*deps,*dst);
    return LocalDirectedRoute{frame.view().scope,capsule,frame.lease()->id,frame.view().tick,asset,sequence,0,
        {std::move(from),LocalNode{LocalNodeKind::Hang,target,target.parameter,target.parameter,terminal,terminal,std::move(*dst)}},
        LocalDropEdge{0,1,launch,terminal,coverage,std::move(*deps)}};
}

}
