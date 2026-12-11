#pragma once
#include "WorldField/ActiveSetA.h"
#include <cmath>

namespace pwg::field::visual::showcase {
// DEC041 only: authored cross-section, not a generator. Keep baseline upper
// support strip at z20..30, exact J2 witnesses and native initial pawn height.
// The same physical 10cm authored grid is replicated at both resolutions.
inline bool admitted(const Config& cfg,const a2::ActiveSet& active){
    return active.accepts(cfg)&&!active.isLegacy()&&
        ((cfg.side==128&&cfg.cellCmNumerator==10)||(cfg.side==256&&cfg.cellCmNumerator==5))&&
        cfg.cellCmDenominator==1&&active.owners()==std::vector<Key>{{-1,-1},{-1,0},{0,-1},{0,0}}&&
        active.resident().size()==16;
}
inline MaterialId authored(int x,int z){
    // x,z are cell centers on the shared 10cm authored grid (fixture range).
    const int ax=std::abs(x);
    const MaterialId primary=x<0?7:42;
    // Bottom of the underground chamber, stepped in physical 10cm multiples.
    const int lower=-570-((ax/160)%3)*20;
    // Thick rock below the cavern, side walls extend outside the visible span.
    if(z<lower)return 7;
    // Upper earth slab, with a pre-existing air shaft under the removable strip.
    // Shaft is wider than native removal (-120..120), so support really drops.
    if(z<30&&z>=-140&&ax>=140)return z< -50?7:primary;
    if(z>=20&&z<30)return primary;
    // Chamber side walls are outside the ordinary spawn and center destruction.
    if(ax>=1100&&z< -140)return 7;
    // Cave overhang left of entrance; do not obstruct old J2 air landmarks at ~650cm.
    // Rounded stepped silhouettes, deliberately bounded (<512 contour runs).
    if(x< -320){
        const int edge=740+(((-x-320)/100)%4)*20;
        const int top=1050+(((-x-320)/140)%3)*30;
        if(z>=edge&&z<top)return z>=top-50?42:7;
    }
    return 0;
}
inline Chunks chunks(const Config& cfg,const Registry& reg,uint64_t epoch,
                     const a2::ActiveSet& active,uint16_t bottom,uint16_t thickness,uint16_t half){
    if(!epoch||!admitted(cfg,active)||!reg.find(0)||!reg.find(7)||!reg.find(42)||
       !reg.find(7)->solid||!reg.find(42)->solid)return {};
    const int n=cfg.side,cm=cfg.cellCmNumerator,scale=10/cm;
    if(bottom!=2*scale||thickness!=scale||half!=12*scale)return {};
    Chunks result;
    for(Key k:active.resident()){
        if(k.x< -2||k.x>1||k.z< -2||k.z>1)return {};
        std::vector<MaterialId> cells(size_t(n)*n);
        for(int z=0;z<n;++z)for(int x=0;x<n;++x){
            int xx=int(k.x)*1280+(x*cm/10)*10+5;
            int zz=int(k.z)*1280+(z*cm/10)*10+5;
            cells[size_t(z)*n+x]=authored(xx,zz);
        }
        auto ch=Chunk::create({k,epoch,1},cfg.side,std::move(cells),reg);
        if(!ch)return {};result.emplace(k,std::move(ch));
    }
    return result;
}
// Explicit C19 paired-density harness variant of the *same* Showcase
// physical layout. It adds 36 isolated 20cm squares in pre-existing air,
// outside the native POI/player action corridor. Nothing changes in the
// default field, admission, transport, generator or gameplay policy.
inline std::optional<Chunks> denseWorldFixture(const Config& cfg,const Registry& reg,
        uint64_t epoch,const a2::ActiveSet& active,const Chunks& sparse){
    if(!epoch||!admitted(cfg,active)||sparse.size()!=active.resident().size()||
       !reg.find(7)||!reg.find(7)->solid)return {};
    const int n=cfg.side,cm=cfg.cellCmNumerator;
    Chunks result=sparse;
    // The grass sampling columns are x=5 mod 30. All islands start
    // at x=10 mod 30 and have width20, so no change to sampled top.
    for(const Key k:std::array<Key,2>{{{-1,0},{0,0}}}){
        const auto it=sparse.find(k);
        if(it==sparse.end()||!it->second||it->second->side()!=cfg.side||
           it->second->stamp()!=Stamp{k,epoch,1})return {};
        const auto& old=*it->second;
        std::vector<MaterialId> cells(size_t(n)*n);
        for(int z=0;z<n;++z)for(int x=0;x<n;++x)cells[size_t(z)*n+x]=old.at(x,z);
        const int base=k.x<0?-1010:430;
        for(int i=0;i<6;++i)for(int j=0;j<3;++j){
            const int wx=base+i*90,wz=440+j*60;
            const int x=(wx-int(k.x)*1280)/cm,z=wz/cm,w=20/cm;
            // Prove the island and a full surrounding cell margin are
            // empty in the actual supplied fixture; never erase terrain.
            if(x<1||z<1||x+w>=n||z+w>=n)return {};
            for(int dz=-1;dz<=w;++dz)for(int dx=-1;dx<=w;++dx)
                if(cells[size_t(z+dz)*n+x+dx]!=0)return {};
            for(int dz=0;dz<w;++dz)for(int dx=0;dx<w;++dx)
                cells[size_t(z+dz)*n+x+dx]=7;
        }
        auto ch=Chunk::create(old.stamp(),cfg.side,std::move(cells),reg);
        if(!ch)return {};
        result[k]=std::move(ch);
    }
    return result;
}
enum class Kind:uint8_t{Grass,Root,Stone,Fungi,Fire};
struct Anchor {
    Kind kind;Address cell;double x,z,width,height;uint32_t salt;
};
// Exact current immutable root only. No fallback to old v2 state or unknown=air.
inline std::optional<bool> occupied(const Snapshot& root,Address p){
    auto it=root.chunks().find(p.chunk);
    if(it==root.chunks().end()||!it->second||!root.derivedReady(p.chunk)||
       p.x>=root.config().side||p.z>=root.config().side)return {};
    auto m=root.registry().find(it->second->at(p.x,p.z));
    if(!m)return {};return m->solid;
}
inline uint32_t stable(int x,int z,uint64_t seed){
    uint64_t h=seed;hashWord(h,uint64_t(int64_t(x)));hashWord(h,uint64_t(int64_t(z)));
    return uint32_t(h^(h>>32));
}
inline std::optional<Address> local(const Snapshot& root,int x,int z){
    const auto cm=int(root.config().cellCmNumerator);
    auto floorDiv=[&](int a){return a>=0?a/cm:-((-a+cm-1)/cm);};
    return address(floorDiv(x),floorDiv(z),root.config().side);
}
inline std::optional<bool> solidAt(const Snapshot& root,int x,int z){
    auto a=local(root,x,z);return a?occupied(root,*a):std::nullopt;
}
inline bool validAnchor(const Snapshot& root,const Anchor& a){
    auto solid=occupied(root,a.cell);
    const bool hangs=a.kind==Kind::Root;
    auto adj=offset(a.cell,0,hangs?-1:1,root.config().side);
    auto air=adj?occupied(root,*adj):std::nullopt;
    return solid&&*solid&&air&&!*air;
}
inline std::optional<std::vector<Anchor>> decorations(const Snapshot& root){
    const auto& cfg=root.config();const int cm=cfg.cellCmNumerator;
    if(!cfg.valid()||cfg.cellCmDenominator!=1||
       !((cfg.side==128&&cm==10)||(cfg.side==256&&cm==5)))return {};
    for(Key k:std::vector<Key>{{-1,-1},{-1,0},{0,-1},{0,0}})
        if(!root.derivedReady(k))return {};
    std::vector<Anchor> out;out.reserve(256);
    // Exact 10cm spacing of candidate world columns shared by both profiles.
    // Anchor top/bottom coordinates always come from actual cell boundaries.
    auto emit=[&](Kind kind,int x,int z,double w,double h,uint32_t salt){
        auto a=local(root,x,z);if(!a)return;
        double boundary=(std::floor(double(z)/cm)+(kind==Kind::Root?0.:1.))*cm;
        Anchor v{kind,*a,double(x),boundary,w,h,salt};
        if(validAnchor(root,v)&&out.size()<320)out.push_back(v);
    };
    for(int x=-1045;x<=1045;x+=30){
        // Highest visible ground (grass on both open surface and roof).
        for(int z=1185;z>=25;z-=cm){
            auto s=solidAt(root,x,z),a=solidAt(root,x,z+cm);
            if(!s||!a)return {};
            if(*s&&!*a){
                const auto salt=stable(x,int(std::floor(double(z)/10))*10,cfg.seed);
                for(int blade=0;blade<3;++blade){
                    int xx=x+(blade-1)*6;
                    emit(Kind::Grass,xx,z,6.+(salt>>(blade*4)&7),
                         24.+(salt>>(blade*5)&31),salt+uint32_t(blade));
                }
                break;
            }
        }
        // Hanging roots under upper slab, including underside of seam strip.
        if((x+1045)%90==0){
            for(int z=25;z>=-155;z-=cm){
                auto s=solidAt(root,x,z),a=solidAt(root,x,z-cm);
                if(!s||!a)return {};
                if(*s&&!*a){
                    auto salt=stable(x,int(std::floor(double(z)/10))*10,cfg.seed+1);
                    emit(Kind::Root,x,z,9.+(salt&7),45.+(salt>>5&63),salt);
                    break;
                }
            }
        }
    }
    for(int x=-945;x<=945;x+=150){
        // Cave floor decorations; ensure anchor and sufficient vertical air.
        for(int z=-345;z>=-665;z-=cm){
            auto s=solidAt(root,x,z),a=solidAt(root,x,z+cm);
            if(!s||!a)return {};
            if(*s&&!*a){
                auto salt=stable(x,int(std::floor(double(z)/10))*10,cfg.seed+2);
                Kind k=(x==-345||x==555)?Kind::Fire:((salt&1)?Kind::Stone:Kind::Fungi);
                auto clear=solidAt(root,x,z+70);
                if(clear&&!*clear)emit(k,x,z,k==Kind::Fire?36.:45.,k==Kind::Fire?95.:42.,salt);
                break;
            }
        }
    }
    return out;
}
} // namespace pwg::field::visual::showcase
