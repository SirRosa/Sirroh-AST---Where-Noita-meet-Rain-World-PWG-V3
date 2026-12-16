#pragma once
#include "WorldField/Visual/FieldStyle.h"
namespace pwg::field::visual::v2 {
// PROPOZYCJA / NIEZATWIERDZONE: presentation only, no material registry changes.
inline constexpr uint32_t Version=1;
struct Palette { RGB core,mid,wet,dry,layer,pore,accent,emitter; };
inline Palette palette(MaterialId id,bool variant){
    if(id==7) return variant?Palette{{42,53,64},{72,87,98},{78,115,116},{143,150,151},{90,104,112},{25,35,42},{105,123,128},{135,170,160}}:Palette{{48,62,55},{80,94,77},{89,125,94},{151,166,135},{99,110,86},{30,42,36},{115,130,100},{150,180,120}};
    return variant?Palette{{65,45,54},{105,75,82},{110,83,100},{171,132,135},{130,92,99},{39,29,39},{150,110,125},{180,145,145}}:Palette{{75,51,36},{122,86,57},{120,103,65},{185,146,91},{144,107,69},{45,32,26},{160,125,75},{190,170,95}};
}
struct Geology {double mass,layer,pore,grain;};
inline Geology geology(double x,double z,uint64_t seed){
    const double warp=(noise(x,z,160,seed^11)-.5)*80;
    return {noise(x,z,320,seed^21),noise(x+warp,z*.5,80,seed^31),
        noise(x,z,20,seed^41),noise(x,z,40,seed^51)};
}
// Caller provides canonical occupancy and continuous biome weight, not a chunk-local random value.
inline a2::Pixel shade(MaterialId id,bool solid,Geology g,double distanceCm,bool top,bool bottom,uint16_t weightB){
    if(!solid)return {0,0,0,0};
    auto color=[&](bool variant){
        auto p=palette(id,variant);
        auto c=mix(p.core,p.mid,g.mass);
        c=mix(c,p.layer,std::clamp((g.layer-.42)*2.,0.,.75));
        c=mix(c,p.accent,std::clamp((g.grain-.65)*2.,0.,.35));
        c=mix(c,p.pore,std::clamp((.32-g.pore)*4.,0.,.65));
        const double width=(id==7?24.:32.)+g.mass*8.;
        const double exposure=std::clamp(1.-distanceCm/width,0.,1.);
        return mix(c,top?p.dry:p.wet,exposure*(bottom?.3:.65));
    };
    return pixel(mix(color(false),color(true),double(weightB)/65535.));
}
// Canonical q sample; existing wrapped physical lattice avoids global int64 multiplication.
inline std::optional<Geology> sample(Key k,uint16_t xQ,uint16_t zQ,uint64_t seed){
    if(xQ>=2560||zQ>=2560)return {};
    return geology(double(wrap(k.x,4096))*1280.+xQ*.5,
                   double(wrap(k.z,4096))*1280.+zQ*.5,seed);
}
// Fixed-capacity per-worker memoization of immutable geology only.
// Occupancy/exposure and biome weight are always current caller inputs.
class Cache {
    struct Entry {Key k;uint16_t x=0,z=0;uint64_t seed=0;Geology value{};bool valid=false;};
    std::array<Entry,256> entries_{};
public:
    static constexpr size_t capacity=256;
    size_t bytes()const{return sizeof(*this);}
    std::optional<Geology> get(Key k,uint16_t x,uint16_t z,uint64_t seed){
        if(x>=2560||z>=2560)return {};
        uint64_t h=seed;hashWord(h,uint64_t(k.x));hashWord(h,uint64_t(k.z));hashWord(h,x);hashWord(h,z);
        auto& e=entries_[h%capacity];
        if(e.valid&&e.k==k&&e.x==x&&e.z==z&&e.seed==seed)return e.value;
        auto v=sample(k,x,z,seed);if(v)e={k,x,z,seed,*v,true};return v;
    }
};
} // namespace pwg::field::visual::v2