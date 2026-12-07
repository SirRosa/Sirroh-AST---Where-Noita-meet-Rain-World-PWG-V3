#pragma once
#include "ViewportReadback32.h"
#include <vector>
#include <limits>
namespace d32::terrain::viewport {
// Bounded screenshot-only PNG, RGB8, filter None, zlib stored blocks.
// No external module initialization/codec lock and no color conversion.
// Encoded off GT/RT; exact pixels from the same existing readback.
inline uint32_t pngCrc(std::span<const uint8_t> bytes)noexcept{
    uint32_t c=0xffffffffu;
    for(uint8_t b:bytes){
        c^=b;
        for(int i=0;i<8;++i)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));
    }
    return c^0xffffffffu;
}
inline void pngBE(std::vector<uint8_t>& out,uint32_t v){
    for(int s=24;s>=0;s-=8)out.push_back(uint8_t(v>>s));
}
inline void pngChunk(std::vector<uint8_t>& out,const char (&type)[5],std::span<const uint8_t> payload){
    pngBE(out,uint32_t(payload.size()));const size_t start=out.size();
    for(int i=0;i<4;++i)out.push_back(uint8_t(type[i]));
    out.insert(out.end(),payload.begin(),payload.end());
    pngBE(out,pngCrc(std::span<const uint8_t>(out).subspan(start)));
}
inline std::optional<std::vector<uint8_t>> rgbPng(int32_t w,int32_t h,std::span<const Rgb> pixels){
    if(w<=0||h<=0||uint64_t(w)*uint64_t(h)>4194304||pixels.size()!=size_t(w)*size_t(h))return {};
    const size_t stride=1+3*size_t(w),raw=stride*size_t(h);
    std::vector<uint8_t> z;z.reserve(raw+5*((raw+65534)/65535)+6);
    z.push_back(0x78);z.push_back(0x01);
    uint32_t a=1,b=0;
    for(size_t offset=0;offset<raw;){
        const auto count=uint16_t(std::min<size_t>(65535,raw-offset));
        const auto inverse=uint16_t(~count);
        z.push_back(offset+count==raw?1:0);
        z.push_back(uint8_t(count));z.push_back(uint8_t(count>>8));
        z.push_back(uint8_t(inverse));z.push_back(uint8_t(inverse>>8));
        for(size_t end=offset+count;offset<end;++offset){
            const size_t row=offset/stride,at=offset%stride;
            uint8_t v=0;
            if(at){
                const auto& c=pixels[row*size_t(w)+(at-1)/3];
                switch((at-1)%3){case 0:v=c.r;break;case 1:v=c.g;break;default:v=c.b;break;}
            }
            z.push_back(v);a=(a+v)%65521u;b=(b+a)%65521u;
        }
    }
    pngBE(z,(b<<16)|a);
    std::vector<uint8_t> out{137,80,78,71,13,10,26,10};
    out.reserve(57+z.size());
    std::vector<uint8_t> header;pngBE(header,uint32_t(w));pngBE(header,uint32_t(h));
    header.insert(header.end(),{8,2,0,0,0});
    pngChunk(out,"IHDR",header);pngChunk(out,"IDAT",z);pngChunk(out,"IEND",{});
    return out;
}
}
