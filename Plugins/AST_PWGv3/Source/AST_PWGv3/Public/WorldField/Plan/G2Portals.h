#pragma once
#include "WorldField/Field.h"

namespace pwg::gp060 {
struct RegionKey {
    int64_t x,z;
    friend bool operator==(RegionKey a,RegionKey b) { return a.x==b.x&&a.z==b.z; }
    friend bool operator<(RegionKey a,RegionKey b) { return a.x<b.x||(a.x==b.x&&a.z<b.z); }
};
struct EdgeKey {
    RegionKey lo,hi;
    uint8_t axis;
    friend bool operator==(const EdgeKey& a,const EdgeKey& b) {
        return a.lo==b.lo&&a.hi==b.hi&&a.axis==b.axis;
    }
};
struct Portal {
    EdgeKey edge;
    uint32_t ordinal;
    // Edge-local offset only; physical address is resolved by the owning region.
    uint16_t centerQ,widthQ,clearanceQ;
    uint8_t directionMask; // bit 0: lo -> hi; bit 1: hi -> lo
    field::MaterialId surround;
    friend bool operator==(const Portal& a,const Portal& b) {
        return a.edge==b.edge&&a.ordinal==b.ordinal&&a.centerQ==b.centerQ&&
            a.widthQ==b.widthQ&&a.clearanceQ==b.clearanceQ&&
            a.directionMask==b.directionMask&&a.surround==b.surround;
    }
};
struct PortalConfig {
    uint32_t version;
    uint8_t regionChunks;
    uint16_t widthQ,clearanceQ;
    field::MaterialId surround;
};
inline std::optional<EdgeKey> canonicalEdge(RegionKey a,RegionKey b) {
    if(b<a) std::swap(a,b);
    int64_t adjacent=0;
    if(a.z==b.z&&field::add(a.x,1,adjacent)&&adjacent==b.x) return EdgeKey{a,b,0};
    if(a.x==b.x&&field::add(a.z,1,adjacent)&&adjacent==b.z) return EdgeKey{a,b,1};
    return {};
}
inline std::optional<Portal> planPortal(const field::Config& f,const PortalConfig& c,
    EdgeKey edge,uint32_t ordinal) {
    const auto canonical=canonicalEdge(edge.lo,edge.hi);
    if(!f.valid() || uint64_t(f.side)*f.cellCmNumerator!=1280ULL*f.cellCmDenominator ||
       !canonical || !(*canonical==edge) || !c.version || !c.regionChunks ||
       c.regionChunks>16 || !c.widthQ || !c.clearanceQ || !c.surround || ordinal!=0) return {};
    const uint32_t span=2560U*c.regionChunks;
    const uint32_t guard=1U+std::max((uint32_t(c.widthQ)+1)/2,uint32_t(c.clearanceQ));
    if(2*guard>=span) return {};
    uint64_t h=14695981039346656037ULL;
    for(uint64_t word:std::array<uint64_t,10>{0x4732504f5254414cULL,f.seed,c.version,
        c.regionChunks,c.widthQ,c.clearanceQ,c.surround,uint64_t(edge.lo.x),
        uint64_t(edge.lo.z),edge.axis}) field::hashWord(h,word);
    h^=h>>30; h*=0xbf58476d1ce4e5b9ULL; h^=h>>27;
    h*=0x94d049bb133111ebULL; h^=h>>31;
    return Portal{edge,ordinal,uint16_t(guard+h%(span-2*guard)),c.widthQ,c.clearanceQ,3,c.surround};
}
inline std::optional<std::array<Portal,4>> regionPortals(const field::Config& f,
    const PortalConfig& c,RegionKey region) {
    std::array<Portal,4> result{};
    constexpr int dx[]={-1,0,1,0},dz[]={0,-1,0,1};
    for(size_t i=0;i<result.size();++i) {
        RegionKey neighbor;
        if(!field::add(region.x,dx[i],neighbor.x)||!field::add(region.z,dz[i],neighbor.z)) return {};
        const auto edge=canonicalEdge(region,neighbor);
        if(!edge) return {};
        const auto p=planPortal(f,c,*edge,0);
        if(!p) return {};
        result[i]=*p;
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b) {
        if(a.edge.lo<b.edge.lo) return true;
        if(b.edge.lo<a.edge.lo) return false;
        return a.edge.hi<b.edge.hi;
    });
    return result;
}
}
