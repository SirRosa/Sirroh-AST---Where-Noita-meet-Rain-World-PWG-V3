#pragma once
#include "JointViewportWitness32.h"
#include <cstdint>
#include <span>

namespace d32::terrain::viewport {
// Same 4Mi-pixel diagnostic limit as valid(Plan); do not change viewport
// acceptance or infer colors from field data. Only actual SDR bytes qualify.
inline bool drawFrameValid(uint64_t submitted,uint64_t requested,uint64_t drawn) noexcept{
    return submitted&&requested>submitted&&drawn>=requested;
}
inline size_t mappedSdrBytes(int32_t w,int32_t h,int32_t pitch,int32_t rows) noexcept{
    if(w<=0||h<=0||uint64_t(w)*uint64_t(h)>4194304||pitch<w||rows<h)return 0;
    const auto bytes=uint64_t(pitch)*uint64_t(h)*4;
    return bytes<=33554432?size_t(bytes):0;
}
enum class SdrFormat:uint8_t{BGRA8,RGBA8,RGB10A2};
inline uint8_t requantize10(uint32_t v) noexcept{
    const uint32_t t=v*255u+512u;return uint8_t((t+(t>>10))>>10);
}
inline bool copySdrRows(int32_t w,int32_t h,int32_t pitch,int32_t rows,SdrFormat format,
                        std::span<const uint8_t> src,std::span<Rgb> dst) noexcept{
    const auto n=mappedSdrBytes(w,h,pitch,rows);
    if(!n||src.size()!=n||dst.size()!=size_t(w)*size_t(h)||
       (format!=SdrFormat::BGRA8&&format!=SdrFormat::RGBA8&&format!=SdrFormat::RGB10A2))return false;
    for(int32_t y=0;y<h;++y)for(int32_t x=0;x<w;++x){
        const auto* p=src.data()+(size_t(y)*size_t(pitch)+size_t(x))*4;
        auto& out=dst[size_t(y)*size_t(w)+size_t(x)];
        if(format==SdrFormat::RGB10A2){
            const auto v=uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
            out={requantize10(v&1023u),requantize10((v>>10)&1023u),requantize10((v>>20)&1023u)};
        }else{
            const bool rgba=format==SdrFormat::RGBA8;
            out={p[rgba?0:2],p[1],p[rgba?2:0]};
        }
    }
    return true;
}
}
