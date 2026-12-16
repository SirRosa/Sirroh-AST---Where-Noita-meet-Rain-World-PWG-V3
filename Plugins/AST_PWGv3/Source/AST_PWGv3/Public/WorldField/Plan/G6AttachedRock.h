#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pwg::gp060 {
// Cross-boundary design pass: preserve any component reaching the window
// border, where its continuation is unknown. Remove only completely
// enclosed solid islands; this never creates a new solid voxel.
inline void discardEnclosedRockIslands(std::vector<uint8_t>& cells,size_t w,size_t h){
    if(w<2||h<2||cells.size()/w!=h||cells.size()%w)return;
    std::vector<uint8_t> supported(cells.size());
    std::vector<size_t> frontier;
    const auto visit=[&](size_t i){
        if(!cells[i]||supported[i])return;
        supported[i]=1;frontier.push_back(i);
    };
    for(size_t x=0;x<w;++x){visit(x);visit((h-1)*w+x);}
    for(size_t y=1;y+1<h;++y){visit(y*w);visit(y*w+w-1);}
    for(size_t i=0;i<frontier.size();++i){
        const auto z=frontier[i],x=z%w,y=z/w;
        if(x)visit(z-1);
        if(x+1<w)visit(z+1);
        if(y)visit(z-w);
        if(y+1<h)visit(z+w);
    }
    for(size_t i=0;i<cells.size();++i)if(!supported[i])cells[i]=0;
}
}
