#pragma once
#include "WorldField/J3FieldWireA.h"
#include <limits>

// R1 candidate canonical representation for the existing F5 ledger, not
// a second running ledger. Integration must explicitly select F5 v2.
namespace pwg::field::a2::f5v2 {
namespace W=j3wire;
inline constexpr uint16_t Version=2;
inline constexpr size_t MaxMaterials=256; // proposed bounded negotiated ceiling
struct Total {
    MaterialId id=0;
    uint64_t removed=0;
    bool operator==(const Total&)const=default;
};
using Ledger=std::vector<Total>;
inline bool valid(const Ledger& ledger,const Registry& reg)noexcept {
    if(ledger.size()>MaxMaterials)return false;
    MaterialId prev=0;
    for(const auto& item:ledger){
        auto* m=reg.find(item.id);
        if(!item.id||item.id<=prev||!item.removed||!m||!m->solid)return false;
        prev=item.id;
    }
    return true;
}
// Atomic checked accumulation of the canonical J1 sink. Never alter prior
// on overflow, unknown material, or duplicate/noncanonical sink.
inline std::optional<Ledger> add(const Ledger& prior,std::span<const j1::SinkCount> sink,const Registry& reg){
    if(!valid(prior,reg)||sink.size()>MaxMaterials)return {};
    Ledger delta;
    delta.reserve(sink.size());
    for(const auto& item:sink)delta.push_back({item.id,item.removed});
    if(!valid(delta,reg))return {};
    Ledger result=prior;
    for(const auto& item:delta){
        auto at=std::lower_bound(result.begin(),result.end(),item.id,
            [](const Total& a,MaterialId id){return a.id<id;});
        if(at!=result.end()&&at->id==item.id){
            if(item.removed>std::numeric_limits<uint64_t>::max()-at->removed)return {};
            at->removed+=item.removed;
        }else{
            if(result.size()==MaxMaterials)return {};
            result.insert(at,item);
        }
    }
    return result;
}
// Outer marker/envelope supplies version explicitly; no selection by length.
// Canonical body: count:u16, count*(MaterialId:u16, removed:u64), LE.
inline std::optional<std::vector<uint8_t>> encode(uint16_t version,const Ledger& ledger,const Registry& reg){
    if(version!=Version||!valid(ledger,reg))return {};
    W::Writer w;w.u(ledger.size(),2);
    for(const auto& item:ledger){w.u(item.id,2);w.u(item.removed,8);}
    return std::move(w.bytes);
}
inline std::optional<Ledger> decode(uint16_t version,std::span<const uint8_t> bytes,const Registry& reg){
    if(version!=Version||bytes.size()<2||bytes.size()>2+10*MaxMaterials)return {};
    W::Reader r{bytes};auto count=r.u(2);
    if(!r.ok||count>MaxMaterials||bytes.size()!=2+10*count)return {};
    Ledger ledger;ledger.reserve(size_t(count));
    for(uint64_t n=0;n<count;++n){
        auto id=r.u(2);auto removed=r.u(8);
        if(!r.ok)return {};
        ledger.push_back({MaterialId(id),removed});
    }
    if(!r.ok||r.pos!=bytes.size()||!valid(ledger,reg))return {};
    return ledger;
}
}
