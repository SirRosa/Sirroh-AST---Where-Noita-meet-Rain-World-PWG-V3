#pragma once
#include <cstddef>
#include <cstdlib>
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

// Strengthen only the short, narrow necks separating substantial lobes from
// the bank. Clearance erosion is just a geometric design heuristic, not a
// collapse prediction. All retained material is drawn from pre-erosion rock.
struct BedrockPass { size_t restored=0; size_t broadLobes=0; };
inline BedrockPass retainNaturalAnchors(std::vector<uint8_t>& cells,
    const std::vector<uint8_t>& native,size_t w,size_t h,int radius){
    BedrockPass result;
    if(w<2||h<2||cells.size()/w!=h||cells.size()%w||native.size()!=cells.size()||radius<2)return result;
    const auto n=cells.size();
    const auto near=[&](size_t i,const auto& fn){
        const auto x=i%w,y=i/w;
        if(x)fn(i-1);if(x+1<w)fn(i+1);
        if(y)fn(i-w);if(y+1<h)fn(i+w);
    };
    const auto edge=[&](size_t i){return i%w==0||i%w+1==w||i/w==0||i/w+1==h;};
    for(int pass=0;pass<=6;++pass){
        std::vector<int> clearance(n,-1);
        std::vector<size_t> q;
        for(size_t i=0;i<n;++i)if(!cells[i]){clearance[i]=0;q.push_back(i);}
        for(size_t at=0;at<q.size();++at)near(q[at],[&](size_t j){
            if(clearance[j]<0){clearance[j]=clearance[q[at]]+1;q.push_back(j);}
        });
        std::vector<uint8_t> supported(n);
        q.clear();
        for(size_t i=0;i<n;++i)if(edge(i)&&clearance[i]>=radius){
            supported[i]=1;q.push_back(i);
        }
        for(size_t at=0;at<q.size();++at)near(q[at],[&](size_t j){
            if(!supported[j]&&clearance[j]>=radius){supported[j]=1;q.push_back(j);}
        });
        std::vector<int> label(n,-1);
        std::vector<size_t> mass;
        for(size_t i=0;i<n;++i)if(!supported[i]&&clearance[i]>=radius&&label[i]<0){
            const auto idx=int(mass.size());
            std::vector<size_t> lobe{i};label[i]=idx;
            for(size_t at=0;at<lobe.size();++at)near(lobe[at],[&](size_t j){
                if(!supported[j]&&clearance[j]>=radius&&label[j]<0){label[j]=idx;lobe.push_back(j);}
            });
            mass.push_back(lobe.size());
        }
        result.broadLobes=0;
        for(auto count:mass)if(count>=size_t(3*radius))++result.broadLobes;
        if(!result.broadLobes||pass==6)break;
        const auto roots=q.size();
        std::vector<size_t> pred(n,n);
        std::vector<int> length(n);
        for(size_t i=0;i<roots;++i)pred[q[i]]=q[i];
        size_t target=n;
        for(size_t at=0;at<q.size();++at){
            const auto here=q[at];
            if(label[here]>=0&&mass[size_t(label[here])]>=size_t(3*radius)){target=here;break;}
            if(length[here]>=radius*3)continue;
            near(here,[&](size_t j){
                if(cells[j]&&pred[j]==n){pred[j]=here;length[j]=length[here]+1;q.push_back(j);}
            });
        }
        if(target==n)break;
        size_t changed=0;
        for(size_t p=target;pred[p]!=p;p=pred[p]){
            if(clearance[p]>=radius)continue;
            const int cx=int(p%w),cy=int(p/w);
            for(int y=cy-radius;y<=cy+radius;++y)for(int x=cx-radius;x<=cx+radius;++x){
                if(x<0||y<0||x>=int(w)||y>=int(h)||std::abs(x-cx)+std::abs(y-cy)>radius)continue;
                const auto j=size_t(y)*w+size_t(x);
                if(native[j]&&!cells[j]){cells[j]=1;++changed;}
            }
        }
        result.restored+=changed;
        if(!changed)break;
    }
    return result;
}
}
