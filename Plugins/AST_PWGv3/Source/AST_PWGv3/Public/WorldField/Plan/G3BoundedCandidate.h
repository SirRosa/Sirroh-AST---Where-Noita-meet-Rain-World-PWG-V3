#pragma once
#include "WorldField/Plan/G3GeometryFixture.h"
#include "WorldField/ActiveSetA.h"

namespace pwg::gp060 {
struct BoundedGeometryCandidate {
    field::Chunks cells;
    uint16_t skirtQ,chamberRadiusQ;
    size_t contourRuns;
};
// Fresh bounded base only. Preserve the region plan, portal anchors and
// protected routes across detail tiers. Never install a partial candidate.
inline std::optional<BoundedGeometryCandidate> prepareBoundedGeometry(
    const field::Config& f,std::shared_ptr<const field::Registry> registry,
    const BiomeConfig& biome,GeometryFixtureInput input,const field::a2::ActiveSet& active) {
    if(!registry||!active.accepts(f)||!input.epoch||!input.revision||
       active.resident().size()>36||active.cells()>1024*1024) return {};
    for(uint8_t tier=0;tier<3;++tier) {
        auto adjusted=input;
        adjusted.diagnosticSkirtQ=tier==2?0:uint16_t(input.diagnosticSkirtQ>>tier);
        adjusted.chamberRadiusQ=tier==2?0:uint16_t(input.chamberRadiusQ>>tier);
        if(tier&&input.diagnosticSkirtQ==adjusted.diagnosticSkirtQ&&
                 input.chamberRadiusQ==adjusted.chamberRadiusQ) break;
        field::Chunks chunks;
        for(auto key:active.resident()) {
            auto chunk=buildGeometryFixtureChunk(f,*registry,biome,adjusted,key);
            if(!chunk) return {}; // malformed inputs and missing neighbors don't become air
            chunks.emplace(key,std::move(*chunk));
        }
        auto store=field::FieldStore::create(f,registry,chunks,active.fieldLimits());
        if(!store) return {};
        auto terrain=store->prepare(store->read(),1,1,{},active.owners());
        if(terrain.error==field::PublishError::Budget) continue;
        if(terrain.error!=field::PublishError::None) return {};
        const auto candidate=terrain.prepared.preview();
        if(!candidate||!active.acceptsRoot(*candidate,input.epoch)) return {};
        size_t runs=0;
        for(auto key:active.owners()) {
            auto contour=candidate->derived(key);
            if(!contour) return {};
            runs+=contour->runs.size();
        }
        if(!runs||runs>active.maxRuns()) return {};
        return BoundedGeometryCandidate{std::move(chunks),adjusted.diagnosticSkirtQ,
                                      adjusted.chamberRadiusQ,runs};
    }
    return {};
}
}
