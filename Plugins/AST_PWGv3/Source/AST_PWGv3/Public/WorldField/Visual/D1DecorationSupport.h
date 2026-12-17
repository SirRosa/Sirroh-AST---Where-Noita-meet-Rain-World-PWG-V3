#pragma once
#include "WorldField/Visual/ShowcaseField.h"
#include <tuple>
#include <set>
#include <array>

namespace pwg::field::visual::d1 {
// Stable, bounded render batches. Equality includes placement and visual
// seed, not just count: swapping one plant for another must refresh it.
struct DecorationBatches {
    std::array<std::vector<showcase::Anchor>,5> groups;
    static std::optional<DecorationBatches> partition(const std::vector<showcase::Anchor>& anchors){
        if(anchors.size()>320)return {};
        DecorationBatches out;
        for(const auto& a:anchors){
            const auto group=size_t(a.kind);
            if(group>=out.groups.size())return {};
            out.groups[group].push_back(a);
        }
        return out;
    }
    uint8_t dirtyAgainst(const DecorationBatches* before)const {
        if(!before)return 31;
        uint8_t dirty=0;
        for(size_t i=0;i<groups.size();++i){
            const auto& a=groups[i];const auto& b=before->groups[i];
            if(a.size()!=b.size()||!std::equal(a.begin(),a.end(),b.begin(),
                [](const auto& p,const auto& q){
                    return p.cell.chunk==q.cell.chunk&&p.cell.x==q.cell.x&&p.cell.z==q.cell.z&&
                        p.x==q.x&&p.z==q.z&&p.width==q.width&&p.height==q.height&&p.salt==q.salt;
                }))dirty|=uint8_t(1u<<i);
        }
        return dirty;
    }
};
// The initial canonical field determines candidate identities. A later
// committed root can only remove them. Never use a recovered live root
// as its own baseline: restore the verified TX1 base from the same world.
class BaselineDecorations {
    using Anchor=showcase::Anchor;
    Config identity_{};
    std::vector<Anchor> candidates_;
    static auto identity(const Config& x){
        return std::tuple{x.world,x.generatorVersion,x.generatorHash,x.seed,
            x.schema,x.cellCmNumerator,x.cellCmDenominator,x.side};
    }
    static bool supported(const Snapshot& r,const Anchor& a){
        if(!showcase::validAnchor(r,a))return false;
        // A hanging visual root can be removed entirely when either
        // its anchor or its small original air footprint is invalid.
        if(a.kind!=showcase::Kind::Root)return true;
        const int cm=int(r.config().cellCmNumerator);
        if(cm<=0||!std::isfinite(a.height)||a.height<=0||a.height>160.)return false;
        for(int i=1;i<=int(std::ceil(a.height/cm));++i){
            const auto p=offset(a.cell,0,-i,r.config().side);
            const auto support=p?showcase::occupied(r,*p):std::nullopt;
            if(!support||*support)return false;
        }
        return true;
    }
    // Same visual families, sizes and immutable support policy as the existing
    // showcase. Expand coverage, not the authored palette or terrain shape.
    static std::optional<std::vector<Anchor>> basinCandidates(const Snapshot& root){
        auto out=showcase::decorations(root);
        const auto& c=root.config();
        const bool legacyBasin=c.seed==3367&&root.chunks().size()==28;
        const bool generatedEgress=c.generatorHash==pwg::gp060::GuidedEgressWorldHash&&root.chunks().size()==30;
        if(!out||c.side!=128||c.cellCmNumerator!=10||(!legacyBasin&&!generatedEgress))return {};
        const size_t expectedOwners=generatedEgress?12:10;
        using KeyTuple=std::tuple<int64_t,int64_t,uint16_t,uint16_t,showcase::Kind>;
        std::set<KeyTuple> seen;
        auto id=[](const Anchor& a){return KeyTuple{a.cell.chunk.x,a.cell.chunk.z,a.cell.x,a.cell.z,a.kind};};
        for(const auto& a:*out)seen.insert(id(a));
        size_t ownerCount=0;
        for(const auto& [key,chunk]:root.chunks()){
            const auto contour=root.derived(key);
            if(!contour)continue; // unowned halo never owns decoration
            if(++ownerCount>expectedOwners||key.x< -2||key.x>1||key.z< -2||key.z>0||
               contour->owner!=chunk->stamp())return {};
            size_t added=0;
            uint8_t family[5]{};
            for(const auto& run:contour->runs){
                if(added>=24||out->size()>=320)break;
                if(run.a.z!=run.b.z||(run.direction!=0&&run.direction!=2))continue;
                const bool ceiling=run.direction==0;
                const auto lo=std::min(run.a.x,run.b.x),hi=std::max(run.a.x,run.b.x);
                if(int(hi)-int(lo)<3)continue;
                const int globalX=int(key.x)*1280+int(lo)*10;
                const int z=int(key.z)*1280+int(run.a.z)*10;
                if(ceiling&&z>100)continue;
                // Integer grid (world coordinate) preserves phase at owner seams.
                const int spacing=ceiling?90:(z>0?30:150);
                const int phase=ceiling?-1045:(z>0?-1045:-945);
                const int rem=((globalX-phase)%spacing+spacing)%spacing;
                for(int x=globalX+(rem?spacing-rem:0);x<globalX+int(hi-lo)*10&&added<24;x+=spacing){
                    if(std::abs(x)<=1045&&z> -665)continue; // preserve the central pass verbatim
                    const int col=(x-int(key.x)*1280)/10;
                    const auto cell=offset(Address{key,0,0},col,int(run.a.z)-(ceiling?0:1),128);
                    if(!cell||cell->chunk!=key)continue;
                    const auto salt=showcase::stable(x,z,c.seed+(ceiling?1:z>0?0:2));
                    const auto kind=ceiling?showcase::Kind::Root:(z>0?showcase::Kind::Grass:
                        ((salt&1)?showcase::Kind::Stone:showcase::Kind::Fungi));
                    const auto which=uint8_t(kind);
                    if(family[which]>=8)continue;
                    const double width=ceiling?9.+(salt&7):z>0?6.+(salt&7):45.;
                    const double height=ceiling?45.+((salt>>5)&63):z>0?24.+(salt&31):42.;
                    if(!ceiling&&z<=0){
                        const auto high=showcase::solidAt(root,x,z+70);
                        if(!high||*high)continue;
                    }
                    const Anchor a{kind,*cell,double(x),double(z),width,height,salt};
                    if(!supported(root,a)||!seen.insert(id(a)).second)continue;
                    out->push_back(a);++added;++family[which];
                }
            }
        }
        if(ownerCount!=expectedOwners)return {};
        return out;
    }
public:
    static std::optional<BaselineDecorations> capture(const Snapshot& verifiedBase,bool completeBasin=false){
        if(verifiedBase.transaction()!=1)return {};
        auto list=completeBasin?basinCandidates(verifiedBase):showcase::decorations(verifiedBase);
        if(!list||list->size()>320)return {};
        BaselineDecorations result;result.identity_=verifiedBase.config();
        for(const auto& a:*list)if(supported(verifiedBase,a))result.candidates_.push_back(a);
        return result;
    }
    std::optional<std::vector<Anchor>> project(const Snapshot& current)const{
        if(current.transaction()==0||identity(current.config())!=identity(identity_))return {};
        std::vector<Anchor> result;result.reserve(candidates_.size());
        for(const auto& a:candidates_)if(supported(current,a))result.push_back(a);
        return result;
    }
};
}
