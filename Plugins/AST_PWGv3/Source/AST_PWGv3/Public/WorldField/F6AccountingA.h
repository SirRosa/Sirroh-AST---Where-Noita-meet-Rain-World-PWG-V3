#pragma once
#include "Integration/GP020GP030J1.h"
#include "WorldField/RasterA2.h"
namespace pwg::field::a2 {
struct F6Bytes {size_t owners=0,resident=0,runs=0,rawCells=0,rawChannels=0,bgraPerBatch=0,chargedContent=0;};
inline std::optional<F6Bytes> f6Bytes(const j1::BoundLease& b)noexcept{
    if(!b||!b->source||!b->finalRoot||b->source->id!=b->id.content)return {};
    const auto& c=*b->source;
    if(c.owners.empty()||c.owners.size()>4||c.owners.size()!=c.render.size()||
       c.totalCells>1024*1024||c.totalRuns>512||b->finalRoot->chunks().size()>36)return {};
    F6Bytes out;out.owners=c.owners.size();out.resident=b->finalRoot->chunks().size();
    out.runs=c.totalRuns;out.chargedContent=c.chargedBytes;out.rawCells=c.totalCells*sizeof(MaterialId);
    for(const auto& item:c.render){
        if(!validSide(item.side)||item.channels.size()!=size_t(item.side)*item.side||item.side>256)return {};
        out.rawChannels+=item.channels.size()*sizeof(item.channels[0]);
        out.bgraPerBatch+=item.channels.size()*sizeof(Pixel);
    }
    return out;
}
}
