#pragma once
#include "ConsumerA1.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include <cmath>

namespace pwg::field::a2 {
// Immutable LOCAL admission policy, not wire authority or a new world format.
// Config + exact owner/halo manifests already participate in ContentId.digest.
// New profiles require explicit composition; legacy transport is NOT widened.
class ActiveSet final {
    uint16_t side_=128;
    uint32_t numerator_=10,denominator_=1;
    size_t runs_=128;
    std::vector<Key> owners_{{-1,0},{0,0}};
    std::vector<Key> resident_;
    bool legacy_=true;
    bool guidedBasinLocal_=false;
    size_t guidedInitialRuns_=0;
    ActiveSet(){
        for(int x=-2;x<=1;++x)for(int z=-1;z<=1;++z)resident_.push_back({x,z});
    }
public:
    static const ActiveSet& legacy(){static const ActiveSet value;return value;}
    // Experimental envelope, NOT D-02/product budgets. Hard bounds prevent an
    // accidental "all resident chunks are active" conversion. Keep keys sorted.
    static std::optional<ActiveSet> create(const Config& config,std::vector<Key> owners,size_t runs){
        if(!config.valid()||(config.side!=128&&config.side!=256)||
           owners.empty()||owners.size()>4||!runs||runs>512||
           !std::is_sorted(owners.begin(),owners.end())||
           std::adjacent_find(owners.begin(),owners.end())!=owners.end())return {};
        return compose(config,std::move(owners),runs,false);
    }
    // A single, measured standalone terrain publication. This does not
    // change the original active set or declare a larger wire/save profile.
    static std::optional<ActiveSet> createGuidedBasinLocal(const Config& config){
        if(!config.valid()||config.side!=128||config.cellCmNumerator!=10||
           config.cellCmDenominator!=1||config.seed!=3367||config.generatorVersion!=2)return {};
        auto out=compose(config,{{-2,-2},{-2,-1},{-1,-2},{-1,-1},{-1,0},
            {0,-2},{0,-1},{0,0},{1,-2},{1,-1}},2559,true);
        if(out)out->guidedInitialRuns_=2512;
        return out;
    }
    // Full generated window with its exact halo and the same physical cap; the initial count
    // must come from the deterministic G4 witness for this generated layout.
    static std::optional<ActiveSet> createGuidedEgressLocal(const Config& config,size_t certifiedRuns){
        if(!config.valid()||config.side!=128||config.cellCmNumerator!=10||config.cellCmDenominator!=1||
           config.generatorVersion!=2||config.generatorHash!=pwg::gp060::GuidedEgressWorldHash||
           !certifiedRuns||certifiedRuns>2559)return {};
        auto out=compose(config,{{-2,-2},{-2,-1},{-2,0},{-1,-2},{-1,-1},{-1,0},
            {0,-2},{0,-1},{0,0},{1,-2},{1,-1},{1,0}},2559,true);
        if(out)out->guidedInitialRuns_=certifiedRuns;
        return out;
    }
private:
    static std::optional<ActiveSet> compose(const Config& config,std::vector<Key> owners,
        size_t runs,bool localBasin){
        ActiveSet out;out.legacy_=false;out.guidedBasinLocal_=localBasin;out.side_=config.side;
        out.numerator_=config.cellCmNumerator;out.denominator_=config.cellCmDenominator;
        out.runs_=runs;out.owners_=std::move(owners);out.resident_.clear();
        for(auto key:out.owners_)for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z){
            auto k=neighbor(key,x,z);if(!k)return {};
            out.resident_.push_back(*k);
        }
        std::sort(out.resident_.begin(),out.resident_.end());
        out.resident_.erase(std::unique(out.resident_.begin(),out.resident_.end()),out.resident_.end());
        if(out.resident_.size()>36||out.cells()>1024*1024)return {};
        return out;
    }
public:
    bool isLegacy()const noexcept{return legacy_;}
    bool isGuidedBasinLocal()const noexcept{return guidedBasinLocal_;}
    size_t guidedInitialRuns()const noexcept{return guidedInitialRuns_;}
    uint16_t side()const noexcept{return side_;}
    size_t maxRuns()const noexcept{return runs_;}
    size_t cells()const noexcept{return resident_.size()*size_t(side_)*side_;}
    size_t maxRemovals()const noexcept{return owners_.size()*size_t(side_)*side_;}
    const std::vector<Key>& owners()const noexcept{return owners_;}
    const std::vector<Key>& resident()const noexcept{return resident_;}
    bool owns(Key k)const noexcept{return std::binary_search(owners_.begin(),owners_.end(),k);}
    bool accepts(const Config& c)const noexcept{
        return c.valid()&&c.side==side_&&
            (legacy_?uint64_t(c.cellCmNumerator)==10ULL*c.cellCmDenominator:
                c.cellCmNumerator==numerator_&&c.cellCmDenominator==denominator_);
    }
    bool accepts(a1::Origin o)const noexcept{
        if(!o.revision||o.radius<0||o.radius>8)return false;
        if(legacy_&&(o.chunk!=Key{0,0}||o.radius!=2))return false;
        if(guidedBasinLocal_&&(o.chunk!=Key{0,0}||o.radius!=3))return false;
        for(auto k:resident_)
            if(!relativeAxis(k.x,o.chunk.x,0,side_,o.radius)||
               !relativeAxis(k.z,o.chunk.z,0,side_,o.radius))return false;
        return true;
    }
    Limits fieldLimits()const noexcept{
        Limits l;l.chunks=resident_.size();l.editedChunks=owners_.size();l.totalRuns=runs_;return l;
    }
    // No implicit air, spare residents, or silently omitted active owner.
    bool acceptsRoot(const Snapshot& root,uint64_t epoch)const noexcept{
        if(!epoch||!accepts(root.config())||root.chunks().size()!=resident_.size())return false;
        auto it=root.chunks().begin();
        for(auto k:resident_){
            const auto& ch=it->second;
            if(it->first!=k||!ch||ch->side()!=side_||ch->stamp().key!=k||
               ch->stamp().epoch!=epoch||!ch->stamp().revision||(!owns(k)&&root.derivedReady(k)))return false;
            ++it;
        }
        return true;
    }
};
// Local physical cm -> integer address, without converting distant chunk keys
// to floats. Used by host/client support and exact mount-loss validation.
inline std::optional<Address> addressFromLocalCm(const Config& cfg,a1::Origin origin,double x,double z){
    if(!cfg.valid()||!origin.revision||origin.radius<0||!std::isfinite(x)||!std::isfinite(z))return {};
    const long double scale=static_cast<long double>(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    auto axis=[&](double v,int64_t key)->std::optional<std::pair<int64_t,uint16_t>>{
        const auto cell=std::floor(static_cast<long double>(v)/scale);
        if(cell<static_cast<long double>(INT64_MIN)||cell>=static_cast<long double>(INT64_MAX))return {};
        auto parts=split(static_cast<int64_t>(cell),cfg.side);int64_t chunk;
        if(!add(key,parts.first,chunk)||!relativeAxis(chunk,key,parts.second,cfg.side,origin.radius))return {};
        return std::pair<int64_t,uint16_t>{chunk,parts.second};
    };
    auto a=axis(x,origin.chunk.x),c=axis(z,origin.chunk.z);
    if(!a||!c)return {};
    return Address{{a->first,c->first},a->second,c->second};
}
} // namespace pwg::field::a2
