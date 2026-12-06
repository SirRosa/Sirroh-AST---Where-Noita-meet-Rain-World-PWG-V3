#pragma once
#include "ConsumerA1.h"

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
        ActiveSet out;out.legacy_=false;out.side_=config.side;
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
    bool isLegacy()const noexcept{return legacy_;}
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
} // namespace pwg::field::a2
