#pragma once
#include "WorldField/Field.h"

namespace pwg::gp060::weathering {
// Fixed-point susceptibility in two independent scales. Broad weak beds
// are roughly horizontal; steep cleavage and harder ribs break their edges.
inline int32_t wrapChunk(int64_t c){return int32_t((c%4096+4096)%4096);}
inline int32_t lattice(uint64_t seed,int32_t x,int32_t z,int32_t sx,int32_t sz){
    const auto floor=[](int32_t q,int32_t length){
        const auto n=q/length,r=q%length;
        return std::pair<int32_t,int32_t>{n-(r<0),r<0?r+length:r};
    };
    const auto [ix,tx]=floor(x,sx);const auto [iz,tz]=floor(z,sz);
    const auto k=[&](int32_t a,int32_t b){
        uint64_t h=14695981039346656037ULL;
        field::hashWord(h,seed);field::hashWord(h,uint64_t(a));field::hashWord(h,uint64_t(b));
        h^=h>>30;h*=0xbf58476d1ce4e5b9ULL;h^=h>>27;
        h*=0x94d049bb133111ebULL;h^=h>>31;
        return int32_t(h&255)-128;
    };
    const auto lerp=[](int32_t a,int32_t b,int32_t t,int32_t span){
        return a+(b-a)*t/span;
    };
    return lerp(lerp(k(ix,iz),k(ix+1,iz),tx,sx),lerp(k(ix,iz+1),k(ix+1,iz+1),tx,sx),tz,sz);
}
struct Beds {int32_t open,ledge,cleft;};
inline Beds at(uint64_t seed,field::Key key,int32_t lx,int32_t lz){
    const int32_t x=wrapChunk(key.x)*2560+lx,z=wrapChunk(key.z)*2560+lz;
    const auto weak=lattice(seed^0x42454444494e47ULL,x,z+x/5,720,195);
    const auto swell=lattice(seed^0x45524f53494f4eULL,x,z,1100,680);
    const auto ledge=lattice(seed^0x4c45444745435554ULL,x+z/3,z-x/8,330,130);
    const auto cleft=lattice(seed^0x4652414354555245ULL,x-z/2,z,130,570);
    return {weak+swell*2,ledge,cleft};
}
}
