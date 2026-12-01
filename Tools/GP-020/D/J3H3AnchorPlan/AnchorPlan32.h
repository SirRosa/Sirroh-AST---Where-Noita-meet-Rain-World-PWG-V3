// CP86: read-only design review. No H3 profile, mutation, owner admission,
// new registry, clock, wire code, or runtime path. Fixed CP82 authored overhead
// only; classify evidence to inform future common transaction design.
#pragma once
#include "J3AttachedFixture32.h"
#include "JointBoundary32.h"
namespace d32::terrain::j3::h3review {
enum class Disposition{Invalid,SameExactFeature,RebindIdenticalRun,ChangedRunUnsupported,AnchorMaterialRemoved};
struct Plan {
    Disposition disposition=Disposition::Invalid;
    std::optional<j::FeatureKey> successor;
};
inline bool sameRun(const f::Run& a,const f::Run& b){
    return a.a==b.a&&a.b==b.b&&a.ghostBefore==b.ghostBefore&&a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
}
inline bool sameMetreRun(const f::a1::MetreRun& a,const f::a1::MetreRun& b){
    auto eq=[](auto x,auto y){return x.x==y.x&&x.z==y.z;};
    return a.direction==b.direction&&eq(a.a,b.a)&&eq(a.b,b.b)&&eq(a.ghostBefore,b.ghostBefore)&&eq(a.ghostAfter,b.ghostAfter);
}
// Compare actual immutable canonical successor. Geometry IDs are never
// assigned here; a future JointBoundary alone may resolve newly allocated keys.
inline Plan classify(const std::shared_ptr<const ActiveBundle>& current,const FeatureBinding& old,
                     XZ surface,const j::ContentLease& candidate){
    try{
        if(!current||!current->bound||!current->bound->source||!current->bound->finalRoot||!candidate||
           !candidate->base||!candidate->unboundPreview||candidate->base!=current->bound->finalRoot||
           !topology::bounded(surface)||old.feature.direction!=0||old.descriptor.direction!=0||
           !terrain::digest::validateContent(*candidate))return {};
        const auto& prev=current->bound->id.content;const auto& id=candidate->id;
        if(prev.nextTx==UINT64_MAX||prev.geometryRevision==UINT64_MAX||
           id.baseTx!=prev.nextTx||id.nextTx!=prev.nextTx+1||id.geometryRevision!=prev.geometryRevision+1||
           id.job<=prev.job||!id.request.id||id.request.world!=prev.request.world||
           id.request.fieldEpoch!=prev.request.fieldEpoch||id.request.domainEpoch!=prev.request.domainEpoch||
           !(id.origin==prev.origin)||id.origin.chunk!=f::Key{0,0}||
           old.feature.fieldEpoch!=id.request.fieldEpoch||old.feature.originRevision!=id.origin.revision||
           old.key.epoch!=id.request.domainEpoch||!old.key.id)return {};
        if(std::count_if(current->features.begin(),current->features.end(),[&](const auto& x){
                return x.feature==old.feature&&x.key==old.key&&sameRun(x.descriptor,old.descriptor);})!=1)return {};
        auto root=candidate->base,next=candidate->unboundPreview;
        const auto& cfg=root->config();
        if(cfg.side!=128||uint64_t(cfg.cellCmNumerator)!=10ULL*cfg.cellCmDenominator)return {};
        auto oldContour=root->derived(old.feature.owner),newContour=next->derived(old.feature.owner);
        if(!oldContour||!newContour||oldContour->dependencies!=old.feature.halo)return {};
        auto prior=std::find_if(oldContour->runs.begin(),oldContour->runs.end(),[&](const auto& x){
            return x.a==old.feature.start&&x.direction==old.feature.direction&&sameRun(x,old.descriptor);});
        if(prior==oldContour->runs.end())return {};
        auto priorGeometry=f::a1::geometry(root,old.feature.owner,prev.origin,prev.job,128);
        auto successorGeometry=f::a1::geometry(next,old.feature.owner,id.origin,id.job,128);
        if(!priorGeometry.value||!successorGeometry.value||
           priorGeometry.value->runs.size()!=oldContour->runs.size()||
           successorGeometry.value->runs.size()!=newContour->runs.size())return {};
        const auto& oldMetres=priorGeometry.value->runs[size_t(prior-oldContour->runs.begin())];
        const double px=double(surface.x)*.01,pz=double(surface.z)*.01;
        auto at=[&](const auto& r,bool strict){
            return r.direction==0&&std::abs(pz-r.a.z)<1e-6&&std::abs(pz-r.b.z)<1e-6&&
                   (strict?px>r.a.x+1e-6&&px<r.b.x-1e-6:px>=r.a.x-1e-6&&px<=r.b.x+1e-6);
        };
        if(!at(oldMetres,true))return {};
        auto invalidations=std::count(candidate->invalidated.begin(),candidate->invalidated.end(),old.feature);
        if(invalidations>1)return {};
        size_t covering=0,exact=0;std::optional<j::FeatureKey> successor;
        for(size_t i=0;i<newContour->runs.size();++i){
            const auto& r=successorGeometry.value->runs[i];const auto& cellRun=newContour->runs[i];
            if(!at(r,false))continue;
            ++covering;
            if(at(r,true)&&sameRun(*prior,cellRun)&&sameMetreRun(oldMetres,r)){
                ++exact;
                successor=j::FeatureKey{id.request.fieldEpoch,old.feature.owner,newContour->dependencies,
                                       cellRun.a,cellRun.direction,id.origin.revision};
            }
        }
        if(exact==1&&covering==1){
            if(*successor==old.feature&&invalidations==0)return {Disposition::SameExactFeature,successor};
            if(*successor!=old.feature&&invalidations==1)return {Disposition::RebindIdenticalRun,successor};
            return {};
        }
        if(!invalidations)return {};
        if(covering)return {Disposition::ChangedRunUnsupported,{}};
        // Absence of a contour alone is not loss. For this horizontal
        // bottom-facing edge, require independently known old solid and
        // below air; require BOTH cells at a seam mount to become air.
        const double cx=double(surface.x)/10.,cz=double(surface.z)/10.;
        if(std::abs(cz-std::round(cz))>1e-7)return {};
        const int64_t z=int64_t(std::llround(cz));
        const int64_t hi=int64_t(std::floor(cx));
        const int64_t lo=std::abs(cx-std::round(cx))<=1e-7?int64_t(std::llround(cx))-1:hi;
        auto solid=[](const j::Root& r,int64_t x,int64_t z)->std::optional<bool>{
            auto sx=f::split(x,128),sz=f::split(z,128);f::Key k{sx.first,sz.first};
            auto it=r->chunks().find(k);
            if(it==r->chunks().end()||!r->derivedReady(k))return {};
            auto m=r->registry().find(it->second->at(sx.second,sz.second));
            return m?std::optional<bool>(m->solid):std::nullopt;
        };
        for(auto x=lo;x<=hi;++x){
            auto a=solid(root,x,z),b=solid(root,x,z-1),c=solid(next,x,z),d=solid(next,x,z-1);
            if(!a||!b||!c||!d||!*a||*b||*c||*d)return {Disposition::ChangedRunUnsupported,{}};
        }
        return {Disposition::AnchorMaterialRemoved,{}};
    }catch(...){return {};}
}
}
