// Trusted local recovery receipt only. Never arm from the network header.
#pragma once
#include "J3ClientDomain32.h"
#include "WorldField/Persistence/F5Journal.h"
namespace d32::terrain::j3 {
struct RecoveredInitialPin {
    uint64_t first=0,budget=0;
    pwg::j1::Digest root{};
    bool valid()const noexcept {
        return first<uint64_t(INT32_MAX)&&budget&&budget<=uint64_t(INT32_MAX)-first&&
            std::any_of(root.begin(),root.end(),[](auto n){return n!=0;});
    }
    bool authority(const wire::Packet& p)const noexcept {
        return valid()&&p.geometry.transaction>=2&&p.seed.nativeOrigin==int64_t(first);
    }
    bool matches(const j::BoundLease& b,bool snapshot)const {
        if(!valid()||!snapshot||!b||!b->finalRoot||!b->source)return false;
        const auto& id=b->id;
        return id.content.nextTx==2&&id.content.baseTx==1&&id.activationTick>0&&id.activationTick<=budget&&
            b->finalRoot->transaction()==2&&b->finalRoot->tick()==id.activationTick&&
            id.nativeOutputFrame==int64_t(first+id.activationTick-1)&&
            pwg::field::a2::j3wire::rootHash(*b->finalRoot)==root;
    }
};
}
