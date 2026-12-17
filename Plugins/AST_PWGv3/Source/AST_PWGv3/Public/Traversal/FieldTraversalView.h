// Optional GP030 adapter. Include only in the integration target that already
// supplies WorldField/ConsumerA1.h; do not copy/fork that dependency into GP040.
#pragma once
#include "Traversal/FeatureProvider.h"
#include "Traversal/CapsuleClearance.h"
#include "WorldField/ConsumerA1.h"
#include <map>

namespace pwg::traversal {
struct FieldOwnerBinding {
    field::Key key;
    uint64_t ownerToken=0,generation=0,bundleToken=0,capabilities=0;
};
using MaterialCapabilityMap=std::function<uint64_t(const field::Material&)>;
// Instantiated only after the existing D5/J3 gate admits root+origin at view.tick.
// Gate must validate the full publication identity, not merely root->tick() <= tick.
// Tokens are allocated by the retained full-identity table, not a hash of Key.
class FieldTraversalView final:public ClearanceGeometry {
    using Root=std::shared_ptr<const field::Snapshot>;
    Root root_;
    View view_;
    field::a1::Origin origin_;
    uint64_t fieldEpoch_=0;
    double cellCm_=0;
    std::map<field::Key,FieldOwnerBinding> owners_;
    std::vector<CollisionEdge> edges_;
    std::shared_ptr<const FeatureSnapshot> features_;
    FieldTraversalView()=default;
    friend class BoundFieldTraversal;
    // Same exact immutable root, material projection and coverage.
    // Copy already validated geometry; do not reread every solid cell.
    std::shared_ptr<const FieldTraversalView> nextStaticView(const View& v)const{
        if(!root_||!features_||view_.tick==UINT64_MAX||v.tick!=view_.tick+1||
           !v.coherent||v.scope!=view_.scope||v.profile!=view_.profile||v.receipt!=view_.receipt)return {};
        auto features=features_->nextStaticView(v);if(!features)return {};
        std::shared_ptr<FieldTraversalView> out(new FieldTraversalView(*this));
        out->view_=v;out->features_=std::move(features);
        return out;
    }
    std::optional<field::Address> address(Vec2 p)const{
        if(!p.finite()||cellCm_<=0)return {};
        const double x=std::floor(p.x/cellCm_),z=std::floor(p.z/cellCm_);
        if(x<INT32_MIN||x>INT32_MAX||z<INT32_MIN||z>INT32_MAX)return {};
        return field::offset(field::Address{origin_.chunk,0,0},int32_t(x),int32_t(z),root_->config().side);
    }
    bool matches(const View& v)const{return v.coherent&&v.scope==view_.scope&&v.profile==view_.profile&&sameView(v.tick,v.receipt,view_);}
public:
    template<class AdmissionGate>
    static std::shared_ptr<const FieldTraversalView> build(const Root& root,View view,
        field::a1::Origin origin,uint64_t fieldEpoch,std::vector<FieldOwnerBinding> owners,
        FeatureCoverage queryCoverage,AdmissionGate&& admit,MaterialCapabilityMap materialCapabilities,
        size_t maxOwners=64,size_t maxRuns=16384,size_t maxMaterialReads=65536){
        if(!root||!view.scope.valid()||!view.coherent||!view.receipt||!view.profile||!fieldEpoch||
           !origin.revision||origin.radius<0||!maxOwners||maxOwners>1024||owners.empty()||owners.size()>maxOwners||
           !maxRuns||maxRuns>65536||!materialCapabilities||!maxMaterialReads||maxMaterialReads>1048576||
           root->config().world!=view.scope.world||!root->config().valid()||
           admit(root,origin,view)!=Availability::Valid)return {};
        std::shared_ptr<FieldTraversalView> out(new FieldTraversalView);
        out->root_=root;out->view_=view;out->origin_=origin;out->fieldEpoch_=fieldEpoch;
        out->cellCm_=double(root->config().cellCmNumerator)/double(root->config().cellCmDenominator);
        std::vector<FeatureSegment> records;std::vector<FeatureOwner> inventory;
        size_t materialReads=0;
        for(const auto& binding:owners){
            if(!binding.ownerToken||!binding.generation||!binding.bundleToken||out->owners_.count(binding.key))return {};
            field::a1::Dependency dependency;
            if(field::a1::dependency(root,binding.key,view.receipt,origin,dependency)!=field::a1::Error::None)return {};
            const auto contour=root->derived(binding.key);
            if(contour->owner.epoch!=fieldEpoch||contour->runs.size()>maxRuns-records.size())return {};
            for(const auto& stamp:contour->dependencies)if(stamp.epoch!=fieldEpoch)return {};
            const auto bx=field::relativeAxis(binding.key.x,origin.chunk.x,0,root->config().side,origin.radius);
            const auto bz=field::relativeAxis(binding.key.z,origin.chunk.z,0,root->config().side,origin.radius);
            if(!bx||!bz)return {};
            out->owners_.emplace(binding.key,binding);
            inventory.push_back({Source::Terrain,binding.ownerToken,binding.generation,binding.bundleToken,true});
            for(size_t i=0;i<contour->runs.size();++i){
                const auto& run=contour->runs[i];if(run.direction>3)return {};
                const Vec2 a{double(*bx+run.a.x)*out->cellCm_,double(*bz+run.a.z)*out->cellCm_};
                const Vec2 b{double(*bx+run.b.x)*out->cellCm_,double(*bz+run.b.z)*out->cellCm_};
                static constexpr double nx[]{0,1,0,-1},nz[]{-1,0,1,0};
                if(!a.finite()||!b.finite())return {};
                FeatureSegment r;
                r.ref={Source::Terrain,binding.ownerToken,binding.generation,uint64_t(i+1),binding.bundleToken};
                r.a={a.x,a.z,nx[run.direction],nz[run.direction],0,0};
                r.b={b.x,b.z,nx[run.direction],nz[run.direction],0,0};r.capabilities=binding.capabilities;
                // A collinear contour may span several materials. Conservatively
                // intersect capabilities over its solid side; never infer grip
                // permission from solidity or from a chunk-wide flag alone.
                auto point=run.a;
                while(!(point==run.b)){
                    if(++materialReads>maxMaterialReads)return {};
                    const int dx=run.direction==1||run.direction==2?-1:0;
                    const int dz=run.direction==2||run.direction==3?-1:0;
                    const auto cell=field::offset(field::Address{binding.key,0,0},point.x+dx,point.z+dz,root->config().side);
                    if(!cell)return {};
                    const auto c=root->chunks().find(cell->chunk);if(c==root->chunks().end())return {};
                    const auto* material=root->registry().find(c->second->at(cell->x,cell->z));
                    if(!material||!material->solid)return {};
                    r.capabilities&=materialCapabilities(*material);
                    point=field::step(point,run.direction);
                }
                records.push_back(r);out->edges_.push_back({a,b});
            }
        }
        // Verify the advertised query coverage against the actual installed owner
        // set (including holes). Bounding min/max alone is insufficient.
        if(out->coverage({queryCoverage.min,queryCoverage.max},view)!=Availability::Valid)return {};
        // Retain root, not out, to avoid a shared_ptr cycle through features_.
        out->features_=FeatureSnapshot::build(view,root,std::move(records),true,queryCoverage,std::move(inventory),maxRuns);
        return out->features_?out:std::shared_ptr<const FieldTraversalView>{};
    }
    // A clipped G4 action window can be joined to a wider route view only
    // if both came from the exact same published occupancy and view. This
    // never certifies coverage outside either adapter's retained owners.
    bool sameImmutableField(const FieldTraversalView& v)const{
        return root_&&root_==v.root_&&origin_==v.origin_&&fieldEpoch_==v.fieldEpoch_&&matches(v.view_);
    }
    const std::shared_ptr<const FeatureSnapshot>& features()const{return features_;}
    const std::vector<CollisionEdge>& edges()const override{return edges_;}
    Availability coverage(const Bounds2& box,const View& v)const override{
        if(!matches(v))return Availability::Unavailable;
        if(!box.min.finite()||!box.max.finite()||box.min.x>box.max.x||box.min.z>box.max.z)return Availability::Invalid;
        const auto lo=address(box.min),hi=address(box.max);
        if(!lo||!hi)return Availability::Unavailable;
        // Bound by the already-retained set, before iterating any coordinate range.
        size_t count=0;
        auto x=lo->chunk.x;
        while(true){
            auto z=lo->chunk.z;
            while(true){
                if(++count>owners_.size()||!owners_.count(field::Key{x,z}))return Availability::Unavailable;
                if(z==hi->chunk.z)break;
                if(z==INT64_MAX)return Availability::Unavailable;
                ++z;
            }
            if(x==hi->chunk.x)break;
            if(x==INT64_MAX)return Availability::Unavailable;
            ++x;
        }
        return Availability::Valid;
    }
    Interior interior(Vec2 p,const View& v)const override{
        if(!matches(v))return Interior::Unknown;
        const auto a=address(p);if(!a||!owners_.count(a->chunk))return Interior::Unknown;
        const auto i=root_->chunks().find(a->chunk);
        if(i==root_->chunks().end()||i->second->stamp().epoch!=fieldEpoch_)return Interior::Unknown;
        const auto* material=root_->registry().find(i->second->at(a->x,a->z));
        return material?(material->solid?Interior::Solid:Interior::Air):Interior::Unknown;
    }
};
}
