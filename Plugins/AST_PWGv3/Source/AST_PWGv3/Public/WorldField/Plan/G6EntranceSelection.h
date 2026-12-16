#pragma once
#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "Traversal/FieldTraversalView.h"

namespace pwg::gp060 {
inline std::optional<CandidateSpawn> validateGeneratedEntrance(const field::Config& cfg,
    const auto& registry,const BiomeConfig& biome,GeometryFixtureInput input,
    const field::a2::ActiveSet& active,const traversal::CapsuleProfile& body) {
    namespace T=traversal;
    if(!input.regions.generateNetwork||!input.regions.surfaceBoundary||
        input.regions.portals.regionChunks!=1||!body.valid())return {};
    const auto boundary=*input.regions.surfaceBoundary;
    int64_t caveRow=0;
    if(!field::add(boundary.firstSkyRegionZ,-1,caveRow))return {};
    const RegionKey key{boundary.entranceRegionX,caveRow};
    const auto plan=planBiomeRegion(cfg,biome,input.regions,key);
    if(!plan)return {};
    const auto lip=std::find_if(plan->portals.begin(),plan->portals.end(),[&](const auto& portal){
        return portal.edge.axis==1&&portal.edge.lo==key&&portal.edge.hi.z==boundary.firstSkyRegionZ;
    });
    if(lip==plan->portals.end()||!plan->portalEnabled[size_t(lip-plan->portals.begin())])return {};
    const auto terrain=prepareBoundedGeometry(cfg,registry,biome,input,active);
    if(!terrain)return {};
    const auto raw=field::FieldStore::create(cfg,registry,terrain->cells,active.fieldLimits());
    if(!raw)return {};
    const auto prepared=raw->prepare(raw->read(),1,1,{},active.owners());
    if(prepared.error!=field::PublishError::None)return {};
    const auto root=prepared.prepared.preview();
    if(!root)return {};
    const field::a1::Origin origin{{key.x,boundary.firstSkyRegionZ},1,2};
    const T::View view{{cfg.world,1,256,2},1,1,body.revision,true};
    std::vector<T::FieldOwnerBinding> bindings;
    for(const auto owner:active.owners()){
        const auto shape=root->derived(owner);
        if(!shape)return {};
        bindings.push_back({owner,bindings.size()+1,shape->owner.revision,1,0});
    }
    const double units=double(cfg.side)*double(cfg.cellCmNumerator)/double(cfg.cellCmDenominator)/2560.;
    const T::Vec2 mouth{lip->centerQ*units,120.};
    const auto width=lip->clearanceQ*units;
    const auto geom=T::FieldTraversalView::build(root,view,origin,input.epoch,std::move(bindings),
        {{mouth.x-width,mouth.z-950.},{mouth.x+width,mouth.z+body.halfHeightCm}},
        [&](const auto& r,const auto& o,const auto& v){
            return r==root&&o.chunk==origin.chunk&&o.revision==origin.revision&&v.receipt==view.receipt&&v.tick==view.tick?
                T::Availability::Valid:T::Availability::Invalid;
        },[](const field::Material&){return uint64_t(0);},64,16384,1048576);
    return geom?findDescentArrival(view,body,*geom,mouth,width,80.,850.):std::nullopt;
}

// Both profiles must accept the same portal variant. This changes neither
// the seed nor the canonical horizontal edge selected by the generation plan.
struct GeneratedEntranceChoice {
    uint8_t variant;
    CandidateSpawn coarse;
    CandidateSpawn fine;
};
inline std::optional<GeneratedEntranceChoice> chooseGeneratedEntrance(const field::Config& cfg,
    const auto& registry,const BiomeConfig& biome,GeometryFixtureInput input,
    const traversal::CapsuleProfile& body,const std::vector<field::Key>& keys,
    size_t maxContourRuns) {
    std::array<field::Config,2> profiles{cfg,cfg};
    profiles[0].side=128;
    profiles[1].side=256;
    // Preserve the actual chunk span, for the supported profile pair.
    if(cfg.cellCmDenominator!=1||uint32_t(cfg.side)*cfg.cellCmNumerator!=1280)return {};
    profiles[0].cellCmNumerator=10;
    profiles[1].cellCmNumerator=5;
    const auto coarse=field::a2::ActiveSet::create(profiles[0],keys,maxContourRuns);
    const auto fine=field::a2::ActiveSet::create(profiles[1],keys,maxContourRuns);
    if(!coarse||!fine)return {};
    for(uint8_t variant=0;variant<8;++variant){
        input.regions.entryChoice=variant;
        const auto low=validateGeneratedEntrance(profiles[0],registry,biome,input,*coarse,body);
        if(!low)continue;
        const auto high=validateGeneratedEntrance(profiles[1],registry,biome,input,*fine,body);
        if(high)return GeneratedEntranceChoice{variant,*low,*high};
    }
    return {};
}
}
