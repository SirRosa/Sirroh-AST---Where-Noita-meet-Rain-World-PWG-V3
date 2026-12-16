#pragma once
#include "WorldField/Plan/G3GeometryFixture.h"
#include "WorldField/ActiveSetA.h"

namespace pwg::gp060 {
// Diagnostic only: display generated cells above the existing standalone
// course without replacing its spawn floor, camera witnesses or owner.
inline bool addGeneratedCourse(const field::Config& f,const field::Registry& registry,
    uint64_t epoch,const field::a2::ActiveSet& active,field::Chunks& base,
    uint16_t bottom,uint16_t thickness,uint16_t half) {
    if(!active.isLegacy()||!active.accepts(f)||base.size()!=active.resident().size()||!epoch||bottom!=2||thickness!=1||half!=12)
        return false;
    const auto biome=BiomeConfig::create({1,11,12,100,{7}},
        {2,21,22,400,{42}},1,200,40,0);
    if(!biome) return false;
    const GeometryFixtureInput config{{{1,2,200,300,42},11,12,13,900},7,42,epoch,1,240};
    field::Chunks changes;
    for(const auto key:active.resident()) {
        if(key.z!=0||key.x<0) continue;
        const auto current=base.find(key);
        if(current==base.end()||!current->second||current->second->stamp().epoch!=epoch||
            current->second->side()!=128) return false;
        const auto generated=buildGeometryFixtureChunk(f,registry,*biome,config,{key.x,-3});
        if(!generated) return false;
        auto matter=current->second->copyCells();
        // A smooth physical envelope, independent of chunk ownership.
        // A single visible lobe and its right halo keep the original bounded
        // number of solver contours. Air witnesses remain real openings.
        const auto wave=[&](uint16_t cell,uint64_t stream) {
            const int64_t global=key.x*128+cell; // active legacy X is -2..1
            auto q=global/24,r=global%24;
            if(r<0) { --q; r+=24; }
            const auto knot=[&](int64_t index) {
                uint64_t mix=14695981039346656037ULL;
                field::hashWord(mix,f.seed^stream);field::hashWord(mix,uint64_t(index));
                mix^=mix>>30;mix*=0xbf58476d1ce4e5b9ULL;mix^=mix>>27;
                mix*=0x94d049bb133111ebULL;mix^=mix>>31;
                return int32_t(mix&255);
            };
            const auto phase=int32_t(r)*256/24;
            const auto w=phase*phase*(768-2*phase)/(256*256);
            return (knot(q)*(256-w)+knot(q+1)*w)/256;
        };
        const int32_t airZ=bottom+thickness+(127-bottom-thickness)/2;
        for(uint16_t x=0;x<128;++x) {
            const int32_t leftDoor=98; // diagnostic control under the roof, not a world layout
            const int32_t shoulder=std::max(0,20-std::abs(int32_t(x)-leftDoor));
            const int32_t lower=48+wave(x,0x4736424f54544f4dULL)*6/255+shoulder;
            const int32_t upper=83+wave(x,0x4736544f50534541ULL)*7/255;
            for(int32_t z=lower;z<upper;++z) {
                bool controlOpening=false;
                for(int32_t i=1;i<=3;++i) {
                    const bool right=i==3;
                    if(key.x!=(right?0:-1)) continue;
                    const int32_t airX=(128-half)*i/4+(right?half:0);
                    const int32_t dx=int32_t(x)-airX,dz=z-airZ;
                    if(dx*dx+dz*dz<=100) controlOpening=true;
                }
                auto& cell=matter[size_t(z)*128+x];
                if(!cell&&!controlOpening) cell=(*generated)->at(x,uint16_t(z));
            }
        }
        auto next=field::Chunk::create(current->second->stamp(),128,std::move(matter),registry);
        if(!next) return false;
        changes.emplace(key,std::move(next));
    }
    if(changes.size()!=2) return false; // one visible owner plus its neighbor
    for(auto& c:changes) base.find(c.first)->second=std::move(c.second);
    return true;
}
}
