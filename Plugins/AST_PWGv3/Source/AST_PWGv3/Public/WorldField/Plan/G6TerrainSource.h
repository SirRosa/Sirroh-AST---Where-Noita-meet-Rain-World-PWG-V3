#pragma once
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Plan/G6GuidedWindow.h"
#include "WorldField/Plan/G6MantleShoulderProof.h"

namespace pwg::gp060 {
// One world recipe for terrain publication in all roles. The runtime
// retains its existing renderer, field owner, solver and admission.
struct GuidedTerrainSource {
    field::Config config;
    field::a2::ActiveSet active;
    BoundedGeometryCandidate terrain;
    GuidedWindow128 window;
    int lift=0;
    std::optional<GuidedEgressWitness> egress;
    std::optional<traversal::Vec2> mantleAnchor;
    int mantleSide=0,mantleCells=0;
};
inline std::optional<GuidedTerrainSource> prepareGuidedTerrainSource(
    field::Config base,std::shared_ptr<const field::Registry> registry,
    const field::a2::ActiveSet& normal,uint64_t epoch,uint64_t revision,
    int* why=nullptr,bool publishEastReturn=false,bool publishCompleteBasin=false,bool publishEgress=false,
    bool prototypeMantleShoulder=false){
    if(why)*why=10;
    base.generatorVersion=2;
    base.generatorHash=GuidedWorldHash;
    if((publishEastReturn&&publishCompleteBasin)||(publishEgress&&!publishCompleteBasin)||
       (prototypeMantleShoulder&&!publishEgress)||
       !base.valid()||!registry||!normal.accepts(base)||!epoch||!revision||
       base.side!=128||base.cellCmNumerator!=10||base.cellCmDenominator!=1)return {};
    const auto biome=BiomeConfig::create({1,11,12,100,{7}},
        {2,21,22,400,{42}},1,180,90,540,0,true);
    if(!biome)return {};
    std::optional<GuidedWindow128> window;
    std::optional<GuidedEgressWitness> egress;
    std::optional<traversal::Vec2> mantleAnchor;
    int mantleSide=0,mantleCells=0;
    auto active=normal;
    if(publishEgress){
        base.generatorHash=GuidedEgressWorldHash;
        auto found=generateVerifiedGuidedEgress(base,registry,*biome,epoch,revision);
        if(!found){if(why)*why=81;return {};}
        if(prototypeMantleShoulder){
            auto alternate=prepareMantleShoulderProof(base,registry,*found,epoch,revision);
            if(!alternate){if(why)*why=82;return {};}
            found=std::move(alternate->result);
            mantleAnchor=alternate->anchor;mantleSide=alternate->side;mantleCells=alternate->cells;
            base.generatorVersion=3; // distinct development recipe identity
        }
        auto basin=field::a2::ActiveSet::createGuidedEgressLocal(base,found->witness.runs,prototypeMantleShoulder);
        if(!basin)return {};
        active=std::move(*basin);egress=found->witness;window=std::move(found->candidate.window);
    }else window=buildGuidedWindow128(base,*registry,*biome,epoch,revision);
    if(!window)return {};
    if(publishCompleteBasin&&!publishEgress){
        if(base.seed!=3367||window->fingerprint!=0xbad74e9eb43756efULL||window->entranceRegionX!=0)return {};
        auto basin=field::a2::ActiveSet::createGuidedBasinLocal(base);
        if(!basin)return {};
        active=std::move(*basin);
    }else if(publishEastReturn){
        // Publish the added, already-generated eastern cave owner with
        // the original three, atomically in the existing active-set budget.
        // Never present a fallback hole as a complete return corridor.
        if(base.seed!=3367||window->fingerprint!=0xbad74e9eb43756efULL||window->entranceRegionX!=0)return {};
        auto east=field::a2::ActiveSet::create(base,{{-1,0},{0,-1},{0,0},{1,-1}},normal.maxRuns());
        if(!east)return {};
        active=std::move(*east);
    }
    int lift=0,reason=10;
    auto terrain=admitGuided128(base,registry,*window,active,epoch,revision,lift,&reason);
    if(!publishCompleteBasin&&!publishEastReturn&&!terrain&&reason==100+int(field::PublishError::Budget)){
        // Keep both surface owners and the owner below the entrance;
        // never increase the existing contour budget or amend the mask.
        const auto reduced=window->entranceRegionX==0
            ?field::a2::ActiveSet::create(base,{{-1,0},{0,-1},{0,0}},normal.maxRuns())
            :field::a2::ActiveSet::create(base,{{-1,-1},{-1,0},{0,0}},normal.maxRuns());
        if(reduced){
            terrain=admitGuided128(base,registry,*window,*reduced,epoch,revision,lift,&reason);
            if(terrain)active=*reduced;
        }
    }
    if(why)*why=reason;
    // Initial geometry remains the exact approved field; the difference
    // between this count and the local cap is only transient cut capacity.
    if(!terrain||(publishCompleteBasin&&terrain->contourRuns!=active.guidedInitialRuns())||
       (egress&&lift!=egress->lift))return {};
    return GuidedTerrainSource{base,std::move(active),std::move(*terrain),std::move(*window),lift,std::move(egress),mantleAnchor,mantleSide,mantleCells};
}
} // namespace pwg::gp060
