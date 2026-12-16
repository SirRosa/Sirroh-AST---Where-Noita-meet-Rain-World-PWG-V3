#pragma once
#include "WorldField/Plan/G6GuidedWindow.h"
#include <tuple>

namespace pwg::gp060 {
struct GuidedEgress {
    GuidedWindow128 window;
    int caveColumn=0,caveFloor=0,surfaceColumn=0,surfaceFloor=0;
    int carved=0;
};
inline int egressFloor(int start,int end,int distance,int run){
    const int rise=end-start, tiers=(rise+6)/7;
    // Keep a standing landing at each end and between rises; shape slopes
    // elsewhere are unchanged. Each rise uses current native jump clearance.
    const int tier=std::min(tiers,distance*(tiers+1)/(run+1));
    return start+(tier*rise+tiers/2)/tiers;
}
// Local contour-aware candidates only; immutable input. The caller must stage
// each candidate and certify both directions using the character's existing
// collision/step queries before admitting it. Do not equate aperture with a route.
inline std::vector<GuidedEgress> guidedEgressCandidates(const GuidedWindow128& source,int mouthColumn){
    using W=GuidedWindow128;
    constexpr int headroom=32,footprint=4,rockBelow=2,maxAttempts=8,maxEditSpan=150;
    if(source.voxels.size()!=size_t(W::w)*W::h||mouthColumn<20||mouthColumn>=W::w-20)return {};
    auto solid=[&](int x,int y){return source.voxels[size_t(y)*W::w+x]!=0;};
    std::array<int,W::w> top{};
    for(int x=0;x<W::w;++x)for(int y=W::h-1;y>=0;--y)if(solid(x,y)){top[x]=y;break;}
    auto stand=[&](int x,int y){
        if(!solid(x,y)||y<4||y+headroom>=W::h)return false;
        for(int dx=-3;dx<=3;++dx)for(int dy=2;dy<=18;++dy)
            if(solid(x+dx,y+dy))return false;
        return true;
    };
    struct Pair {int x,y,end,t,edits;};
    std::vector<Pair> ranked;
    // Search a bounded neighbourhood; no x/z from a particular seed.
    int surfaceRef=0;
    for(int n=std::max(0,mouthColumn-48);n<=std::min(W::w-1,mouthColumn+48);++n)surfaceRef=std::max(surfaceRef,top[n]);
    for(int x=std::max(footprint+3,mouthColumn-125);x<=std::min(W::w-footprint-4,mouthColumn+125);x+=4){
        for(int y=std::max(8,surfaceRef-105);y<=std::min(W::h-headroom-1,surfaceRef-24);++y){
            if(top[x]<y+19||!stand(x,y))continue;
            for(int side:{-1,1})for(int run=44;run<=maxEditSpan;run+=4){
                const int end=x+side*run;
                if(end<footprint+5||end>=W::w-footprint-5||std::abs(end-mouthColumn)<20)continue;
                const int t=top[end],rise=t-y;
                if(rise<20||rise>88||rise>=run||run/(1+(rise+6)/7)<9||t+headroom>=W::h||!stand(end,t))continue;
                int edits=0;
                for(int step=0;step<=run;++step){
                    const int col=x+side*step, floor=egressFloor(y,t,step,run);
                    // Any added material grows directly from existing rock.
                    // The proposed walking surface never relies
                    // on a spawned platform, a fill operation or disconnected voxels.
                    int base=floor-rockBelow;
                    const int bottom=std::max(0,floor-24);
                    while(base>=bottom&&!solid(col,base))--base;
                    if(base<bottom){edits=-1;break;}
                    for(int z=base+1;z<=floor;++z)edits+=!solid(col,z);
                    const int ceiling=floor+headroom;
                    for(int z=floor+1;z<=ceiling;++z)edits+=solid(col,z);
                }
                if(edits>=0&&edits<=2900)ranked.push_back({x,y,end,t,edits});
            }
        }
    }
    std::sort(ranked.begin(),ranked.end(),[&](const Pair&a,const Pair&b){
        auto score=[&](const Pair&p){return std::tuple{4*p.edits+std::abs(p.x-mouthColumn)+2*std::abs(p.end-p.x),p.x,p.y,p.end};};
        return score(a)<score(b);
    });
    std::vector<GuidedEgress> out;
    for(const auto& p:ranked){
        if(out.size()==maxAttempts)break;
        if(std::any_of(out.begin(),out.end(),[&](const auto&q){return std::abs(q.caveColumn-p.x)<7&&std::abs(q.surfaceColumn-p.end)<10;}))continue;
        GuidedEgress c{source,p.x,p.y,p.end,p.t,p.edits};
        const int run=std::abs(p.end-p.x),side=p.end>p.x?1:-1,rise=p.t-p.y;
        for(int step=0;step<=run;++step){
            const int x=p.x+side*step,floor=egressFloor(p.y,p.t,step,run);
            int base=floor-rockBelow;
            while(!solid(x,base))--base;
            for(int z=base+1;z<=floor;++z)c.window.voxels[size_t(z)*W::w+x]=1;
            for(int z=floor+1;z<=floor+headroom;++z)c.window.voxels[size_t(z)*W::w+x]=0;
        }
        // Never leave floating rock or a disconnected inner pocket.
        const auto rock=guided::boundaryReach(c.window.voxels,W::w,W::h,true);
        const auto air=guided::boundaryReach(c.window.voxels,W::w,W::h,false);
        c.window.fingerprint=14695981039346656037ULL;
        bool connected=true;
        for(size_t i=0;i<c.window.voxels.size();++i){
            const auto v=c.window.voxels[i];
            if(!(v?rock[i]:air[i])){connected=false;break;}
            c.window.fingerprint=(c.window.fingerprint^v)*1099511628211ULL;
        }
        if(connected)out.push_back(std::move(c));
    }
    return out;
}

// The existing standalone entry is registered at x=-400. If the canonical
// capsule check rejects its footprint, reserve a short grounded lip around
// that fixed entry as a generator constraint, not as a post-spawn correction.
// No change is applied unless this exact result is checked again by G4.
inline bool reserveGuidedEntryFootprint(GuidedEgress& candidate){
    using W=GuidedWindow128;
    constexpr int entry=-40-W::left*W::side, half=4, clear=23;
    auto cells=candidate.window.voxels;
    if(cells.size()!=size_t(W::w)*W::h)return false;
    auto at=[&](int x,int y)->uint8_t&{return cells[size_t(y)*W::w+x];};
    int floor=W::h-1;
    while(floor>=0&&!at(entry,floor))--floor;
    if(floor<3||floor+clear>=W::h)return false;
    for(int x=entry-half;x<entry+half;++x){
        const int low=std::max(0,floor-12);int support=floor-2;
        while(support>=low&&!at(x,support))--support;
        if(support<low)return false;
        for(int y=support+1;y<=floor;++y)at(x,y)=1;
        for(int y=floor+1;y<=floor+clear;++y)at(x,y)=0;
    }
    const auto rock=guided::boundaryReach(cells,W::w,W::h,true);
    const auto air=guided::boundaryReach(cells,W::w,W::h,false);
    uint64_t hash=14695981039346656037ULL;
    int edits=0;
    for(size_t i=0;i<cells.size();++i){
        if(!(cells[i]?rock[i]:air[i]))return false;
        hash=(hash^cells[i])*1099511628211ULL;
        edits+=cells[i]!=candidate.window.voxels[i];
    }
    if(!edits)return false;
    candidate.window.voxels=std::move(cells);
    candidate.window.fingerprint=hash;
    candidate.carved+=edits;
    return true;
}
} // namespace pwg::gp060
