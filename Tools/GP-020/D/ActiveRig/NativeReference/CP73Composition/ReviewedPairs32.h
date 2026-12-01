// RIG review only. A complete independently reviewed pair matrix, not a
// native measurement or automatic suppression based on overlap/depth.
// Category leases are supplied by the existing D8 authority; no allocation.
#pragma once
#include "RigPlan32.h"
#include <bit>
#include <map>
#include <set>
#include <optional>
#include <vector>

namespace d32::p3 {
enum class PairPolicy : uint8_t {Unknown,Contact,Suppress};
struct ReviewedPair {Key a{},b{};PairPolicy decision=PairPolicy::Unknown;};
struct ReviewedJoint {Key a{},b{};bool collideConnected=false;};
struct ExternalSolid {Key key{};b2Filter current{};};
struct CompiledBodyFilter {Key key{};b2Filter filter{};};
using PairKey=std::pair<uint64_t,uint64_t>;
inline bool maskContact(const b2Filter& a,const b2Filter& b){
    // This compiler supports only neutral groupIndex. Actual native joint
    // suppression and other runtime guards remain separate.
    return a.groupIndex==0&&b.groupIndex==0&&
           (a.categoryBits&b.maskBits)!=0&&(b.categoryBits&a.maskBits)!=0;
}
inline std::optional<std::vector<CompiledBodyFilter>> compileReviewedPairs(
    std::vector<Key> bodies,const std::vector<ReviewedPair>& pairs,
    const std::vector<ReviewedJoint>& joints,const std::vector<ExternalSolid>& solids,
    uint64_t exclusiveCategoryLease){
    const size_t n=bodies.size();
    if(n<2||n>23||pairs.size()!=n*(n-1)/2||joints.size()!=n-1||
       solids.empty()||solids.size()>2048||size_t(std::popcount(exclusiveCategoryLease))!=n)return {};
    const uint64_t epoch=bodies[0].epoch;
    std::sort(bodies.begin(),bodies.end(),[](auto a,auto b){return a.id<b.id;});
    std::map<uint64_t,size_t> by;
    for(size_t i=0;i<n;++i)if(!epoch||!bodies[i].id||bodies[i].epoch!=epoch||!by.emplace(bodies[i].id,i).second)return {};
    auto pairKey=[&](Key a,Key b)->std::optional<PairKey>{
        if(a==b||a.epoch!=epoch||b.epoch!=epoch||!by.contains(a.id)||!by.contains(b.id))return {};
        return PairKey{std::min(a.id,b.id),std::max(a.id,b.id)};
    };
    std::map<PairKey,PairPolicy> reviewed;
    for(auto& row:pairs){auto k=pairKey(row.a,row.b);
        if(!k||(row.decision!=PairPolicy::Contact&&row.decision!=PairPolicy::Suppress)||!reviewed.emplace(*k,row.decision).second)return {};}
    // Joint collision suppression can override masks. Require exact tree
    // and reject any explicit Contact decision incompatible with a joint.
    std::vector<size_t> parent(n);for(size_t i=0;i<n;++i)parent[i]=i;
    auto root=[&](size_t k){while(parent[k]!=k)k=parent[k];return k;};
    for(auto& row:joints){auto k=pairKey(row.a,row.b);if(!k||(!row.collideConnected&&reviewed.at(*k)==PairPolicy::Contact))return {};
        auto a=root(by.at(k->first)),b=root(by.at(k->second));if(a==b)return {};parent[b]=a;}
    uint64_t external=0;
    std::set<uint64_t> foreign;
    for(auto& s:solids){
        // Only fully inventoried, intended solid external colliders here;
        // unsupported sensors/groups/noncontact shapes cannot be assumed
        // solid or relabeled. Preserve their original filters unchanged.
        if(!s.key.id||s.key.epoch!=epoch||by.contains(s.key.id)||!foreign.insert(s.key.id).second||
           !s.current.categoryBits||(s.current.categoryBits&exclusiveCategoryLease)||
           s.current.groupIndex!=0||(s.current.maskBits&exclusiveCategoryLease)!=exclusiveCategoryLease)return {};
        external|=s.current.categoryBits;
    }
    std::vector<CompiledBodyFilter> out;
    uint64_t left=exclusiveCategoryLease;
    for(auto k:bodies){uint64_t bit=left&(~left+uint64_t(1));left&=~bit;
        b2Filter f=b2DefaultFilter();f.categoryBits=bit;f.maskBits=external;f.groupIndex=0;
        out.push_back({k,f});}
    for(auto& [key,policy]:reviewed)if(policy==PairPolicy::Contact){
        auto& a=out[by.at(key.first)].filter;auto& b=out[by.at(key.second)].filter;
        a.maskBits|=b.categoryBits;b.maskBits|=a.categoryBits;}
    for(auto& [key,policy]:reviewed)if(maskContact(out[by.at(key.first)].filter,out[by.at(key.second)].filter)!=(policy==PairPolicy::Contact))return {};
    for(auto& a:out)for(auto& b:solids)if(!maskContact(a.filter,b.current))return {};
    return out;
}
}
