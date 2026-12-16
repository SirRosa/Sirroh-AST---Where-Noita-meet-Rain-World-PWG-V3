#pragma once
#include "WorldField/Field.h"
#include <algorithm>
#include <cstdint>

namespace pwg::gp060::erosion {
// Prototype density field for the opt-in shape preview. Every cell is
// evaluated from the same world coordinates; no chamber primitive, AABB,
// tube, bank polygon, or post-render smoothing defines its boundary.
inline int32_t texture(uint64_t seed,int32_t x,int32_t z,int32_t sx,int32_t sz){
    const auto divide=[](int32_t q,int32_t size){
        const auto n=q/size,r=q%size;
        return std::pair<int32_t,int32_t>{n-(r<0),r<0?r+size:r};
    };
    const auto [ix,rx]=divide(x,sx);const auto [iz,rz]=divide(z,sz);
    const auto hash=[&](int32_t a,int32_t b){
        uint64_t h=14695981039346656037ULL;
        field::hashWord(h,seed);field::hashWord(h,uint64_t(a));field::hashWord(h,uint64_t(b));
        h^=h>>30;h*=0xbf58476d1ce4e5b9ULL;h^=h>>27;
        h*=0x94d049bb133111ebULL;h^=h>>31;
        return int32_t(h&255)-128;
    };
    const auto lerp=[](int32_t a,int32_t b,int32_t t,int32_t span){
        const int64_t p=int64_t(t)*4096/span;
        const int64_t v=p*p*(12288-2*p)/(4096LL*4096LL);
        return a+int32_t((b-a)*v/4096);
    };
    const auto near=lerp(hash(ix,iz),hash(ix+1,iz),rx,sx);
    const auto far=lerp(hash(ix,iz+1),hash(ix+1,iz+1),rx,sx);
    return lerp(near,far,rz,sz);
}

inline bool solid(uint64_t seed,int32_t x,int32_t z,int32_t surface){
    if(z>surface)return false;
    const auto foldX=x+texture(seed^0x4c41544552414cULL,x,z,2990,2320)*8;
    const auto foldZ=z+texture(seed^0x56455254494345ULL,x,z,1920,2650)*7;
    const auto basin=texture(seed^0x4b415253544944ULL,foldX,foldZ,3490,2550);
    const auto block=texture(seed^0x524f434b4d4153ULL,foldX+foldZ/3,foldZ-foldX/7,1760,1800);
    const auto bedding=texture(seed^0x42454453545241ULL,foldX,foldZ+foldX/3,1540,498);
    const auto fractures=texture(seed^0x46524143545552ULL,foldX-foldZ/2,foldZ,330,1320);
    const auto wear=texture(seed^0x57454154484552ULL,x,z+x/6,470,260);
    const auto debris=texture(seed^0x45444745475241ULL,x-z/4,z,134,116);
    // Water-rich bands weather faster. Their position folds with the
    // bedrock; stronger beds and fractures still set the actual contour.
    const auto softBed=texture(seed^0x57415445524245ULL,foldX/2,foldZ,2450,1370);
    const auto drainage=texture(seed^0x4441594c494748ULL,foldX-foldZ/5,foldZ,2430,3100);
    const auto depth=surface-z;
    const auto buttress=texture(seed^0x535550504f525442ULL,foldX-foldZ/4,foldZ,1900,4360);
    const auto sideExposure=texture(seed^0x524156494e454655ULL,x-foldZ/4,foldZ,1610,4550);
    // The shallow crust and broad rock folds are part of the continuous
    // strength field. Where a vertical fracture carries water to the
    // surface, it outweighs the crust and daylight reaches the air below.
    const int32_t nearSurface=std::max(0,1080-depth)*4/5;
    const int32_t rootedDepth=std::max(0,depth-3820)/4;
    const int32_t skylight=std::max(0,sideExposure-18)*std::max(0,1460-depth)/105;
    const auto gallery=texture(seed^0x4445455047524f54ULL,foldX-foldZ/4,foldZ,4100,1430);
    const int32_t strength=143+block*2-basin*3-softBed*2+bedding+fractures/2+wear/2+debris/4
        +nearSurface+rootedDepth+std::max(0,buttress-2)*2-skylight-std::max(0,drainage-48)/3
        -std::max(0,gallery+20)*2;
    return strength>0;
}

// Close only tiny trapped air pores inside the native rock envelope. This
// is a draft cave-mask rule, not terrain detachment or runtime behavior.
inline void closeTrappedPores(std::vector<uint8_t>& rock,const std::vector<uint8_t>& base,int w,int h){
    if(w<2||h<2||rock.size()!=size_t(w)*h||rock.size()!=base.size())return;
    std::vector<uint8_t> visited(rock.size());
    std::vector<size_t> open;
    for(size_t p=0;p<rock.size();++p){
        if(rock[p]||visited[p])continue;
        bool crosses=false;
        open.clear();open.push_back(p);visited[p]=1;
        const auto visit=[&](size_t j){if(!rock[j]&&!visited[j]){open.push_back(j);visited[j]=1;}};
        for(size_t k=0;k<open.size();++k){
            const auto v=open[k],x=v%w,z=v/w;
            if(!base[v]||!x||x+1==size_t(w)||!z||z+1==size_t(h))crosses=true;
            if(x)visit(v-1);if(x+1<size_t(w))visit(v+1);
            if(z)visit(v-w);if(z+1<size_t(h))visit(v+w);
        }
        if(!crosses&&open.size()<135)for(auto i:open)rock[i]=1;
    }
}
}
