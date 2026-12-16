#pragma once
#include "WorldField/Plan/G6ValleySilhouette.h"

namespace pwg::gp060::wide {
inline constexpr uint64_t GeneratorHash=0x4750303630574944ULL;
inline constexpr int CanonicalPitchQ=20;
struct Variation {int westCrest,eastCrest,westVaultX,eastVaultX,upperVaultZ;};
inline uint64_t mix(uint64_t u){
    u^=u>>30;u*=0xbf58476d1ce4e5b9ULL;u^=u>>27;u*=0x94d049bb133111ebULL;return u^(u>>31);
}
inline Variation choose(uint64_t seed){
    // Small deterministic physical variation survives the contour detail tier.
    // Seed 847 remains the witnessed reference, not a bespoke runtime bypass.
    const auto delta=[&](uint64_t role,int range){
        const auto offset=int(mix(seed^role)&127)-int(mix(847ULL^role)&127);
        return offset*range/127;
    };
    return {delta(0x57455354ULL,90),delta(0x45415354ULL,110),delta(0x4c454e5357ULL,55),
        delta(0x4c454e5345ULL,60),delta(0x5550504552ULL,32)};
}
inline constexpr Variation Reference{};
inline int32_t skyline(int32_t x,const Variation& v=Reference) {
    static constexpr std::array<valley::Knot,25> profile{{
        {-3840,388},{-2610,445},{-2310,485},{-2200,419},{-1940,446},
        {-1660,380},{-1350,303},{-1230,327},{-940,214},{-790,176},
        {-540,55},{-452,11},{-345,11},{-179,39},{90,113},
        {281,173},{438,336},{660,476},{914,510},{1215,486},
        {1480,594},{1720,580},{1935,674},{2390,599},{3840,408}}};
    // Thicker shoulders read as enclosing masses rather than thin ledges.
    // The valley bottom and the two mouths are not lifted.
    static constexpr std::array<valley::Knot,13> shoulders{{
        {-3840,290},{-2470,265},{-1600,180},{-1120,0},{-680,0},
        {160,0},{380,0},{640,130},{1030,210},{1570,260},
        {2100,240},{2440,310},{3840,235}}};
    const std::array<valley::Knot,13> contextual{{
        {-3840,0},{-2560,0},{-2200,v.westCrest},{-1750,v.westCrest/2},
        {-1120,0},{-340,0},{310,0},{715,v.eastCrest/3},{1220,v.eastCrest},
        {1860,v.eastCrest*2/3},{2290,v.eastCrest/3},{2560,0},{3840,0}}};
    return valley::profile(profile,x)+valley::profile(shoulders,x)+valley::profile(contextual,x);
}
inline int32_t upperAscent(int32_t x) {
    // Rock floor that rises into the existing high chamber, without filling
    // either lower gallery or turning the narrow entry into a staircase actor.
    static constexpr std::array<valley::Knot,9> ramp{{
        {1510,77},{1595,90},{1700,125},{1820,181},{1955,244},
        {2080,298},{2205,357},{2310,391},{2420,391}}};
    return valley::profile(ramp,x);
}
inline bool rooms(int32_t x,int32_t z,uint64_t seed,uint16_t detailQ,const Variation& v) {
    const auto warp=(valley::triangle(x+z*2+int32_t(seed%661),560)-140)*
        std::min<int32_t>(detailQ,96)/420;
    const auto lens=[&](int cx,int cz,int wx,int hz,int lean){
        const int64_t dz=z-2*cz;
        const int64_t dx=x-2*cx-lean*dz/6+warp;
        const int64_t a=2*wx,b=2*hz;
        if(std::abs(dx)>a||std::abs(dz)>b)return false;
        return dx*dx*b*b+dz*dz*a*a<=a*a*b*b;
    };
    // Two chambers under the west shoulder. The lowest one widens where
    // the exterior cut goes under the upper ridge.
    const std::array<valley::Knot,6> west{{
        {-2460,127},{-2020,110},{-1620,96},{-1280,106},{-960,142},{-765,169}}};
    const int32_t westFloor=valley::profile(west,x);
    const bool westPass=x>=-4160&&x<=-1530&&z>=westFloor&&z<westFloor+430;
    const bool westRoom=(lens(-1910+v.westVaultX,259,489,116,-1)||lens(-1370+v.westVaultX/2,236,423,105,1))&&z>=westFloor;
    // The eastern shoulder rises over the mouth and shelters a pair of rooms
    // at two levels, joined by an oblique neck; no walls outside this body.
    const std::array<valley::Knot,7> east{{
        {310,182},{565,146},{868,103},{1180,70},{1460,72},{1850,105},{2290,128}}};
    const int32_t eastFloor=valley::profile(east,x);
    const bool eastPass=x>=620&&x<=4370&&z>=eastFloor&&z<eastFloor+432;
    const bool eastRoom=(lens(1020+v.eastVaultX/2,235,590,158,1)||lens(1825+v.eastVaultX,256,498,139,-2))&&z>=eastFloor;
    const bool upper=lens(2060,460,405,118,-1)||lens(1690,382,247,126,3)||
        lens(2100,590+v.upperVaultZ,270,140,-2)||lens(1780,622+v.upperVaultZ/2,228,104,1);
    // The ramp begins beyond the previously verified lower stopping point.
    // Preserve the actual solid support while the same gallery opens above it.
    if(x>=3020&&x<=4840){
        const auto floor=upperAscent(x);
        if(z<floor)return false;
        if(z<floor+452)return true;
    }
    const bool westPocket=lens(-1990+v.westVaultX/2,415,202,97,-2)||
        lens(-1880+v.westVaultX/2,365,136,82,2);
    return westPass||westRoom||westPocket||eastPass||eastRoom||upper;
}
inline bool mineralRibs(int32_t x,int32_t z,const Variation& v) {
    // Tall tapered roots of the rock volume, not sprites: broad at their
    // roof attachment, thin toward a solid tip, and outside the walk belts.
    const auto tongue=[&](int cx,int tip,int cz,int anchor,int width){
        if(z<2*tip||z>2*anchor)return false;
        const int span=anchor-tip, height=z-2*tip;
        const int32_t center=2*cx+(anchor-cz)*height/span;
        const int32_t half=36+width*height/span; // connected tip on the 20 cm worst-case grid
        return std::abs(x-center)<=half;
    };
    return tongue(-1790+v.westVaultX/3,304,588,476,62)||
           tongue(-1890+v.westVaultX/3,371,563,505,49)||
           tongue(1790+v.eastVaultX/4,611,734,805,75)||
           tongue(1900+v.eastVaultX/4,678,800,860,60);
}
inline bool solid(int32_t x,int32_t z,uint64_t seed,uint16_t detailQ,const Variation& v) {
    return z<skyline(x,v)&&(mineralRibs(x,z,v)||!rooms(x,z,seed,detailQ,v));
}
inline std::optional<std::shared_ptr<const field::Chunk>> buildChunk(
        const field::Config& f,const field::Registry& registry,const BiomeConfig& biome,
        field::Key key,uint64_t epoch,uint64_t revision,field::MaterialId upper,
        field::MaterialId lower,uint16_t detailQ) {
    if(key.x< -3||key.x>2||key.z< -1||key.z>1||!supportedBiomeField(f)||
       !epoch||!revision||!registry.find(upper)||!registry.find(lower))return {};
    const int32_t step=BiomeSpanQ/int32_t(f.side);
    const int32_t x0=int32_t(key.x)*BiomeSpanQ,z0=int32_t(key.z)*BiomeSpanQ;
    const auto variant=choose(f.seed);
    std::vector<field::MaterialId> cells(size_t(f.side)*f.side);
    for(uint16_t z=0;z<f.side;++z) for(uint16_t x=0;x<f.side;++x) {
        const auto lx=uint16_t(x*step+step/2),lz=uint16_t(z*step+step/2);
        // Share the physical topology between render densities. If the
        // four-owner envelope is full, only simplify the contour sampling,
        // never the reserved height of a passage.
        const int32_t grid=detailQ?CanonicalPitchQ:2*CanonicalPitchQ;
        const int32_t sx=lx/grid*grid+grid/2,sz=lz/grid*grid+grid/2;
        if(!solid(x0+sx,z0+sz,f.seed,detailQ,variant))continue;
        const auto sample=sampleBiome(f,biome,key,lx,lz);
        if(!sample)return {};
        cells[size_t(z)*f.side+x]=sample->weightB>=32768?lower:upper;
    }
    auto chunk=field::Chunk::create({key,epoch,revision},f.side,std::move(cells),registry);
    if(!chunk)return {};
    return chunk;
}
}
