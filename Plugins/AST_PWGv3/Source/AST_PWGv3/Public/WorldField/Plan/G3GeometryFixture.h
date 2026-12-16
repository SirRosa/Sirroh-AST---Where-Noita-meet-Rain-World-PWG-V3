#pragma once
#include "WorldField/Biome/G1Biome.h"
#include "WorldField/Plan/G2RegionPlan.h"

namespace pwg::gp060 {
// Computes fresh candidate cells only. Does not publish a root, touch a save,
// decide gameplay passage or change ownership. Explicit diagnostic fixture input.
struct GeometryFixtureInput {
    RegionConfig regions;
    field::MaterialId upperSolid, lowerSolid;
    uint64_t epoch,revision;
};
inline std::optional<std::shared_ptr<const field::Chunk>> buildGeometryFixtureChunk(
    const field::Config& f,const field::Registry& registry,const BiomeConfig& biome,
    const GeometryFixtureInput& in,field::Key key) {
    if(!supportedBiomeField(f)||!in.epoch||!in.revision||
       !in.regions.portals.regionChunks||in.regions.portals.regionChunks>16||
       !((f.side==128&&uint64_t(f.cellCmNumerator)==10ULL*f.cellCmDenominator)||
          (f.side==256&&uint64_t(f.cellCmNumerator)==5ULL*f.cellCmDenominator))) return {};
    for(auto id:{in.upperSolid,in.lowerSolid,in.regions.portals.surround}) {
        const auto* m=registry.find(id);
        if(!m||!m->solid) return {};
    }
    const auto regionSize=int64_t(in.regions.portals.regionChunks);
    const auto splitRegion=[&](int64_t x) {
        auto q=x/regionSize,r=x%regionSize;
        if(r<0) { --q; r+=regionSize; }
        return std::pair<int64_t,int32_t>{q,int32_t(r)};
    };
    const auto rx=splitRegion(key.x),rz=splitRegion(key.z);
    const auto chunkX=rx.second*2560,chunkZ=rz.second*2560;
    const auto step=2560/int32_t(f.side),span=int32_t(regionSize)*2560;
    std::vector<uint8_t> tags(size_t(f.side)*f.side,0);
    // Material=1, support=2, air path=3. Taking a max makes mask arbitration
    // order independent and ensures clearance always wins across region owners.
    const auto mark=[&](const PlanVolume& v,int32_t ox,int32_t oz) {
        const auto first=[&](int32_t q) {
            q-=step/2;
            if(q<=0) return 0;
            return std::min(int32_t(f.side),(q+step-1)/step);
        };
        const auto x0=first(v.min.x+ox),x1=first(v.maxExclusive.x+ox);
        const auto z0=first(v.min.z+oz),z1=first(v.maxExclusive.z+oz);
        const uint8_t tag=v.role==VolumeRole::Clearance?3:v.role==VolumeRole::Support?2:1;
        for(auto z=z0;z<z1;++z) for(auto x=x0;x<x1;++x) {
            auto& current=tags[size_t(z)*f.side+x];
            current=std::max(current,tag);
        }
    };
    for(int32_t dz=-1;dz<=1;++dz) for(int32_t dx=-1;dx<=1;++dx) {
        // Only calculate neighbor plans whose maximum border reach can affect this chunk.
        const auto influence=int32_t(std::max(uint32_t(in.regions.portals.clearanceQ),
                              (uint32_t(in.regions.portals.widthQ)+1)/2))+3;
        if((dx<0&&chunkX>=influence)||(dx>0&&span-chunkX-2560>=influence)||
           (dz<0&&chunkZ>=influence)||(dz>0&&span-chunkZ-2560>=influence)) continue;
        RegionKey neighbor;
        if(!field::add(rx.first,dx,neighbor.x)||!field::add(rz.first,dz,neighbor.z)) return {};
        const auto plan=planRegion(f,in.regions,neighbor);
        if(!plan) return {};
        for(const auto& v:plan->volumes) mark(v,dx*span-chunkX,dz*span-chunkZ);
    }
    std::vector<field::MaterialId> cells(tags.size());
    for(uint16_t z=0;z<f.side;++z) for(uint16_t x=0;x<f.side;++x) {
        const auto i=size_t(z)*f.side+x;
        if(tags[i]==3) continue;
        if(tags[i]) { cells[i]=in.regions.portals.surround; continue; }
        const auto sample=sampleBiome(f,biome,key,uint16_t(x*step+step/2),uint16_t(z*step+step/2));
        if(!sample) return {};
        if(sample->depthQ>=0) cells[i]=sample->weightB>=32768?in.lowerSolid:in.upperSolid;
    }
    auto chunk=field::Chunk::create({key,in.epoch,in.revision},f.side,std::move(cells),registry);
    if(!chunk) return {};
    return chunk;
}
}
