#pragma once
#include "NativeMovingTraversal32.h"
namespace pwg::field::traversal32 {
// Immutable native spawn-owner record. The key is minted by the existing
// domain, not the query. A shape change must get a new revision. Capability
// must be explicitly supplied by the existing owner; solidity is not permission.
using NativeObjectOwnerRecord=d::topology::NativeObjectOwnerRecord;
inline std::optional<std::vector<MovingTargetBinding>> nativeObjectInventory(
        const d::topology::Seed& seed,const std::vector<NativeObjectOwnerRecord>& owner){
    using Shape=d::topology::Shape;
    if(!d::topology::valid(seed)||owner.size()>64||!seed.groups.empty()||!seed.joints.empty())return {};
    // If the authority receipt has owner metadata, it must agree exactly with the owner ledger.
    if(!seed.objectOwners.empty()&&seed.objectOwners!=owner)return {};
    std::vector<MovingTargetBinding> out;
    for(const auto& record:owner){
        if(!record.key.id||record.key.epoch!=seed.epoch||!record.shapeRevision||
           (record.shape!=Shape::Box&&record.shape!=Shape::StaticBox&&record.shape!=Shape::Circle)||
           !std::isfinite(record.half.x)||!std::isfinite(record.half.z)||record.half.x<=0||record.half.z<=0||
           std::count_if(owner.begin(),owner.end(),[&](const auto& other){return record.key==other.key;})!=1)return {};
        const auto body=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& o){return o.key==record.key;});
        if(body==seed.bodies.end()||body->shape!=record.shape||body->half.x!=record.half.x||
           body->half.z!=record.half.z||body->noContacts)return {};
        if(!record.ledgeCapabilities)continue;
        if(record.shape==Shape::Circle||2.*record.half.x<1.||out.size()>=256)return {};
        // Only the exact authored rectangle top surface is exposed here.
        // Query/chooser and relative sweep still decide whether an action is feasible.
        const double x=record.half.x,z=record.half.z;
        out.push_back({{T::Source::Body,record.key.id,record.key.epoch,1,record.shapeRevision,0},
            record.key,record.shape,record.half,{-x,z},{x,z},{0,1},record.ledgeCapabilities});
    }
    for(const auto& body:seed.bodies){
        const auto member=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& m){return m.capsule==body.key&&!m.rig;});
        if(member!=seed.members.end()){
            if(body.shape!=Shape::Capsule||body.noContacts||
               std::any_of(owner.begin(),owner.end(),[&](const auto& r){return r.key==body.key;}))return {};
        }else if(std::none_of(owner.begin(),owner.end(),[&](const auto& r){return r.key==body.key;}))return {};
    }
    return out;
}
}
