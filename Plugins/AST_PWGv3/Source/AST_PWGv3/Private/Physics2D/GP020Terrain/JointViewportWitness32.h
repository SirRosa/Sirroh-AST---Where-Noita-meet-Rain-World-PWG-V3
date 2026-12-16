// J2 scoped rendered-viewport witness. Not physical scanout or GPU fence proof.
// Only actual capture adapter may supply real pixels; tests use synthetic images.
#pragma once
#include "Integration/GP020GP030J1.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Visual/SceneMode.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
namespace d32::terrain::viewport {
namespace j=pwg::j1;namespace f=pwg::field;
struct Rgb {uint8_t r=0,g=0,b=0;bool operator==(const Rgb&)const=default;};
struct Point {int x=0,y=0;bool operator==(const Point&)const=default;};
struct WorldPoint {double x=0,z=0;bool operator==(const WorldPoint&)const=default;};
using Landmarks=std::array<WorldPoint,15>; // left control, right control, left seam, right seam, air
using Samples=std::array<Point,15>;
struct Layout {Landmarks points{};bool removed=false,anchorLost=false,product=false;std::array<bool,15> occupied{};};
struct Plan {int width=0,height=0;Samples points{};bool operator==(const Plan&)const=default;};
struct Result {std::array<Rgb,15> medians{};bool pass=false;};
inline int distance(Rgb a,Rgb b){return std::max({std::abs(int(a.r)-b.r),std::abs(int(a.g)-b.g),std::abs(int(a.b)-b.b)});}
inline bool valid(const Plan& p){
    if(p.width<64||p.height<64||uint64_t(p.width)*uint64_t(p.height)>4194304)return false;
    for(size_t i=0;i<p.points.size();++i){
        auto a=p.points[i];if(a.x<2||a.y<2||a.x>=p.width-2||a.y>=p.height-2)return false;
        for(size_t k=0;k<i;++k){auto b=p.points[k];if(std::abs(a.x-b.x)<=4&&std::abs(a.y-b.y)<=4)return false;}
    }
    return true;
}
// Fixed two-owner J2 layout. Derive expected material/air from exact root,
// not from renderer state. Both removal groups must agree; partial cut refuses.
inline std::optional<Layout> layout(const j::BoundLease& b,uint16_t bottom,uint16_t thickness,uint16_t half){
    if(!b||!b->finalRoot||!b->source||!bottom||!thickness)return {};
    const auto& cfg=b->finalRoot->config();const auto side=cfg.side;
    if(!cfg.valid()||cfg.cellCmDenominator!=1||
       !((side==128&&cfg.cellCmNumerator==10)||(side==256&&cfg.cellCmNumerator==5))||
       b->id.content.origin.chunk.x||b->id.content.origin.chunk.z)return {};
    const auto cm=cfg.cellCmNumerator;
    if(uint32_t(bottom)+thickness>=side||uint32_t(half)*cm<60||uint32_t(half)*cm>1220)return {};
    Layout l;auto root=b->finalRoot;auto left=root->chunks().find({-1,0}),right=root->chunks().find({0,0});
    if(left==root->chunks().end()||right==root->chunks().end())return {};
    const uint16_t z=uint16_t(bottom+thickness/2);
    auto at=[&](bool r,uint16_t x,uint16_t y){return (r?right:left)->second->at(x,y);};
    auto p=[&](bool r,uint16_t x,uint16_t y){return WorldPoint{(double(x)+(r?0.:-double(side))+.5)*cm,(double(y)+.5)*cm};};
    const auto nearMaterial=at(false,uint16_t(side-half/2),z);
    if(nearMaterial!=0&&nearMaterial!=7)return {};
    l.removed=nearMaterial==0;
    for(uint16_t i=0;i<3;++i){
        const uint16_t li=uint16_t((uint32_t(side-half)*(i+1))/4);
        const uint16_t ri=uint16_t(half+(uint32_t(side-half)*(i+1))/4);
        const uint16_t a=uint16_t(side-half+(uint32_t(half)*(i+1))/4);
        const uint16_t c=uint16_t((uint32_t(half)*(i+1))/4);
        if(at(false,li,z)!=7||at(true,ri,z)!=42||at(false,a,z)!=(l.removed?0:7)||at(true,c,z)!=(l.removed?0:42))return {};
        // Air witnesses above the floor; far from the pawn-facing seam.
        const bool rightAir=i==2;const uint16_t airX=rightAir?ri:li;
        const uint16_t airZ=uint16_t(bottom+thickness+(side-1-bottom-thickness)/2);
        if(at(rightAir,airX,airZ)!=0)return {};
        l.points[i]=p(false,li,z);l.points[3+i]=p(true,ri,z);
        l.points[6+i]=p(false,a,z);l.points[9+i]=p(true,c,z);l.points[12+i]=p(rightAir,airX,airZ);
        if(cfg.generatorHash==f::visual::ShowcaseGeneratorHash&&side==256&&thickness==2){
            // Both actual rows must independently agree with canonical
            // occupancy. Project the center of the physical 10cm slab,
            // not the upper 5cm cell center near the masked edge.
            if(at(false,li,bottom)!=7||at(true,ri,bottom)!=42||
               at(false,a,bottom)!=(l.removed?0:7)||at(true,c,bottom)!=(l.removed?0:42))return {};
            for(size_t j:{size_t(i),size_t(3+i),size_t(6+i),size_t(9+i)})
                l.points[j].z=(double(bottom)+double(thickness)*.5)*cm;
        }
    }
    if(side==128&&b->id.content.nextTx==2&&!l.removed&&at(false,63,60)==0&&at(false,64,60)==0&&
       at(false,59,60)==7&&at(false,68,60)==7&&at(true,64,60)==42){
        l.anchorLost=true;
        l.points[6]=p(false,59,60);l.points[7]={-640.,605.};l.points[8]=p(false,68,60);
    }
    return l;
}
// Product mutations are not the historical fixed two-sided seam removal.
 // Keep the real pixel gate, choose a changed region from canonical before/
 // after roots and independent controls from the visible fixture. No fallback
 // to the fixture's "both entire groups removed" predicate.
inline std::optional<Layout> productLayout(const j::BoundLease& b,uint16_t bottom,uint16_t thickness,uint16_t half){
    if(!b||!b->finalRoot||!b->source)return {};
    if(b->id.content.nextTx==1)return layout(b,bottom,thickness,half);
    const auto root=b->finalRoot,base=b->source->base;
    if(!base||!bottom||!thickness||
       root->config().world!=base->config().world||root->config().side!=base->config().side||
       root->config().cellCmNumerator!=base->config().cellCmNumerator||root->config().cellCmDenominator!=base->config().cellCmDenominator||
       root->config().schema!=base->config().schema||root->config().generatorHash!=base->config().generatorHash||
       root->config().generatorVersion!=base->config().generatorVersion||root->config().seed!=base->config().seed||
       b->id.content.origin.chunk.x||b->id.content.origin.chunk.z)return {};
    const auto& cfg=root->config();const int side=cfg.side,cm=cfg.cellCmNumerator;
    if(cfg.cellCmDenominator!=1||!((side==128&&cm==10)||(side==256&&cm==5))||
       uint32_t(bottom)+thickness>=uint32_t(side))return {};
    auto material=[&](const j::Root& r,int x,int z)->std::optional<f::MaterialId>{
        if(z<-side||z>=side||x<-side||x>=side)return {};
        auto it=r->chunks().find({x<0?-1:0,z<0?-1:0});if(it==r->chunks().end())return {};
        return it->second->at(uint16_t(x<0?x+side:x),uint16_t(z<0?z+side:z));
    };
    Layout l;l.product=true;l.removed=true;
    size_t n=0,solids=0;
    auto add=[&](int x,int z,bool requireAir){
        if(n>=l.points.size())return false;
        const auto m=material(root,x,z);if(!m)return false;
        const auto* def=root->registry().find(*m);if(!def|| (requireAir&&*m!=0))return false;
        const WorldPoint p{(double(x)+.5)*cm,(double(z)+.5)*cm};
        for(size_t i=0;i<n;++i)if(std::abs(l.points[i].x-p.x)<20.&&std::abs(l.points[i].z-p.z)<20.)return false;
        l.points[n]=p;l.occupied[n]=def->solid;if(def->solid)++solids;++n;return true;
    };
    // A changed air run wide enough for a real 3x3 capture. Across x=0
    // the same scan treats both owners as one canonical run.
    const int z=int(bottom+thickness/2);
    int bestStart=0,best=0,bestZ=z;
    auto scanRow=[&](int row){
        int start=0,len=0;
        for(int x=-side;x<side;++x){
            const f::Key key{x<0?-1:0,row<0?-1:0};
            const auto prior=base->chunks().find(key),next=root->chunks().find(key);
            // Immutable unchanged chunks cannot contain a changed cell.
            if(prior==base->chunks().end()||next==root->chunks().end()||prior->second==next->second){
                len=0;x=x<0?-1:side-1;continue;
            }
            const auto old=material(base,x,row),now=material(root,x,row);
            const auto* def=old?base->registry().find(*old):nullptr;
            if(def&&def->solid&&now&&*now==0){
                if(!len)start=x;
                ++len;if(len>best){best=len;bestStart=start;bestZ=row;}
            }else len=0;
        }
    };
    scanRow(z);
    // Product tool may remove a ledge/wall/ceiling without touching the
    // floor. Only the canonical before/after delta may select a witness.
    // The four visible owners are bounded to 4*256*256 cells.
    if(!best)for(int row=-side;row<side;++row)if(row!=z)scanRow(row);
    if(!best||!add(bestStart+best/2,bestZ,true))return {};
    // 11 separated canonical controls in the visible two-owner floor.
    // Avoid the changed witness so the pixel median regions do not overlap.
    for(int x=-side+side/12;x<side&&n<12;x+=std::max(1,side/12))add(x,z,false);
    if(n!=12||solids<3)return {};
    const int airZ=int(bottom+thickness+(side-1-bottom-thickness)/2);
    for(int x:{-side/2,side/2,0})if(!add(x,airZ,true))return {};
    return n==15?std::optional<Layout>(l):std::nullopt;
}
inline std::optional<Layout> layoutFor(const j::BoundLease& b,uint16_t bottom,uint16_t thickness,uint16_t half,bool product){
    if(b&&b->finalRoot&&pwg::gp060::isGeneratedWitnessHash(b->finalRoot->config().generatorHash)){
        if(product||b->id.content.origin.chunk.x||b->id.content.origin.chunk.z) return {};
        const auto anchors=pwg::gp060::freshFixtureAnchors(b->finalRoot);
        if(!anchors) return {};
        Layout l; l.product=true; // semantic occupancy + exact admitted texels, not a legacy slab palette
        for(size_t i=0;i<anchors->size();++i){
            const auto& p=(*anchors)[i];l.points[i]={p.x,p.z};l.occupied[i]=p.solid;
        }
        return l;
    }
    return product?productLayout(b,bottom,thickness,half):layout(b,bottom,thickness,half);
}
inline Rgb median(std::array<Rgb,9> a){
    std::array<uint8_t,9> r{},g{},b{};
    for(size_t i=0;i<a.size();++i){r[i]=a[i].r;g[i]=a[i].g;b[i]=a[i].b;}
    std::sort(r.begin(),r.end());std::sort(g.begin(),g.end());std::sort(b.begin(),b.end());
    return {r[4],g[4],b[4]};
}
inline Result captureMedians(const Plan& p,std::span<const Rgb> pixels){
    Result result;
    if(!valid(p)||pixels.size()!=size_t(p.width)*size_t(p.height))return result;
    for(size_t i=0;i<p.points.size();++i){
        auto q=p.points[i];std::array<Rgb,9> a{};size_t n=0;
        for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)a[n++]=pixels[size_t(q.y+y)*size_t(p.width)+size_t(q.x+x)];
        result.medians[i]=median(a);
    }
    return result;
}
inline Result validatePixels(const Plan& p,bool removed,std::span<const Rgb> pixels,bool anchorLost=false){
    if(!valid(p)||pixels.size()!=size_t(p.width)*size_t(p.height))return {};
    auto result=captureMedians(p,pixels);auto& m=result.medians;
    // Fixed fixture palette from A's BGRA8 tints; broad diagnostic tolerance
    // for SDR transform, and same-frame controls. No production color SLA.
    constexpr Rgb left{66,58,48},right{137,91,43};
    constexpr int paletteTolerance=38,agreement=22,separation=32;
    auto group=[&](size_t from,Rgb ref,int tol){
        for(size_t i=from;i<from+3;++i)if(distance(m[i],ref)>tol)return false;return true;
    };
    if(!group(0,left,paletteTolerance)||!group(3,right,paletteTolerance)||
       !group(0,m[0],agreement)||!group(3,m[3],agreement)||!group(12,m[12],agreement)||
       distance(m[0],m[3])<separation||distance(m[0],m[12])<separation||distance(m[3],m[12])<separation)return result;
    if(anchorLost){
        if(removed||distance(m[6],m[0])>agreement||distance(m[7],m[12])>agreement||distance(m[8],m[0])>agreement)return result;
    }else if(!group(6,removed?m[12]:m[0],agreement))return result;
    if(!group(9,removed?m[12]:m[3],agreement))return result;
    result.pass=true;return result;
}
// V1: expected samples are from the exact admitted BGRA upload, not a
// regenerated approximation. Canonical layout independently determines solid/air.
template<class Sample>
Result validateStyledPixels(const Plan& p,const Layout& l,std::span<const Rgb> pixels,Sample&& sample){
    if(!valid(p)||pixels.size()!=size_t(p.width)*size_t(p.height))return {};
    auto result=captureMedians(p,pixels);const auto& m=result.medians;
    std::array<Rgb,15> expected{};std::array<bool,15> occupied{};
    for(size_t i=0;i<15;++i){
        occupied[i]=l.product?l.occupied[i]:(i<6||(i<12&&!l.removed&&(!l.anchorLost||i!=7)));
        const auto texel=sample(l.points[i].x,l.points[i].z);
        if(!texel||texel->a!=(occupied[i]?255:0))return result;
        expected[i]={texel->r,texel->g,texel->b};
    }
    // Same-frame air controls, no decorative backdrop admitted in this mode.
    // Tolerance is provisional SDR diagnostic, unchanged legacy gate below.
    constexpr int tolerance=38,airAgreement=22,contrast=32;
    for(size_t i=0;i<15;++i){
        if(!occupied[i]){if(distance(m[i],m[12])>airAgreement)return result;continue;}
        if(distance(m[i],expected[i])>tolerance||distance(m[i],m[12])<contrast)return result;
        for(size_t k=0;k<i;++k)
            if(occupied[k]&&distance(expected[i],expected[k])>=48&&distance(m[i],m[k])<24)return result;
    }
    result.pass=true;return result;
}
struct Target {j::BoundLease bound;uint64_t submitted=0;uint32_t styleVersion=0;bool product=false;};
struct Receipt {Target target;uint64_t captureFrame=0,serial=0;Result result;};
// One versioned dispatch shared by host and client. The fine style is only
// defined for the exact authored showcase grid; unknown versions fail closed.
template<class Sample>
Result validateVersionedPixels(const Target& target,const Plan& plan,const Layout& l,
                              std::span<const Rgb> pixels,Sample&& sample){
    if(!target.bound||!target.bound->finalRoot)return {};
    switch(target.styleVersion){
    case 0:if(l.product)break;return validatePixels(plan,l.removed,pixels,l.anchorLost);
    case f::visual::StyleVersion:break;
    case f::visual::GuidedV2StyleVersion:{
        const auto& cfg=target.bound->finalRoot->config();
        if((cfg.generatorHash!=pwg::gp060::GuidedWorldHash&&cfg.generatorHash!=pwg::gp060::GuidedEgressWorldHash)||cfg.side!=128||
           cfg.cellCmNumerator!=10||cfg.cellCmDenominator!=1)return {};
        break;
    }
    case f::visual::ShowcaseFineStyleVersion:{
        const auto& cfg=target.bound->finalRoot->config();
        if(cfg.generatorHash!=f::visual::ShowcaseGeneratorHash||cfg.side!=256||
           cfg.cellCmNumerator!=5||cfg.cellCmDenominator!=1)return {};
        break;
    }
    default:return {};
    }
    return validateStyledPixels(plan,l,pixels,std::forward<Sample>(sample));
}
inline bool same(const Target& a,const Target& b){return a.bound&&a.bound==b.bound&&a.submitted&&a.submitted==b.submitted&&a.styleVersion==b.styleVersion&&a.product==b.product;}
inline bool matches(const Receipt& r,const Target& t){return same(r.target,t)&&r.serial&&r.captureFrame>t.submitted&&r.result.pass;}
}
