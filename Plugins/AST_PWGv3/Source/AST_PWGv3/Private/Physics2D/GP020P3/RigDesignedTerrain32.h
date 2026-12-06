// SP-only authored terrain partition. No new contact rule for old pairs.
// This is a pure plan over exact native filter readback and verified keys.
#pragma once
#include "RigPolicy32.h"
namespace d32::p3 {
struct DesignedTerrainRoute {
    struct Row {Key key{};b2Filter before{},after{};};
    std::vector<Row> rows;
    b2Filter rig{};
    bool recoded=false;
};
inline bool designedFilterEqual(b2Filter a,b2Filter b){
    return a.categoryBits==b.categoryBits&&a.maskBits==b.maskBits&&a.groupIndex==b.groupIndex;
}
inline std::optional<DesignedTerrainRoute> designTerrainRoute(
    const RigD32PolicySnapshot& source,const std::vector<Key>& terrain){
    if(terrain.empty()||source.bodies.empty()||source.bodies.size()>256)return {};
    const auto contains=[&](Key k){return std::find(terrain.begin(),terrain.end(),k)!=terrain.end();};
    for(auto k:terrain)if(k==source.capsule||std::count(terrain.begin(),terrain.end(),k)!=1||
        std::count_if(source.bodies.begin(),source.bodies.end(),[&](const auto& b){return b.key==k;})!=1)return {};
    if(std::count_if(source.bodies.begin(),source.bodies.end(),[&](const auto& b){return b.key==source.capsule;})!=1)return {};
    uint64_t used=0;DesignedTerrainRoute base;
    for(const auto& b:source.bodies){
        if(b.key.id==0||b.key.epoch!=source.capsule.epoch||!b.filter.categoryBits||
           std::count_if(source.bodies.begin(),source.bodies.end(),[&](const auto& v){return v.key==b.key;})!=1)return {};
        if(contains(b.key)&&(!b.enabled||b.sensor||b.type!=b2_staticBody))return {};
        used|=b.filter.categoryBits;base.rows.push_back({b.key,b.filter,b.filter});
    }
    // Preserve the original mutual masks AND nonzero group precedence.
    // Including the capsule ensures recovery doesn't inherit a new policy.
    auto unchanged=[&](const DesignedTerrainRoute& r){
        for(size_t i=0;i<r.rows.size();++i)for(size_t j=i+1;j<r.rows.size();++j)
            if(nativeMasksPermit(r.rows[i].before,r.rows[j].before)!=nativeMasksPermit(r.rows[i].after,r.rows[j].after))return false;
        return true;
    };
    auto finish=[&](DesignedTerrainRoute r,uint64_t occupied)->std::optional<DesignedTerrainRoute>{
        uint64_t mask=0;for(const auto& b:r.rows)if(contains(b.key))mask|=b.after.categoryBits;
        if(!mask||!unchanged(r))return {};
        for(int i=0;i<64;++i){
            const auto bit=uint64_t(1)<<i;if(occupied&bit)continue;
            b2Filter f{};f.categoryBits=bit;f.maskBits=mask;
            bool ok=!nativeMasksPermit(f,f);
            for(const auto& b:r.rows)if(b.key!=source.capsule&&nativeMasksPermit(f,b.after)!=contains(b.key))ok=false;
            if(ok){r.rig=f;return r;}
        }
        return {};
    };
    if(auto direct=finish(base,used))return direct;
    // Only the verified static terrain keys may change category. Neither
    // old masks/groups nor dynamic/capsule filters are ever modified.
    // If any previous pair changes truth value, reject before native mutation.
    for(int i=0;i<64;++i){
        const auto bit=uint64_t(1)<<i;if(used&bit)continue;
        auto candidate=base;candidate.recoded=true;
        for(auto& row:candidate.rows)if(contains(row.key))row.after.categoryBits=bit;
        if(auto r=finish(std::move(candidate),used|bit))return r;
    }
    return {};
}
} // namespace d32::p3
