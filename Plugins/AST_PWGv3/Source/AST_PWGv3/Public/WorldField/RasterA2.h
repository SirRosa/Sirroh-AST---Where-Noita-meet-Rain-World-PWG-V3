#pragma once
#include "ConsumerA1.h"
namespace pwg::field::a2 {
struct Pixel {uint8_t b,g,r,a;};
struct Tint {MaterialId id;Pixel color;};
// Non-authoritative, top-down texture rows. Explicit colors keyed by stable IDs.
inline a1::Result<std::vector<Pixel>> raster(const a1::RenderPacket& p,
                    const std::vector<Tint>& colors,size_t maxPixels){
    if(!validSide(p.side)||p.channels.size()!=size_t(p.side)*p.side||
       p.channels.size()>maxPixels||p.palette.empty()||colors.size()>65536)return {a1::Error::Bounds,{}};
    std::map<MaterialId,Pixel> table;
    for(const auto& t:colors)if(!table.emplace(t.id,t.color).second)return {a1::Error::Invalid,{}};
    std::vector<Pixel> palette;
    for(const auto& m:p.palette){
        auto it=table.find(m.id);
        if(m.id==0)palette.push_back({0,0,0,0});
        else if(it==table.end())return {a1::Error::Invalid,{}};
        else palette.push_back(it->second);
    }
    std::vector<Pixel> pixels(p.channels.size());
    for(uint16_t z=0;z<p.side;++z)for(uint16_t x=0;x<p.side;++x){
        auto index=p.channels[size_t(z)*p.side+x];
        if(index>=palette.size())return {a1::Error::Invalid,{}};
        pixels[size_t(p.side-1-z)*p.side+x]=palette[index];
    }
    return {a1::Error::None,std::move(pixels)};
}
} // namespace pwg::field::a2
