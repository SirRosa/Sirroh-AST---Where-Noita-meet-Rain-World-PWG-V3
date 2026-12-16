#pragma once
#include "WorldField/Plan/G6ImplicitCave.h"
#include <cstdlib>

namespace pwg::gp060::guided {
// Shape preview only. A four-connected material map lets us preserve cave
// access and keep the rock tied to a visible bank; this is not structural
// physics or a movement/clearance test.
template <class Visitor>
inline void next4(size_t p,int w,int h,Visitor visit){
    const int x=int(p%w),z=int(p/w);
    if(x>0)visit(p-1);if(x+1<w)visit(p+1);
    if(z>0)visit(p-w);if(z+1<h)visit(p+w);
}
inline std::vector<uint8_t> boundaryReach(const std::vector<uint8_t>& map,int w,int h,bool rock){
    std::vector<uint8_t> seen(map.size());
    std::vector<size_t> q;
    const auto visit=[&](size_t p){
        if(!seen[p]&&bool(map[p])==rock){seen[p]=1;q.push_back(p);}
    };
    if(rock){
        for(int x=0;x<w;++x)visit(size_t(x));
        for(int z=0;z<h;++z){visit(size_t(z)*w);visit(size_t(z)*w+w-1);}
    }else{
        for(int x=0;x<w;++x)visit(size_t(h-1)*w+x);
    }
    for(size_t i=0;i<q.size();++i)next4(q[i],w,h,visit);
    return seen;
}
inline void prepareGuide(std::vector<uint8_t>& map,const std::vector<uint8_t>& base,int w,int h){
    if(w<3||h<3||map.size()!=size_t(w)*h||map.size()!=base.size())return;
    const auto sky=boundaryReach(map,w,h,false);
    for(size_t p=0;p<map.size();++p)if(!sky[p]&&base[p])map[p]=1;
    const auto bank=boundaryReach(map,w,h,true);
    for(size_t p=0;p<map.size();++p)if(map[p]&&!bank[p])map[p]=0;
}
inline bool oneSideGroup(const std::vector<uint8_t>& map,int w,int x,int z,bool value){
    constexpr int dx[]={0,1,1,1,0,-1,-1,-1};
    constexpr int dz[]={-1,-1,0,1,1,1,0,-1};
    bool equal[8],seen[8]{};
    for(int i=0;i<8;++i)equal[i]=bool(map[size_t(z+dz[i])*w+x+dx[i]])==value;
    int groups=0;
    for(int i=0;i<8;i+=2){
        if(!equal[i]||seen[i])continue;
        if(++groups>1)return false;
        int j=i;
        for(int turn=0;turn<8&&equal[j];++turn){seen[j]=true;j=(j+1)&7;}
        j=(i+7)&7;
        for(int turn=0;turn<8&&equal[j];++turn){seen[j]=true;j=(j+7)&7;}
    }
    return groups==1;
}
inline void contourField(std::vector<uint8_t>& map,const std::vector<uint8_t>& base,
    int w,int h,int32_t originX,int32_t originZ,int32_t pitch,uint64_t seed){
    if(w<3||h<3||map.size()!=size_t(w)*h||map.size()!=base.size()||pitch<1)return;
    std::vector<int> dist(map.size(),-1);
    std::vector<size_t> q;
    for(size_t p=0;p<map.size();++p){
        next4(p,w,h,[&](size_t j){if(dist[p]<0&&map[j]!=map[p]){dist[p]=0;q.push_back(p);}});
    }
    for(size_t k=0;k<q.size();++k)next4(q[k],w,h,[&](size_t j){
        if(dist[j]<0){dist[j]=dist[q[k]]+1;q.push_back(j);}
    });
    const auto signedMargin=[&](int x,int z){
        const auto i=size_t(std::clamp(z,0,h-1))*w+std::clamp(x,0,w-1);
        return (map[i]?1:-1)*(2*std::clamp(dist[i],0,16)+1);
    };
    const auto smoothMargin=[&](int32_t xx,int32_t zz){
        xx=std::clamp(xx,0,(w-1)*256);zz=std::clamp(zz,0,(h-1)*256);
        const auto x=xx/256,z=zz/256,u=xx%256,v=zz%256;
        const auto top=signedMargin(x,z)*(256-u)+signedMargin(x+1,z)*u;
        const auto bottom=signedMargin(x,z+1)*(256-u)+signedMargin(x+1,z+1)*u;
        return (top*(256-v)+bottom*v)/256;
    };
    auto target=map;
    for(int z=1;z+1<h;++z)for(int x=1;x+1<w;++x){
        const auto i=size_t(z)*w+x;
        if(!base[i]||dist[i]<0||dist[i]>10)continue;
        // Don't erase terrain exterior; change the cave wall, not the
        // profile where the undisturbed country meets daylight.
        const bool exterior=(z+2>=h)||!base[size_t(z+2)*w+x];
        if(exterior)continue;
        const auto ax=originX+x*pitch+pitch/2,az=originZ+z*pitch+pitch/2;
        const auto broad=erosion::texture(seed^0x42454e444649454cULL,ax+az/5,az-ax/7,1040,850);
        const auto bed=erosion::texture(seed^0x534c415445464f4cULL,ax-az/6,az+ax/4,460,260);
        const auto grain=erosion::texture(seed^0x4544474553434152ULL,ax,az,205,140);
        const auto xx=x*256+broad*256/22,zz=z*256+bed*256/22;
        // Actual contour is a continuous biased distance field. The plan
        // determines which regions connect, not the previous wall outline.
        const int room=(smoothMargin(xx,zz)*4+smoothMargin(xx-256,zz)+smoothMargin(xx+256,zz)
            +smoothMargin(xx,zz-256)+smoothMargin(xx,zz+256))/8;
        target[i]=uint8_t(room+broad*256/22+bed*256/17+grain*256/32>0);
    }
    // Move the material boundary only through locally topology-preserving
    // flips. Neither a new disconnected cave nor a floating solid island
    // can be introduced while the 4-neighbor rule holds on both sides.
    for(int pass=0;pass<6;++pass)for(int k=1;k+1<h;++k)for(int l=1;l+1<w;++l){
        const int z=(pass&2)?h-1-k:k,x=(pass&1)?w-1-l:l;
        const auto i=size_t(z)*w+x;
        if(target[i]==map[i])continue;
        if(oneSideGroup(map,w,x,z,false)&&oneSideGroup(map,w,x,z,true))map[i]=target[i];
    }
}

// Keep an attached scallop along the walls, but don't leave a full room
// hidden beyond a pinhole. The width here is a visual design threshold,
// not a statement that the character can traverse it.
inline void keepReadableEntrances(std::vector<uint8_t>& map,const std::vector<uint8_t>& base,int w,int h,int radius){
    if(w<3||h<3||map.size()!=size_t(w)*h||map.size()!=base.size()||radius<2)return;
    std::vector<int> clearance(map.size(),-1);
    std::vector<size_t> q;
    for(size_t p=0;p<map.size();++p)if(map[p]){clearance[p]=0;q.push_back(p);}
    for(size_t k=0;k<q.size();++k)next4(q[k],w,h,[&](size_t j){
        if(clearance[j]<0){clearance[j]=clearance[q[k]]+1;q.push_back(j);}
    });
    std::vector<int> fromOpen(map.size(),-1);
    q.clear();
    const auto core=[&](size_t p){
        if(!map[p]&&clearance[p]>=radius&&fromOpen[p]<0){fromOpen[p]=0;q.push_back(p);}
    };
    for(int x=0;x<w;++x)core(size_t(h-1)*w+x);
    for(size_t k=0;k<q.size();++k)next4(q[k],w,h,core);
    for(size_t k=0;k<q.size();++k){
        const int steps=fromOpen[q[k]]+1;
        if(steps>radius+6)continue;
        next4(q[k],w,h,[&](size_t j){
            if(!map[j]&&fromOpen[j]<0){fromOpen[j]=steps;q.push_back(j);}
        });
    }
    for(size_t p=0;p<map.size();++p)if(base[p]&&fromOpen[p]<0)map[p]=1;
}

// Keep (rather than invent) the approach to a large chamber. If an actual
// air route already exists but its throat is hairline, relax the narrow
// portion before shaping the wall. This changes outline in the preview
// only; it is not a destruction or character clearance subsystem.
inline int relaxExistingThroats(std::vector<uint8_t>& map,int w,int h,int radius){
    if(w<3||h<3||map.size()!=size_t(w)*h||radius<2)return 0;
    const auto n=map.size();
    int total=0;
    for(int pass=0;pass<5;++pass){
        std::vector<int> clearance(n,-1);
        std::vector<size_t> q;
        for(size_t p=0;p<n;++p)if(map[p]){clearance[p]=0;q.push_back(p);}
        for(size_t t=0;t<q.size();++t)next4(q[t],w,h,[&](size_t j){
            if(clearance[j]<0){clearance[j]=clearance[q[t]]+1;q.push_back(j);}
        });
        std::vector<uint8_t> sky(n);
        q.clear();
        const auto open=[&](size_t p){
            if(clearance[p]>=radius&&!sky[p]){sky[p]=1;q.push_back(p);}
        };
        for(int x=0;x<w;++x)open(size_t(h-1)*w+x);
        for(size_t t=0;t<q.size();++t)next4(q[t],w,h,open);
        std::vector<int> label(n,-1),mass;
        std::vector<size_t> lobes;
        for(size_t p=0;p<n;++p)if(!sky[p]&&clearance[p]>=radius&&label[p]<0){
            label[p]=int(mass.size());lobes.clear();lobes.push_back(p);
            for(size_t t=0;t<lobes.size();++t)next4(lobes[t],w,h,[&](size_t j){
                if(!sky[j]&&clearance[j]>=radius&&label[j]<0){label[j]=label[p];lobes.push_back(j);}
            });
            mass.push_back(int(lobes.size()));
        }
        size_t target=n;
        std::vector<size_t> pred(n,n);
        std::vector<int> d(n);
        for(const auto p:q)pred[p]=p;
        for(size_t t=0;t<q.size();++t){
            const auto p=q[t];
            if(label[p]>=0&&mass[size_t(label[p])]>=105){target=p;break;}
            if(d[p]>=radius*6)continue;
            next4(p,w,h,[&](size_t j){if(!map[j]&&pred[j]==n){pred[j]=p;d[j]=d[p]+1;q.push_back(j);}});
        }
        if(target==n)break;
        std::vector<uint8_t> allow(n);
        for(size_t p=target;pred[p]!=p;p=pred[p]){
            if(clearance[p]>=radius)continue;
            const int cx=int(p%w),cz=int(p/w);
            for(int z=cz-radius;z<=cz+radius;++z)for(int x=cx-radius;x<=cx+radius;++x){
                if(x<=0||x+1>=w||z<=0||z+1>=h||std::abs(x-cx)+std::abs(z-cz)>=radius+1)continue;
                allow[size_t(z)*w+x]=1;
            }
        }
        int changed=0;
        for(int sweep=0;sweep<radius;++sweep)for(int z=1;z+1<h;++z)for(int x=1;x+1<w;++x){
            const auto p=size_t(z)*w+x;
            if(allow[p]&&map[p]&&oneSideGroup(map,w,x,z,false)&&oneSideGroup(map,w,x,z,true)){
                map[p]=0;++changed;
            }
        }
        total+=changed;
        if(!changed)break;
    }
    return total;
}
}
