#pragma once
#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6NaturalBasinRoute.h"

namespace pwg::gp060 {
struct NaturalGuidedChoice {
    GuidedWindow128 window;
    NaturalBasinRoute route;
    size_t contourRuns=0,layoutsChecked=0;
};
struct NaturalGuidedAttempt {
    uint64_t field=0;
    int64_t entranceRegion=0;
    unsigned entranceChoice=0;
    int reason=0;
    size_t contourRuns=0;
    NaturalBasinRouteStats route;
};
// Opt-in developer candidate selection. Certifies only original existing
// collision and a geometric two-way route; no runtime claim or default
// pre-selection, no geometry stamp, and no expanded active-set budget.
inline std::optional<NaturalGuidedChoice> selectNaturalGuidedBasin(
    const field::Config& config,const std::shared_ptr<const field::Registry>& registry,
    const BiomeConfig& biome,const field::a2::ActiveSet& active,
    uint64_t epoch,uint64_t rev,size_t layouts,bool alternateEntranceFirst,
    std::vector<NaturalGuidedAttempt>& attempts){
    namespace F=pwg::field;namespace T=pwg::traversal;
    attempts.clear();if(!registry||!active.accepts(config)||!active.isGuidedBasinLocal()||!epoch||!rev)return {};
    std::optional<NaturalGuidedChoice> chosen;
    const auto selected=buildGuidedWindow128With(config,*registry,biome,epoch,rev,[&](GuidedWindow128 w)->std::optional<GuidedWindow128>{
        NaturalGuidedAttempt seen{w.fingerprint,w.entranceRegionX,w.entryChoice};
        const auto reject=[&](int reason){seen.reason=reason;attempts.push_back(seen);return std::optional<GuidedWindow128>{};};
        int lift=0,why=0;
        const auto p=admitGuided128(config,registry,w,active,epoch,rev,lift,&why);
        if(!p)return reject(why);
        seen.contourRuns=p->contourRuns;
        const auto field=F::FieldStore::create(config,registry,p->cells,active.fieldLimits());
        if(!field)return reject(91);
        auto staged=field->prepare(field->read(),1,1,{},active.owners());
        if(staged.error!=F::PublishError::None)return reject(92);
        const auto snap=staged.prepared.preview();
        const F::a1::Origin origin{{0,0},1,3};
        const T::View view{{config.world,epoch,256,2},1,1,1,true};
        std::vector<T::FieldOwnerBinding> bindings;
        for(auto key:active.owners()){
            const auto o=snap->derived(key);if(!o)return reject(93);
            bindings.push_back({key,bindings.size()+1,o->owner.revision,1,0});
        }
        const auto local=T::FieldTraversalView::build(snap,view,origin,epoch,std::move(bindings),{{-1279.,-2559.},{1279.,1279.}},
            [&](const auto& s,const auto& o,const auto& f){return s==snap&&o==origin&&f.receipt==view.receipt?T::Availability::Valid:T::Availability::Invalid;},
            [](const F::Material&){return uint64_t(0);},active.owners().size(),active.maxRuns(),1048576);
        if(!local)return reject(94);
        const T::CapsuleProfile body{1,30.,86.,.01};
        const auto spawn=findStandingSpawn(view,body,*local,{-400.,126.},140.);
        if(!spawn||std::abs(spawn->capsuleCenter.x+400.)>1.)return reject(95);
        auto start=spawn->capsuleCenter;start.z+=.02;
        auto route=findNaturalBasinRoute(*local,view,body,start,{{-2440.,-2200.},{2440.,400.}},300.,&seen.route,
            nullptr,{},nullptr,true);
        if(!route)return reject(96);
        attempts.push_back(seen);
        chosen=NaturalGuidedChoice{std::move(w),std::move(*route),p->contourRuns,attempts.size()};
        return chosen->window;
    },layouts,alternateEntranceFirst);
    return selected?std::move(chosen):std::nullopt;
}
} // namespace pwg::gp060
