#pragma once
#include "WorldField/RasterA2.h"
#include "WorldField/Visual/SceneMode.h"
#include <cmath>

namespace pwg::field::visual {
// Presentation only. BGRA8, same dimensions/alpha and immutable dependency as
// the admitted raster. No geometry, field writes, collision, or new wire state.
inline constexpr uint32_t StyleVersion=1,ShowcaseFineStyleVersion=2;
struct RGB {double r,g,b;};
inline RGB mix(RGB a,RGB b,double t){return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};}
inline RGB addColor(RGB a,double t){return {a.r+t,a.g+t,a.b+t};}
inline uint8_t byte(double x){return uint8_t(std::clamp(x,0.,255.)+.5);}
inline a2::Pixel pixel(RGB c,uint8_t alpha=255){return {byte(c.b),byte(c.g),byte(c.r),alpha};}
inline uint64_t scramble(uint64_t a){
    a^=a>>30;a*=0xbf58476d1ce4e5b9ULL;a^=a>>27;a*=0x94d049bb133111ebULL;return a^(a>>31);
}
// Large repeating physical period, independent of resolution and floating origin.
// Period divisible by all lattice sizes below. Convert only a bounded key residue.
inline constexpr int64_t PeriodCm=1280*4096;
inline int64_t wrap(int64_t v,int64_t p){auto r=v%p;return r<0?r+p:r;}
inline double physical(int64_t chunk,int cell,uint16_t side,double cellCm){
    double p=std::fmod(double(wrap(chunk,PeriodCm))*std::fmod(side*cellCm,double(PeriodCm))+
        (cell+.5)*cellCm,double(PeriodCm));return p<0?p+PeriodCm:p;
}
inline double smooth(double t){return t*t*(3.-2.*t);}
inline double noise(double x,double z,int scale,uint64_t seed){
    // coordinates may be warped; wrap the lattice rather than global float keys
    const auto ix=int64_t(std::floor(x/scale)),iz=int64_t(std::floor(z/scale));
    const double fx=smooth(x/scale-ix),fz=smooth(z/scale-iz);
    const int64_t period=PeriodCm/scale;
    auto h=[&](int64_t a,int64_t b){
        return double(scramble(seed^scramble(uint64_t(wrap(a,period)))^
            scramble(uint64_t(wrap(b,period))+0x9e3779b97f4a7c15ULL))>>40)/16777215.;
    };
    double a=h(ix,iz)*(1-fx)+h(ix+1,iz)*fx,b=h(ix,iz+1)*(1-fx)+h(ix+1,iz+1)*fx;
    return a*(1-fz)+b*fz;
}
inline RGB surface(MaterialId id,double x,double z,double distanceCm,bool top,bool bottom,uint64_t seed){
    const bool rock=id==7;
    const RGB base=rock?RGB{63,75,77}:RGB{122,86,57};
    const RGB rim=rock?RGB{151,166,153}:RGB{185,146,91};
    const double warp=(noise(x,z,160,seed)-.5)*75;
    const double broad=noise(x,z,320,seed+1);
    const double medium=noise(x+warp,z,80,seed+2);
    const double grain=noise(x,z,20,seed+3);
    const double stratum=std::sin(6.283185307179586*(z+warp+(noise(x,z,320,seed+4)-.5)*120)/(rock?160.:320.));
    const double vein=rock?std::max(0.,1.-std::abs(stratum)*7.):0.;
    const double mottled=(broad-.5)*24+(medium-.5)*25+(grain-.5)*13+stratum*5+vein*9;
    RGB c=addColor(base,mottled);
    // Edge variation is RGB-only and entirely on occupied cells.
    const double edgeWidth=18.+noise(x,z,80,seed+5)*17.;
    const double exposed=std::clamp(1.-distanceCm/edgeWidth,0.,1.);
    c=mix(c,rim,exposed*(top?.72:bottom?.23:.43));
    if(bottom)c=addColor(c,-10.*exposed);
    return c;
}
inline a1::Result<std::vector<a2::Pixel>> styledRaster(
        const a1::RenderPacket& p,const std::shared_ptr<const Snapshot>& expected,size_t maxPixels){
    using E=a1::Error;
    if(!expected||!p.version.origin||!p.version.matches(expected,p.version.job,*p.version.origin))
        return {E::Stale,{}};
    const auto& cfg=expected->config();
    const int n=p.side;const double cm=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    // The two admitted experimental profiles share the same 1280 cm span.
    if(n!=cfg.side||!((n==128&&cm==10.)||(n==256&&cm==5.))||
       size_t(n)*n>maxPixels||p.channels.size()!=size_t(n)*n||p.palette.empty()||
       p.palette.size()>3)return {E::Bounds,{}};
    const auto k=p.version.owner;
    const auto lx=relativeAxis(k.x,p.version.origin->chunk.x,0,cfg.side,p.version.origin->radius);
    const auto lz=relativeAxis(k.z,p.version.origin->chunk.z,0,cfg.side,p.version.origin->radius);
    if(!lx||!lz||*lx!=p.localX||*lz!=p.localZ)return {E::Invalid,{}};
    MaterialId prev=0;bool first=true;
    for(const auto& item:p.palette){
        const auto* m=expected->registry().find(item.id);
        if(!m||m->family!=item.family||m->phase!=item.phase||
           (!first&&item.id<=prev)||(item.id!=0&&item.id!=7&&item.id!=42)||
           m->solid!=(item.id!=0))return {E::Invalid,{}};
        first=false;prev=item.id;
    }
    // Pre-bind all nine immutable chunks once. Missing halo is NOT air.
    std::array<const Chunk*,9> halo{};
    for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx){
        auto key=neighbor(k,dx,dz);if(!key)return {E::Bounds,{}};
        auto it=expected->chunks().find(*key);
        if(it==expected->chunks().end()||!it->second||it->second->side()!=n)return {E::NotReady,{}};
        halo[(dz+1)*3+dx+1]=it->second.get();
    }
    const int pad=int(std::ceil(40./cm))+2, w=n+2*pad;
    std::vector<uint8_t> solid(size_t(w)*w),dist(size_t(w)*w);
    for(int z=-pad;z<n+pad;++z)for(int x=-pad;x<n+pad;++x){
        auto sx=split(x,uint16_t(n)),sz=split(z,uint16_t(n));
        const auto id=halo[(sz.first+1)*3+sx.first+1]->at(sx.second,sz.second);
        const auto* m=expected->registry().find(id);if(!m)return {E::Invalid,{}};
        size_t i=size_t(z+pad)*w+x+pad;solid[i]=m->solid;dist[i]=m->solid?uint8_t(100):0;
        if(x>=0&&x<n&&z>=0&&z<n){
            const auto idx=p.channels[size_t(z)*n+x];
            if(idx>=p.palette.size()||p.palette[idx].id!=id)return {E::Invalid,{}};
        }
    }
    // Two-pass bounded chamfer distance. 3/4 weights approximate Euclidean.
    // The pad exceeds the longest influence; seams use the same halo samples.
    auto relax=[&](size_t i,size_t j,int cost){dist[i]=uint8_t(std::min(int(dist[i]),int(dist[j])+cost));};
    for(int z=1;z<w-1;++z)for(int x=1;x<w-1;++x){
        size_t i=size_t(z)*w+x;relax(i,i-1,3);relax(i,i-w,3);relax(i,i-w-1,4);relax(i,i-w+1,4);
    }
    for(int z=w-2;z>=1;--z)for(int x=w-2;x>=1;--x){
        size_t i=size_t(z)*w+x;relax(i,i+1,3);relax(i,i+w,3);relax(i,i+w-1,4);relax(i,i+w+1,4);
    }
    std::vector<a2::Pixel> out(size_t(n)*n,{0,0,0,0});
    const uint64_t seed=cfg.seed^0x7e99d5a58125ULL;
    for(int z=0;z<n;++z)for(int x=0;x<n;++x){
        const auto idx=p.channels[size_t(z)*n+x];const auto id=p.palette[idx].id;
        if(!id)continue;
        size_t i=size_t(z+pad)*w+x+pad;
        double distance=std::max(0.,(double(dist[i])/3.-.5)*cm);
        const double xx=physical(k.x,x,cfg.side,cm);
        double zz=physical(k.z,z,cfg.side,cm);
        bool top=!solid[i+w],bottom=!solid[i-w];
        // Showcase authored 10cm band. At 5cm resolution two equal-material
        // cells forming an exposed thin slab share the 10cm edge profile.
        // No alpha/occupancy change, no extra solid, no general coarsening.
        // The exact upload still provides the witness RGB.
        if(cfg.generatorHash==ShowcaseGeneratorHash&&cm==5.){
            const int low=z&~1;
            const size_t pair=size_t(low+pad)*w+x+pad;
            if(low+1<n&&!solid[pair-w]&&!solid[pair+2*w]&&
               solid[pair]&&solid[pair+w]&&
               halo[4]->at(uint16_t(x),uint16_t(low))==id&&
               halo[4]->at(uint16_t(x),uint16_t(low+1))==id){
                distance=5.;zz=physical(k.z,low,cfg.side,cm)+2.5;
                top=true;bottom=true;
            }
        }
        out[size_t(n-1-z)*n+x]=pixel(surface(id,xx,zz,distance,top,bottom,seed));
    }
    return {E::None,std::move(out)};
}
// Optional all-or-nothing worker preparation, keyed by the exact caller-held
// ContentLease. Does not publish or add a new cache/authority. Caller charges
// the returned BGRA bytes to the existing staging budget and discards on stale.
inline a1::Result<std::vector<std::vector<a2::Pixel>>> styledBatch(
        const std::vector<a1::RenderPacket>& packets,const std::shared_ptr<const Snapshot>& expected,
        size_t maxTotalPixels){
    using E=a1::Error;
    if(!expected||packets.empty()||packets.size()>4)return {E::Bounds,{}};
    std::vector<std::vector<a2::Pixel>> result;result.reserve(packets.size());
    size_t remaining=std::min(maxTotalPixels,size_t(4)*256*256);
    for(size_t i=0;i<packets.size();++i){
        const auto& p=packets[i];
        if(i&&(!(packets[i-1].version.owner<p.version.owner)||
               p.version.job!=packets[0].version.job||
               p.version.origin!=packets[0].version.origin))return {E::Invalid,{}};
        auto r=styledRaster(p,expected,remaining);
        if(!r.value)return {r.error,{}};
        remaining-=r.value->size();result.push_back(std::move(*r.value));
    }
    return {E::None,std::move(result)};
}
// Read exact BGRA texel at a local physical point, for A's capture adapter.
// Input pixels must be the same verified styledRaster result used for upload.
// Empty optional is outside this packet, not air. This is NOT a frame receipt.
inline std::optional<a2::Pixel> expectedTexel(const a1::RenderPacket& p,
        const std::vector<a2::Pixel>& pixels,double xCm,double zCm,double cellCm){
    if(!std::isfinite(xCm)||!std::isfinite(zCm)||!std::isfinite(cellCm)||
       cellCm<=0.||!validSide(p.side)||pixels.size()!=size_t(p.side)*p.side)return {};
    const double x=std::floor(xCm/cellCm-double(p.localX));
    const double z=std::floor(zCm/cellCm-double(p.localZ));
    if(x<0.||z<0.||x>=p.side||z>=p.side)return {};
    return pixels[size_t(p.side-1-size_t(z))*p.side+size_t(x)];
}
// Decorative, deliberately muted silhouettes. Never reused as a collision mask.
// Layer 0 fills the backdrop; layers 1/2 have transparent sky above relief.
inline a2::Pixel backdrop(int layer,double u,double v,uint64_t seed){
    const double x=u*5120.,z=v*2048.;
    if(layer==0){
        auto c=mix({35,51,70},{81,106,119},smooth(v));
        return pixel(addColor(c,(noise(x,z,320,seed)-.5)*10));
    }
    const double ridge=.14+layer*.045+noise(x,1200*layer,320,seed+layer)*.23+
        noise(x,200*layer,80,seed+layer+7)*.055;
    if(v>ridge)return {0,0,0,0};
    const RGB c=layer==1?RGB{47,70,89}:RGB{36,56,75};
    return pixel(addColor(c,(noise(x,z,160,seed+layer)-.5)*9));
}
} // namespace pwg::field::visual
