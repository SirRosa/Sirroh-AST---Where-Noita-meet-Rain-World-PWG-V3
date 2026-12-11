// Derived local query view. Canonical field/bundle/history remain owned by GP030/D5.
#pragma once
#include "Traversal/TraversalDrive.h"
#include <functional>
#include <memory>
#include <optional>
#include <bit>
#include <limits>
#include <tuple>
#include <vector>

namespace pwg::traversal {
inline auto featureKey(const Ref& r){return std::make_tuple(r.source,r.owner,r.generation,r.bundle,r.feature);}
struct FeatureSegment {
    Ref ref; // parameter is supplied by the query/consumer, not part of segment identity
    Anchor a,b;
    Availability status=Availability::Valid;
    uint64_t capabilities=0; // stable action capability bits from trusted AST profile mapping
};
struct FeatureCoverage {Vec2 min,max;};
struct FeatureOwner {
    Source source=Source::Terrain;uint64_t owner=0,generation=0,bundle=0;
    bool complete=false; // full feature inventory for this exact canonical owner
};
struct QueryProfile {
    uint64_t revision=0,capability=0;
    double reachCm=0,gripMarginCm=0,minNormalDot=-1;
    Vec2 desiredNormal{0,1};
    bool valid()const{return revision&&capability&&std::isfinite(reachCm)&&reachCm>0&&
        std::isfinite(gripMarginCm)&&gripMarginCm>=0&&std::isfinite(minNormalDot)&&
        minNormalDot>=-1&&minNormalDot<=1&&desiredNormal.finite()&&
        std::abs(dot(desiredNormal,desiredNormal)-1)<1.e-4;}
};
enum class QueryStatus:uint8_t {GeometryOnly,Invalid,Unavailable,Incomplete};
struct FeatureCandidate {Ref ref;Anchor anchor;double distanceSquared=0;};
struct FeatureQuery {
    QueryStatus status=QueryStatus::Invalid;
    std::vector<FeatureCandidate> candidates;
    size_t visited=0,indexVisited=0;
};
// Every record belongs to EXACTLY view.tick/receipt/origin. The adapter retains
// full canonical identities in Lease; tokens alone never authorize a request.
// Rebase must build another local view from the same origin-independent contours.
class FeatureSnapshot {
    View view_;
    std::shared_ptr<const void> lease_;
    std::vector<FeatureSegment> records_;
    std::vector<size_t> byMinX_;
    // Immutable balanced AABB index over valid records, in deterministic
    // min-X order. Invalid padding leaves have empty bounds. The index is
    // bounded by twice the next power of two of the admitted record count.
    struct SpatialBounds {
        double minX=std::numeric_limits<double>::infinity(),maxX=-std::numeric_limits<double>::infinity();
        double minZ=std::numeric_limits<double>::infinity(),maxZ=-std::numeric_limits<double>::infinity();
        bool overlaps(double x0,double x1,double z0,double z1)const{
            return minX<=x1&&maxX>=x0&&minZ<=z1&&maxZ>=z0;
        }
        void include(const SpatialBounds& b){
            minX=std::min(minX,b.minX);maxX=std::max(maxX,b.maxX);
            minZ=std::min(minZ,b.minZ);maxZ=std::max(maxZ,b.maxZ);
        }
    };
    size_t leafBase_=0;
    std::shared_ptr<const std::vector<SpatialBounds>> spatial_;
    bool complete_=false;
    FeatureCoverage coverage_;
    std::vector<FeatureOwner> owners_;
    FeatureSnapshot()=default;
    friend class FieldTraversalView;
    // Private to the exact admitted terrain adapter. No moving-provider
    // reuse: only the immediately following interval of the same view.
    std::shared_ptr<const FeatureSnapshot> nextStaticView(const View& v)const{
        if(!complete_||!lease_||view_.tick==UINT64_MAX||v.tick!=view_.tick+1||
           !v.coherent||v.scope!=view_.scope||v.profile!=view_.profile||v.receipt!=view_.receipt)return {};
        if(std::any_of(owners_.begin(),owners_.end(),[](const auto& o){return o.source!=Source::Terrain;}))return {};
        std::shared_ptr<FeatureSnapshot> out(new FeatureSnapshot(*this));
        out->view_=v;
        return out;
    }
public:
    static std::shared_ptr<const FeatureSnapshot> build(View view,std::shared_ptr<const void> lease,
        std::vector<FeatureSegment> records,bool complete,FeatureCoverage coverage,
        std::vector<FeatureOwner> owners,size_t maxRecords=4096){
        if(!view.scope.valid()||!view.coherent||!view.receipt||!view.profile||!lease||
           !maxRecords||maxRecords>65536||records.size()>maxRecords||owners.size()>maxRecords||
           !coverage.min.finite()||!coverage.max.finite()||coverage.min.x>coverage.max.x||coverage.min.z>coverage.max.z)return {};
        std::sort(owners.begin(),owners.end(),[](const auto& a,const auto& b){return std::tie(a.source,a.owner)<std::tie(b.source,b.owner);});
        for(size_t i=0;i<owners.size();++i){const auto& o=owners[i];
            if(unsigned(o.source)>unsigned(Source::POI)||!o.owner||!o.generation||!o.bundle||
               (complete&&!o.complete)||
               (i&&owners[i-1].source==o.source&&owners[i-1].owner==o.owner))return {};
        }
        for(const auto& r:records){
            if(!r.ref.valid()||unsigned(r.status)>unsigned(Availability::Invalid))return {};
            if(complete&&r.status!=Availability::Valid&&r.status!=Availability::Removed)return {};
            if(r.status==Availability::Valid){
                const auto o=std::lower_bound(owners.begin(),owners.end(),std::make_tuple(r.ref.source,r.ref.owner),
                    [](const FeatureOwner& a,const auto& k){return std::tie(a.source,a.owner)<k;});
                if(o==owners.end()||o->source!=r.ref.source||o->owner!=r.ref.owner||
                   o->generation!=r.ref.generation||o->bundle!=r.ref.bundle)return {};
            }
            if(r.status==Availability::Valid&&(!r.a.valid()||!r.b.valid()||
               r.a.nx!=r.b.nx||r.a.nz!=r.b.nz||
               !std::isfinite(std::hypot(r.b.x-r.a.x,r.b.z-r.a.z))))return {};
        }
        std::sort(records.begin(),records.end(),[](const auto& a,const auto& b){return featureKey(a.ref)<featureKey(b.ref);});
        for(size_t i=1;i<records.size();++i)if(featureKey(records[i-1].ref)==featureKey(records[i].ref))return {};
        std::shared_ptr<FeatureSnapshot> out(new FeatureSnapshot);
        out->view_=view;out->lease_=std::move(lease);out->records_=std::move(records);out->complete_=complete;
        out->coverage_=coverage;out->owners_=std::move(owners);
        for(size_t i=0;i<out->records_.size();++i)if(out->records_[i].status==Availability::Valid)out->byMinX_.push_back(i);
        std::sort(out->byMinX_.begin(),out->byMinX_.end(),[&](size_t a,size_t b){
            const auto& x=out->records_[a];const auto& y=out->records_[b];
            const double ax=std::min(x.a.x,x.b.x),bx=std::min(y.a.x,y.b.x);
            return ax!=bx?ax<bx:featureKey(x.ref)<featureKey(y.ref);
        });
        if(!out->byMinX_.empty()){
            out->leafBase_=1;
            while(out->leafBase_<out->byMinX_.size())out->leafBase_*=2;
            auto spatial=std::make_shared<std::vector<SpatialBounds>>(2*out->leafBase_);
            for(size_t pos=0;pos<out->byMinX_.size();++pos){
                const auto& r=out->records_[out->byMinX_[pos]];
                (*spatial)[out->leafBase_+pos]={
                    std::min(r.a.x,r.b.x),std::max(r.a.x,r.b.x),
                    std::min(r.a.z,r.b.z),std::max(r.a.z,r.b.z)};
            }
            for(size_t i=out->leafBase_;i-->1;){
                (*spatial)[i].include((*spatial)[2*i]);
                (*spatial)[i].include((*spatial)[2*i+1]);
            }
            out->spatial_=std::move(spatial);
        }
        return out;
    }
    const View& view()const{return view_;}
    bool matches(const View& v)const{return v.coherent&&v.scope==view_.scope&&v.profile==view_.profile&&sameView(v.tick,v.receipt,view_);}
    Evidence resolve(const Ref& ref,const View& v)const{
        Evidence out;out.tick=v.tick;out.receipt=v.receipt;
        if(!matches(v))return out;
        if(!ref.valid()){out.status=Availability::Invalid;return out;}
        const auto key=featureKey(ref);
        const auto it=std::lower_bound(records_.begin(),records_.end(),key,
            [](const FeatureSegment& a,const auto& k){return featureKey(a.ref)<k;});
        if(it==records_.end()||featureKey(it->ref)!=key){
            // Only a complete canonical owner inventory can prove absence.
            const auto o=std::lower_bound(owners_.begin(),owners_.end(),std::make_tuple(ref.source,ref.owner),
                [](const FeatureOwner& a,const auto& k){return std::tie(a.source,a.owner)<k;});
            if(o!=owners_.end()&&o->source==ref.source&&o->owner==ref.owner){
                if(o->generation!=ref.generation||o->bundle!=ref.bundle)out.status=Availability::Stale;
                else if(o->complete)out.status=Availability::Removed;
            }
            return out;
        }
        out.status=it->status;
        if(out.status==Availability::Valid){
            // The one canonical coordinate for a transverse POI point.
            // Do not admit aliases of the same anchor under other parameters.
            if(ref.source==Source::POI&&it->a.x==it->b.x&&it->a.z==it->b.z&&ref.parameter!=0.){
                out.status=Availability::Invalid;return out;
            }
            const double u=ref.parameter;
            out.anchor={it->a.x*(1-u)+it->b.x*u,it->a.z*(1-u)+it->b.z*u,it->a.nx,it->a.nz,
                        it->a.vx*(1-u)+it->b.vx*u,it->a.vz*(1-u)+it->b.vz*u};
            if(!out.anchor.valid())out.status=Availability::Invalid;
        }
        return out;
    }
    // Exact local feature capability; never infer permission from a normal or
    // from solidity. Callers must still prove profile/clearance separately.
    std::optional<uint64_t> capabilities(const Ref& ref,const View& v)const{
        if(!matches(v)||!ref.valid())return {};
        const auto key=featureKey(ref);
        const auto it=std::lower_bound(records_.begin(),records_.end(),key,
            [](const FeatureSegment& a,const auto& k){return featureKey(a.ref)<k;});
        if(it==records_.end()||featureKey(it->ref)!=key||it->status!=Availability::Valid)return {};
        if(ref.source==Source::POI&&it->a.x==it->b.x&&it->a.z==it->b.z&&ref.parameter!=0.)return {};
        return it->capabilities;
    }
    FeatureQuery query(const View& v,const QueryProfile& p,Vec2 point,size_t maxVisited=4096,size_t maxCandidates=64)const{
        FeatureQuery out;
        if(!p.valid()||p.revision!=v.profile||!point.finite()||!maxVisited||!maxCandidates||maxCandidates>1024)return out;
        if(!matches(v)||!complete_){out.status=QueryStatus::Unavailable;return out;}
        if(point.x-p.reachCm<coverage_.min.x||point.x+p.reachCm>coverage_.max.x||
           point.z-p.reachCm<coverage_.min.z||point.z+p.reachCm>coverage_.max.z){out.status=QueryStatus::Unavailable;return out;}
        const double reach2=p.reachCm*p.reachCm;
        if(!std::isfinite(reach2)||!std::isfinite(point.x+p.reachCm)||!std::isfinite(point.x-p.reachCm))return out;
        // Only intersecting leaves consume the record budget. Index work is
        // separately bounded by the requested leaf budget and tree depth
        // (at most 17). Adversarial broad aggregate boxes fail Incomplete,
        // never turn a truncated search into an authoritative empty result.
        const double x0=point.x-p.reachCm,x1=point.x+p.reachCm;
        const double z0=point.z-p.reachCm,z1=point.z+p.reachCm;
        std::array<size_t,32> stack{};size_t pending=0;
        if(leafBase_)stack[pending++]=1;
        const size_t indexBudget=leafBase_?std::min(spatial_->size()-1,
            2*(std::min(maxVisited,byMinX_.size())+1)*size_t(std::bit_width(leafBase_))):0;
        while(pending){
            if(out.indexVisited==indexBudget){out.candidates.clear();out.status=QueryStatus::Incomplete;return out;}
            const size_t node=stack[--pending];++out.indexVisited;
            if(!(*spatial_)[node].overlaps(x0,x1,z0,z1))continue;
            if(node<leafBase_){
                stack[pending++]=2*node+1;stack[pending++]=2*node;
                continue;
            }
            if(out.visited==maxVisited){out.candidates.clear();out.status=QueryStatus::Incomplete;return out;}
            ++out.visited;
            const auto& r=records_[byMinX_[node-leafBase_]];
            if((r.capabilities&p.capability)!=p.capability||
               r.a.nx*p.desiredNormal.x+r.a.nz*p.desiredNormal.z<p.minNormalDot)continue;
            const Vec2 a{r.a.x,r.a.z},delta{r.b.x-r.a.x,r.b.z-r.a.z};
            const double length=std::hypot(delta.x,delta.z);
            if(length<2*p.gripMarginCm)continue;
            double u=0;
            if(length>0){
                const double margin=p.gripMarginCm/length;
                // Normalize before dot to avoid squaring a large local span.
                u=std::clamp(dot(point-a,delta*(1/length))/length,margin,1-margin);
            }
            Ref ref=r.ref;ref.parameter=u;
            const auto e=resolve(ref,v);if(e.status!=Availability::Valid){out.candidates.clear();out.status=QueryStatus::Unavailable;return out;}
            const double distance=std::hypot(e.anchor.x-point.x,e.anchor.z-point.z);
            if(distance>p.reachCm)continue;
            if(out.candidates.size()==maxCandidates){out.candidates.clear();out.status=QueryStatus::Incomplete;return out;}
            out.candidates.push_back({ref,e.anchor,distance*distance});
        }
        std::sort(out.candidates.begin(),out.candidates.end(),[](const auto& a,const auto& b){
            return a.distanceSquared!=b.distanceSquared?a.distanceSquared<b.distanceSquared:featureKey(a.ref)<featureKey(b.ref);
        });
        out.status=QueryStatus::GeometryOnly;return out;
    }
};
using ClearanceFunction=std::function<Clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View&)>;
class IndexedProvider final:public Provider {
    std::shared_ptr<const FeatureSnapshot> snapshot_;
    ClearanceFunction clearance_;
public:
    IndexedProvider(std::shared_ptr<const FeatureSnapshot> snapshot,ClearanceFunction clearance):
        snapshot_(std::move(snapshot)),clearance_(std::move(clearance)){}
    Evidence resolve(const Ref& r,const View& v)const override{
        return snapshot_?snapshot_->resolve(r,v):Evidence{Availability::Unavailable,v.tick,v.receipt,{}};
    }
    Clearance clearance(const Plan& p,Phase phase,uint8_t mask,const std::array<Anchor,RoleCount>& anchors,const View& v)const override{
        if(!snapshot_||!snapshot_->matches(v)||!clearance_)return {Availability::Unavailable,v.tick,v.receipt};
        return clearance_(p,phase,mask,anchors,v);
    }
};
// ClearanceFunction must check the full action corridor/capsule against the
// retained exact geometry, including interior occupancy. A geometric candidate
// alone never satisfies admission. Body endpoints include v+omega cross r;
// no live UObject/body reads or latest-root fallback inside these consumers.
}
