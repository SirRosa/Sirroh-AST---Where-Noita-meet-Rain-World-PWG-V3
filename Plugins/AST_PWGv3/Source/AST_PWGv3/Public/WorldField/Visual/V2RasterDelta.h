#pragma once
#include "WorldField/Visual/V2Surface.h"
#include <functional>
namespace pwg::field::visual::v2 {
// Integration candidate: same validated packet, halo and bounded raster path.
inline a1::Result<std::vector<a2::Pixel>> styledRasterV2(
        const a1::RenderPacket& p,const std::shared_ptr<const Snapshot>& expected,size_t maxPixels, const std::function<uint16_t(Key,uint16_t,uint16_t)>& biomeWeight){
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
    Cache cache;
    if(!biomeWeight)return {E::Invalid,{}};
    const uint64_t seed=cfg.seed^0x7e99d5a58125ULL;
    for(int z=0;z<n;++z)for(int x=0;x<n;++x){
        const auto idx=p.channels[size_t(z)*n+x];const auto id=p.palette[idx].id;
        if(!id)continue;
        size_t i=size_t(z+pad)*w+x+pad;
        double distance=std::max(0.,(double(dist[i])/3.-.5)*cm);
        
        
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
                distance=5.;
                top=true;bottom=true;
            }
        }
        const auto xQ=uint16_t(std::llround((x+.5)*cm*2.));
        const auto zQ=uint16_t(std::llround((z+.5)*cm*2.));
        const auto g=cache.get(k,xQ,zQ,seed);
        if(!g)return {E::Invalid,{}};
        out[size_t(n-1-z)*n+x]=shade(id,true,*g,distance,top,bottom,biomeWeight(k,xQ,zQ));
    }
    return {E::None,std::move(out)};
}

}