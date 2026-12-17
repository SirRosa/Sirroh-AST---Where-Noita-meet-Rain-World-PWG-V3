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

// Broad openings are a separate landform, not enlarged route apertures.
// One chamber per wide valley band. Some bands also expose a ravine to
// daylight. Both faces are independent beds, not a closed oval mask.
enum class Form { Unchanged, Cut, Daylight, PreserveNative };
struct LandformColumn {
    int32_t x=0,offset=0,high=0,low=0,tips=0;
    uint64_t dice=0;
    int64_t center=0;
};
inline LandformColumn landformColumn(uint64_t seed,int64_t chunkX,int32_t lx){
    constexpr int64_t cellSpan=2560,bandSpan=4*cellSpan;
    // Localize without multiplying the unbounded world chunk address.
    auto band=chunkX/4,remainder=chunkX%4;
    if(remainder<0){--band;remainder+=4;}
    remainder+=2;
    if(remainder>=4){remainder-=4;++band;}
    const int64_t at=remainder*cellSpan+lx;
    const int32_t wx=wrapChunk(chunkX)*2560+lx;
    const auto mix=[&](uint64_t role){
        uint64_t h=14695981039346656037ULL;
        field::hashWord(h,seed^role);field::hashWord(h,uint64_t(band));
        h^=h>>30;h*=0xbf58476d1ce4e5b9ULL;h^=h>>27;
        h*=0x94d049bb133111ebULL;return h^(h>>31);
    };
    const auto dice=mix(0x4f50454e5641554cULL);
    const int64_t center=bandSpan/2+int32_t(dice%1701)-850;
    return {wx,int32_t(at-center),
        lattice(seed^0x4849474842414e4bULL,wx,-930,610,245),
        lattice(seed^0x4c4f5742414e4bULL,wx,-2630,790,315),
        lattice(seed^0x42414e4b45444745ULL,wx,-1500,230,390),dice,center};
}
inline Form openLandform(uint64_t seed,const LandformColumn& column,int32_t z){
    const auto wx=column.x;
    const auto dice=column.dice;
    const auto center=column.center;
    const auto at=center+column.offset;
    const int32_t drift=lattice(seed^0x4445505448504c4eULL,wx,z,1110,630)*4;
    const int32_t u=int32_t(at-center)+drift;
    const int32_t left=1900+int32_t((dice>>10)%800),right=1800+int32_t((dice>>20)%900);
    // Opposite exits taper on different runs; large central span stays open.
    const int32_t visibleWidth=u<0?left:right;
    const int32_t edge=std::max(0,visibleWidth-std::abs(u));
    const auto floorFold=lattice(seed^0x464c4f4f52424544ULL,wx,z+wx/8,810,260);
    const auto roofFold=lattice(seed^0x524f4f4652454252ULL,wx,z-wx/7,590,370);
    const auto rib=lattice(seed^0x524f434b42555454ULL,wx+z/2,z,410,950);
    const int32_t floor=-3420+int32_t((dice>>30)%681)-340+u/6+floorFold*3;
    const int32_t roof=-900+int32_t((dice>>40)%501)-250+u/9+roofFold*4;
    // Retain original ribs at the sides, not bridges inserted into the void.
    // The banks keep interleaved layers of original rock on different
    // elevations. They narrow inward, with undercuts and a clear air gap.
    // These are protected from this landform's cut, never filled pixels.
    const int32_t rightTip=430+int32_t((dice>>45)%620)-310;
    const int32_t leftTip=-690+int32_t((dice>>54)%651)-325;
    const int32_t bankX=int32_t(at-center);
    const int32_t rightIn=bankX-rightTip,leftIn=leftTip-bankX;
    const auto high=column.high,low=column.low,tips=column.tips;
    const int32_t rightTop=-1420+int32_t((dice>>40)%501)-250+std::max(0,rightIn)/5+high*3+tips/2;
    const int32_t rightThickness=std::min(1110,std::max(0,rightIn*2/3+270+high/2));
    const int32_t leftTop=-2690+int32_t((dice>>30)%681)-340+std::max(0,leftIn)/4+low*3+tips;
    const int32_t leftThickness=std::min(1040,std::max(0,leftIn*2/3+245-low/2));
    const bool ledgeFromRight=rightIn>tips&&z<rightTop&&z>rightTop-rightThickness;
    const bool ledgeFromLeft=leftIn>tips&&z<leftTop&&z>leftTop-leftThickness;
    if(ledgeFromRight||ledgeFromLeft)return Form::PreserveNative;
    const auto narrowing=std::max(0,rib-36)*5;
    const auto openEdge=std::min(1060,edge*2);
    if((dice&3U)!=0){
        const int32_t ravineCenter=int32_t(center)+((dice&4U)?1750:-1830);
        const int32_t depth=std::max(0,-z);
        const int32_t lip=int32_t(at)-ravineCenter+z/5+roofFold*3;
        const int32_t half=std::max(0,1240-depth/3)+floorFold;
        if(z>-2340+floorFold*3&&std::abs(lip)<half)return Form::Daylight;
    }
    if(edge>0&&z>floor+(1060-openEdge)*3/4+narrowing&&
       z<roof-(1060-openEdge)*3/4) return Form::Cut;
    return Form::Unchanged;
}
inline Form openLandform(uint64_t seed,field::Key key,int32_t lx,int32_t lz){
    if(key.z< -3||key.z>0)return Form::Unchanged;
    return openLandform(seed,landformColumn(seed,key.x,lx),int32_t(key.z)*2560+lz);
}
}
