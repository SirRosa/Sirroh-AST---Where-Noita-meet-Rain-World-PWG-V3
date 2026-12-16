#pragma once
#include "WorldField/Biome/G1Biome.h"

namespace pwg::gp060::valley {
// Development cross-section, in physical centimetres. Shape before art.
// Stored cells still go through the sole existing material/contour owner.
struct Knot {int x,z;};
template<size_t N> inline int32_t profile(const std::array<Knot,N>& k,int32_t xQ) {
    if(xQ<=2*k.front().x)return 2*k.front().z;
    for(size_t i=1;i<N;++i)if(xQ<=2*k[i].x){
        const auto a=k[i-1],b=k[i];const int span=b.x-a.x;
        return 2*a.z+(b.z-a.z)*(xQ-2*a.x)/span;
    }
    return 2*k.back().z;
}
inline int32_t surface(int32_t xQ) {
    static constexpr std::array<Knot,17> k{{
      {-2560,116},{-1500,212},{-1170,238},{-960,143},{-740,113},
      {-550,35},{-447,10},{-352,10},{-258,-29},{-151,-52},
      {-35,-58},{130,-3},{280,103},{510,198},{815,150},{1090,248},{2560,176}}};
    return profile(k,xQ);
}
inline int32_t approach(int32_t xQ) {
    static constexpr std::array<Knot,15> k{{
        {-240,-35},{-145,-58},{-45,-105},{75,-165},{190,-224},
        {328,-274},{455,-307},{578,-347},{675,-387},{758,-423},
        {842,-447},{924,-461},{1002,-469},{1085,-465},{1150,-460}}};
    return profile(k,xQ);
}
inline int32_t triangle(int32_t q,int32_t cycle) {
    const auto t=(q%cycle+cycle)%cycle;
    return cycle/2-std::abs(t-cycle/2);
}
inline bool cavern(int32_t x,int32_t z,uint64_t seed,uint16_t detailQ) {
    // Smoothly skewed and subtly warped cavities, evaluated in shared
    // coordinates before clipping to a chunk or converting to cells.
    const int32_t wave=triangle(x*2+z+int32_t(seed%569),580)-145;
    const int32_t warp=(wave*std::min<int32_t>(detailQ,96))/290;
    auto hollow=[&](int cx,int cz,int wx,int hz,int lean){
        const int64_t dz=z-2*cz;
        const int64_t dx=x-2*cx-lean*dz/5+warp;
        const int64_t a=2*wx,b=2*hz;
        if(std::abs(dx)>a||std::abs(dz)>b)return false;
        return dx*dx*b*b+dz*dz*a*a<=a*a*b*b;
    };
    return hollow(640,-360,256,123,1) || hollow(835,-410,320,135,-2) ||
        hollow(1000,-501,184,102,2) || hollow(535,-313,162,100,-1);
}
inline bool solid(int32_t xQ,int32_t zQ,uint64_t seed,uint16_t detailQ) {
    if(zQ>=surface(xQ))return false;
    const bool entry=xQ>=-480&&xQ<=2300;
    if(entry){
        const auto foot=approach(xQ);
        // Keep a connected mineral floor for the whole approach; the same
        // route can be walked in reverse. Extra cavity shapes cannot cut it.
        if(zQ<foot)return true;
        const int32_t rim=triangle(xQ+80,620)/12;
        if(zQ<foot+436+rim)return false;
    }
    return !cavern(xQ,zQ,seed,detailQ);
}
inline std::optional<std::shared_ptr<const field::Chunk>> buildChunk(
        const field::Config& f,const field::Registry& registry,const BiomeConfig& biome,
        field::Key key,uint64_t epoch,uint64_t revision,field::MaterialId upper,
        field::MaterialId lower,uint16_t detailQ) {
    // This bounded development slice has no streaming beyond the admitted
    // halo. Do not publish partial geometry or invent further chunks.
    if(key.x< -2||key.x>1||key.z< -2||key.z>1||!supportedBiomeField(f)||
       !epoch||!revision||!registry.find(upper)||!registry.find(lower))return {};
    const int32_t step=BiomeSpanQ/int32_t(f.side);
    const int32_t baseX=int32_t(key.x)*BiomeSpanQ,baseZ=int32_t(key.z)*BiomeSpanQ;
    std::vector<field::MaterialId> cells(size_t(f.side)*f.side);
    for(uint16_t z=0;z<f.side;++z)for(uint16_t x=0;x<f.side;++x){
        const auto lx=uint16_t(x*step+step/2),lz=uint16_t(z*step+step/2);
        // A common 10 cm physical shape grid keeps both profiles equivalent.
        // Finer cells still carry their own material sampling and style.
        constexpr int32_t shapeStepQ=20;
        const auto shapeX=lx/shapeStepQ*shapeStepQ+shapeStepQ/2;
        const auto shapeZ=lz/shapeStepQ*shapeStepQ+shapeStepQ/2;
        if(!solid(baseX+shapeX,baseZ+shapeZ,f.seed,detailQ))continue;
        const auto sample=sampleBiome(f,biome,key,lx,lz);
        if(!sample)return {};
        cells[size_t(z)*f.side+x]=sample->weightB>=32768?lower:upper;
    }
    auto chunk=field::Chunk::create({key,epoch,revision},f.side,std::move(cells),registry);
    if(!chunk)return {};
    return chunk;
}
}
