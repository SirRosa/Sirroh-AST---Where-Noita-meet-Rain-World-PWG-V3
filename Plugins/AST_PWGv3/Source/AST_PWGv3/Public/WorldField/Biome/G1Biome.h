#pragma once
#include "WorldField/Field.h"

namespace pwg::gp060 {
inline constexpr uint16_t BiomeSpanQ = 2560;

struct BiomeProfile {
    uint32_t familyId, surfaceVariant, deepVariant;
    int64_t deepFromQ;
    std::vector<field::MaterialId> materials;
};
struct BiomeSample {
    uint32_t familyA,familyB,variantA,variantB;
    uint16_t weightA,weightB;
    int64_t depthQ;
};
struct SurfaceAddress { int64_t chunkZ; uint16_t zQ; };

// Two fixture layers only; no named biomes, palette, materials or world defaults.
class BiomeConfig {
    BiomeProfile upper_,lower_;
    uint32_t version_;
    int64_t transitionDepthQ_;
    uint16_t transitionHalfQ_,surfaceAmplitudeQ_;
    int16_t surfaceOffsetQ_;
    uint64_t hash_;
    bool shapedSurface_;
    BiomeConfig(BiomeProfile a,BiomeProfile b,uint32_t v,int64_t center,uint16_t half,
                uint16_t amplitude,int16_t surfaceOffset,uint64_t hash,bool shapedSurface)
        :upper_(std::move(a)),lower_(std::move(b)),version_(v),transitionDepthQ_(center),
          transitionHalfQ_(half),surfaceAmplitudeQ_(amplitude),surfaceOffsetQ_(surfaceOffset),hash_(hash),shapedSurface_(shapedSurface){}
public:
    static std::optional<BiomeConfig> create(BiomeProfile a,BiomeProfile b,
        uint32_t version,int64_t center,uint16_t half,uint16_t amplitude,int16_t surfaceOffset=0,bool shapedSurface=false) {
        const auto normalize=[](BiomeProfile& p) {
            if(!p.familyId || !p.surfaceVariant || !p.deepVariant ||
               p.materials.empty() || p.materials.size()>64) return false;
            std::sort(p.materials.begin(),p.materials.end());
            return p.materials.front()!=0 &&
                std::adjacent_find(p.materials.begin(),p.materials.end())==p.materials.end();
        };
        if(!version || !half || amplitude>BiomeSpanQ || surfaceOffset < -int(BiomeSpanQ) ||
           surfaceOffset > int(BiomeSpanQ) || a.familyId==b.familyId ||
           center<INT64_MIN+half || center>INT64_MAX-half ||
           !normalize(a) || !normalize(b)) return {};
        uint64_t h=14695981039346656037ULL;
        for(uint64_t word:{uint64_t(version),uint64_t(center),uint64_t(half),uint64_t(amplitude)})
            field::hashWord(h,word);
        for(const auto* p:{&a,&b}) {
            for(uint64_t word:{uint64_t(p->familyId),uint64_t(p->surfaceVariant),
                uint64_t(p->deepVariant),uint64_t(p->deepFromQ),uint64_t(p->materials.size())})
                field::hashWord(h,word);
            for(auto material:p->materials) field::hashWord(h,material);
        }
        if(surfaceOffset){ // Preserve existing zero-offset identities.
            field::hashWord(h,0x535552464f464653ULL);
            field::hashWord(h,uint64_t(int64_t(surfaceOffset)));
        }
        if(shapedSurface)field::hashWord(h,0x52454c4945463630ULL);
        return BiomeConfig{std::move(a),std::move(b),version,center,half,amplitude,surfaceOffset,h,shapedSurface};
    }
    const BiomeProfile& upper() const { return upper_; }
    const BiomeProfile& lower() const { return lower_; }
    uint32_t version() const { return version_; }
    int64_t transitionDepthQ() const { return transitionDepthQ_; }
    uint16_t transitionHalfQ() const { return transitionHalfQ_; }
    uint16_t surfaceAmplitudeQ() const { return surfaceAmplitudeQ_; }
    int16_t surfaceOffsetQ() const { return surfaceOffsetQ_; }
    uint64_t hash() const { return hash_; }
    bool shapedSurface() const { return shapedSurface_; }
};
inline bool supportedBiomeField(const field::Config& f) {
    return f.valid() && uint64_t(f.side)*f.cellCmNumerator==1280ULL*f.cellCmDenominator;
}
inline std::optional<SurfaceAddress> baseSurface(const field::Config& f,
    const BiomeConfig& biome,int64_t chunkX,uint16_t xQ) {
    if(!supportedBiomeField(f) || xQ>=BiomeSpanQ) return {};
    const auto knot=[&](int64_t x) {
        uint64_t h=14695981039346656037ULL;
        for(uint64_t word:std::array<uint64_t,4>{0x4731535552464143ULL,f.seed,
             biome.version(),uint64_t(x)}) field::hashWord(h,word);
        // Finalize FNV before reducing to a small bounded test height.
        h^=h>>30; h*=0xbf58476d1ce4e5b9ULL; h^=h>>27;
        h*=0x94d049bb133111ebULL; h^=h>>31;
        const int64_t a=biome.surfaceAmplitudeQ();
        return int64_t(h%uint64_t(2*a+1))-a;
    };
    int64_t q=knot(chunkX);
    if(biome.shapedSurface()){
        // Broad valley/ridge field and a lower-amplitude shoulder layer
        // sampled in world X. Integer owner keys give identical seams.
        constexpr int64_t stride=3,width=stride*BiomeSpanQ,quarter=BiomeSpanQ/4;
        auto band=chunkX/stride,rem=chunkX%stride;
        if(rem<0){--band;rem+=stride;}
        int64_t nextBand,nextChunk;
        if(!field::add(band,1,nextBand)||!field::add(chunkX,1,nextChunk))return {};
        const auto smooth=[](int64_t a,int64_t b,int64_t off,int64_t scale){
            const auto t=off*65536/scale;
            const auto ease=t*t*(196608-2*t)/(65536LL*65536LL);
            return a+(b-a)*ease/65536;
        };
        const auto fine=[&](int64_t cx,int64_t slot){
            uint64_t h=14695981039346656037ULL;
            field::hashWord(h,f.seed^0x53484f554c444552ULL);field::hashWord(h,uint64_t(cx));field::hashWord(h,uint64_t(slot));
            h^=h>>30;h*=0xbf58476d1ce4e5b9ULL;h^=h>>27;
            h*=0x94d049bb133111ebULL;h^=h>>31;
            return (int64_t(h&511)-255)*biome.surfaceAmplitudeQ()/1024;
        };
        const auto slot=xQ/quarter;
        const auto shoulder=smooth(fine(chunkX,slot),slot==3?fine(nextChunk,0):fine(chunkX,slot+1),xQ%quarter,quarter);
        constexpr int64_t small=BiomeSpanQ/16;
        const auto ribSlot=xQ/small;
        const auto rib=smooth(fine(chunkX,ribSlot+18),ribSlot==15?fine(nextChunk,18):fine(chunkX,ribSlot+19),xQ%small,small);
        q=smooth(knot(band),knot(nextBand),rem*BiomeSpanQ+xQ,width)+shoulder*9/5+rib*2/5;
    }else if(xQ && biome.surfaceAmplitudeQ()) {
        int64_t next;
        if(!field::add(chunkX,1,next)) return {};
        q+=(knot(next)-q)*xQ/BiomeSpanQ;
    }
    q+=biome.surfaceOffsetQ();
    int64_t z=q/BiomeSpanQ, local=q%BiomeSpanQ;
    if(local<0) { --z; local+=BiomeSpanQ; }
    return SurfaceAddress{z,uint16_t(local)};
}
// The regional family is selected along world X. Vertical depth still
// selects layers inside a family and does not decide which region it is.
inline std::optional<uint16_t> regionalFamilyWeightB(const field::Config& f,int64_t chunkX,uint16_t xQ,
        uint16_t bandChunks=3,uint16_t blendHalfQ=640,uint16_t jitterQ=320){
    if(!supportedBiomeField(f)||xQ>=BiomeSpanQ||!bandChunks||bandChunks>16||
       !blendHalfQ||2*(uint32_t(blendHalfQ)+jitterQ)>=uint32_t(bandChunks)*BiomeSpanQ)return {};
    int64_t band=chunkX/bandChunks,r=chunkX%bandChunks;
    if(r<0){--band;r+=bandChunks;}
    const int32_t span=int32_t(bandChunks)*BiomeSpanQ;
    const int32_t pos=int32_t(r)*BiomeSpanQ+xQ;
    const bool currentB=(band%2)==0;
    const auto jitter=[&](int64_t key){
        uint64_t h=14695981039346656037ULL;
        field::hashWord(h,0x42494f4d45524547ULL);field::hashWord(h,f.seed);field::hashWord(h,uint64_t(key));
        h^=h>>30;h*=0xbf58476d1ce4e5b9ULL;h^=h>>27;
        return int32_t(h%(2U*jitterQ+1U))-int32_t(jitterQ);
    };
    const auto ramp=[&](int32_t signedQ,bool rightB){
        const auto d=std::clamp(signedQ+int32_t(blendHalfQ),0,2*int32_t(blendHalfQ));
        const auto toRight=uint16_t(uint64_t(d)*65535/(2U*blendHalfQ));
        return rightB?toRight:uint16_t(65535-toRight);
    };
    if(pos<int32_t(blendHalfQ)+jitterQ)return ramp(pos-jitter(band),currentB);
    if(span-pos<=int32_t(blendHalfQ)+jitterQ){
        int64_t next;
        if(!field::add(band,1,next))return {};
        return ramp(pos-span-jitter(next),!currentB);
    }
    return uint16_t(currentB?65535:0);
}
// A raster column shares its exact canonical surface across all depths.
inline std::optional<BiomeSample> sampleBiomeFromSurface(const BiomeConfig& biome,
    const field::Key& chunk,const SurfaceAddress& surface,uint16_t zQ) {
    if(zQ>=BiomeSpanQ||surface.zQ>=BiomeSpanQ) return {};
    const int64_t edge=INT64_MAX/BiomeSpanQ;
    // Shift by the local delta before multiplication when the unshifted
    // chunk term would be one chunk outside the representable range.
    int64_t base=int64_t(surface.zQ)-zQ, sz=surface.chunkZ;
    if(base<0) { if(sz==INT64_MIN)return {};base+=BiomeSpanQ; --sz; }
    int64_t chunks;
    if(chunk.z==INT64_MIN || !field::add(sz,-chunk.z,chunks)) return {};
    int64_t depth;
    if(chunks>=0) {
        if(chunks>edge || !field::add(chunks*BiomeSpanQ,base,depth)) return {};
    } else {
        if(chunks < -edge-1 || !field::add((chunks+1)*BiomeSpanQ,base-BiomeSpanQ,depth)) return {};
    }
    const auto lo=biome.transitionDepthQ()-biome.transitionHalfQ();
    const auto hi=biome.transitionDepthQ()+biome.transitionHalfQ();
    const uint16_t wb=depth<=lo?0:depth>=hi?65535:
        uint16_t(uint64_t(depth-lo)*65535/uint64_t(hi-lo));
    const auto& a=biome.upper(); const auto& b=biome.lower();
    return BiomeSample{a.familyId,b.familyId,depth<a.deepFromQ?a.surfaceVariant:a.deepVariant,
        depth<b.deepFromQ?b.surfaceVariant:b.deepVariant,uint16_t(65535-wb),wb,depth};
}
inline std::optional<BiomeSample> sampleBiome(const field::Config& f,
    const BiomeConfig& biome,const field::Key& chunk,uint16_t xQ,uint16_t zQ) {
    if(zQ>=BiomeSpanQ) return {};
    const auto surface=baseSurface(f,biome,chunk.x,xQ);
    return surface?sampleBiomeFromSurface(biome,chunk,*surface,zQ):std::nullopt;
}
}
