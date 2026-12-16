#pragma once
#include "WorldField/Plan/G3GeometryFixture.h"
#include "WorldField/ActiveSetA.h"

namespace pwg::gp060 {
// Diagnostic only: display generated cells above the existing standalone
// course without replacing its spawn floor, camera witnesses or owner.
inline bool addGeneratedCourse(const field::Config& f,const field::Registry& registry,
    uint64_t epoch,const field::a2::ActiveSet& active,field::Chunks& base) {
    if(!active.isLegacy()||!active.accepts(f)||base.size()!=active.resident().size()||!epoch)
        return false;
    const auto biome=BiomeConfig::create({1,11,12,100,{7}},
        {2,21,22,400,{42}},1,200,40,0);
    if(!biome) return false;
    const GeometryFixtureInput config{{{1,2,200,300,42},11,12,13,900},7,42,epoch,1,240};
    field::Chunks changes;
    for(const auto key:active.resident()) {
        if(key.z!=0) continue;
        const auto current=base.find(key);
        if(current==base.end()||!current->second||current->second->stamp().epoch!=epoch||
            current->second->side()!=128) return false;
        const auto generated=buildGeometryFixtureChunk(f,registry,*biome,config,{key.x,-3});
        if(!generated) return false;
        auto matter=current->second->copyCells();
        // Keep 420cm clear at the original floor. The diagnostic slice is not
        // a new default spawn, a final layout, or a new saved-world format.
        for(uint16_t z=42;z<105;++z) for(uint16_t x=0;x<128;++x) {
            auto& cell=matter[size_t(z)*128+x];
            if(!cell) cell=(*generated)->at(x,z);
        }
        auto next=field::Chunk::create(current->second->stamp(),128,std::move(matter),registry);
        if(!next) return false;
        changes.emplace(key,std::move(next));
    }
    if(changes.size()!=4) return false; // two visible owners plus the two neighboring residents
    for(auto& c:changes) base.find(c.first)->second=std::move(c.second);
    return true;
}
}
