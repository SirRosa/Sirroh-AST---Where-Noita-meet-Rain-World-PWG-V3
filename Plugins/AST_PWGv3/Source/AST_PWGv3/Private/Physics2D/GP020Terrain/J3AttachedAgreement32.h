// CP80: one fixed owner agreement over the existing admission/ready seam.
// No alternate channel, login provider, registry, clock, solver or state
// owner. This is a bounded value contract; actual native caller stays closed.
#pragma once
#include "J3FixedProfile32.h"
#include "JointContentDigest32.h"
#include "J3ClientRosterObservation32.h"
#include <bit>
namespace d32::terrain::j3 {
struct AttachedAgreement {
    uint8_t protocol=AttachedNP;
    uint64_t world=0,fieldEpoch=0,domainEpoch=0,recipient=0,generation=0;
    j::Digest contract{};
    bool valid()const noexcept{
        return protocol==AttachedNP&&world&&fieldEpoch&&domainEpoch&&recipient&&generation&&
            std::any_of(contract.begin(),contract.end(),[](auto b){return b!=0;});
    }
    bool operator==(const AttachedAgreement&)const=default;
};
// Independent client-side initial fixture expectation from the SAME
// canonical preparation, no received physics receipt or native terrain key.
// Only fixed fresh epoch with exactly two authored capsules and 3/2 H.
inline std::optional<AttachedAdmission> deriveInitialAttached(AttachedAdmission authored,
        const j::ContentLease& content,const Roster& roster){
    try{
        if(!content||!content->unboundPreview||!terrain::digest::validateContent(*content)||
           content->id.request.id||content->id.baseTx||content->id.nextTx!=1||content->id.geometryRevision!=1||
           authored.world!=content->id.request.world||authored.fieldEpoch!=content->id.request.fieldEpoch||
           authored.domainEpoch!=content->id.request.domainEpoch||authored.origin!=content->id.origin.revision||
           authored.feature.fieldEpoch!=authored.fieldEpoch||authored.feature.originRevision!=authored.origin||
           authored.binding.anchorFeature!=Key{}||!authored.binding.generation||!authored.semanticFeature||
           authored.group.kind!=topology::Assembly::HybridPendulum||!authored.group.id)return {};
        std::set<uint64_t> keys;uint64_t high=0;
        auto take=[&](Key k){
            if(k.epoch!=authored.domainEpoch||!k.id||k.id>ProjectionKeyMax||!keys.insert(k.id).second)return false;
            high=std::max(high,k.id);return true;};
        if(!roster[0].player||roster[0].player>=roster[1].player)return {};
        for(const auto& r:roster){
            if(!r.generation||r.player>ProjectionIdMax||r.generation>ProjectionIdMax||
               r.capsule.id>ProjectionCapsuleMax||!take(r.capsule)||
               !std::isfinite(r.radius)||!std::isfinite(r.half)||!std::isfinite(r.mass)||
               r.radius<1||r.half-r.radius<1||r.half>1000||r.mass<=0||r.mass>500)return {};
        }
        for(size_t i=0;i<authored.bodies.size();++i)
            if(authored.bodies[i].key!=authored.group.bodies[i]||!take(authored.bodies[i].key))return {};
        for(size_t i=0;i<authored.joints.size();++i)
            if(authored.joints[i].key!=authored.group.joints[i]||!take(authored.joints[i].key))return {};
        // Match JointBoundary::plan owner/chunk and contour order, not
        // raw receipt array ordering or numerical semantic feature ID.
        size_t ordinal=0,matches=0;
        for(const auto& [key,chunk]:content->unboundPreview->chunks()){
            auto contour=content->unboundPreview->derived(key);if(!contour)continue;
            for(const auto& run:contour->runs){
                ++ordinal;if(ordinal>128||high>ProjectionKeyMax-ordinal)return {};
                j::FeatureKey feature{authored.fieldEpoch,key,contour->dependencies,run.a,run.direction,authored.origin};
                if(feature==authored.feature){++matches;authored.binding.anchorFeature={authored.domainEpoch,high+ordinal};}
            }
        }
        if(matches!=1||ordinal!=content->totalRuns)return {};
        authored.fixedContent=content->id.digest;
        return authored;
    }catch(...){return {};}
}
// Exact, explicitly little-endian canonical contract; SHA is equality/
// correlation only, not a proof of authentication or a secret. Hash the
// authored immutable descriptor, not current swing pose or wire snapshot.
inline std::optional<AttachedAgreement> attachedAgreement(const TransferId& channel,
        const AttachedAdmission& a,const Roster& roster,const j::ContentLease& content){
    try{
        auto unbound=a;unbound.binding.anchorFeature={};
        auto local=deriveInitialAttached(unbound,content,roster);
        if(!local||local->binding!=a.binding||(a.fixedContent&&a.fixedContent!=local->fixedContent)||channel.world!=a.world||channel.fieldEpoch!=a.fieldEpoch||
           channel.domainEpoch!=a.domainEpoch||channel.serial||channel.transaction||
           std::none_of(roster.begin(),roster.end(),[&](const auto& r){
               return r.player==channel.player&&r.generation==channel.pawnGeneration;}))return {};
        AttachedAgreement result{AttachedNP,channel.world,channel.fieldEpoch,channel.domainEpoch,channel.player,channel.pawnGeneration,{}};
        f::a2::j1prep::Sha256 hash;
        auto u=[&](uint64_t v,size_t n){for(size_t i=0;i<n;++i)hash.byte(uint8_t(v>>(8*i)));};
        auto fl=[&](float v){if(!std::isfinite(v))throw std::invalid_argument("nonfinite contract");u(std::bit_cast<uint32_t>(v==0.f?0.f:v),4);};
        auto xz=[&](XZ v){fl(v.x);fl(v.z);};
        auto key=[&](Key k){u(k.epoch,8);u(k.id,8);};
        auto fieldKey=[&](pwg::field::Key k){u(uint64_t(k.x),8);u(uint64_t(k.z),8);};
        for(char b:std::string("PWG-J3-ATTACHED-ADMISSION-V1-NPCOMPACT-1-INITIALFIELD-1"))u(uint8_t(b),1);
        u(result.protocol,1);u(a.world,8);u(a.fieldEpoch,8);u(a.domainEpoch,8);u(a.origin,8);
        u(channel.player,8);u(channel.pawnGeneration,8);
        for(auto b:content->id.digest)u(b,1);
        u(a.binding.generation,8);key(a.binding.anchorFeature);u(a.semanticFeature,8);
        u(a.feature.fieldEpoch,8);fieldKey(a.feature.owner);
        for(const auto& s:a.feature.halo){fieldKey(s.key);u(s.epoch,8);u(s.revision,8);}
        u(uint32_t(a.feature.start.x),4);u(uint32_t(a.feature.start.z),4);u(a.feature.direction,1);u(a.feature.originRevision,8);
        xz(a.surface);u(a.group.id,8);u(uint8_t(a.group.kind),1);
        for(auto k:a.group.bodies)key(k);for(auto k:a.group.joints)key(k);
        for(const auto& b:a.bodies){
            key(b.key);u(uint8_t(b.shape),1);xz(b.half);fl(b.mass);fl(b.friction);u(b.lock,1);u(b.noContacts,1);
            // Authored initial pose, never the received moving body state.
            xz(b.pose.p);xz(b.pose.v);fl(b.pose.angle);fl(b.pose.omega);
        }
        for(const auto& q:a.joints){key(q.key);key(q.a);key(q.b);xz(q.localA);xz(q.localB);}
        for(const auto& r:roster){u(r.player,8);u(r.generation,8);key(r.capsule);fl(r.radius);fl(r.half);fl(r.mass);}
        result.contract=hash.finish();return result.valid()?std::optional<AttachedAgreement>(result):std::nullopt;
    }catch(...){return {};}
}
// Used BEFORE constructing FReplica or acknowledging ready. Actual
// native observations are supplied by existing actor/role adapter; never
// accept client-advertised handles. A value ACK grants nothing by itself.
template<class Handle> bool acceptAttachedAgreement(const AttachedAgreement& offered,
        const AttachedAgreement& independent,const Roster& roster,const ClientRosterObservation<Handle>& actual){
    if(!offered.valid()||offered!=independent||!actual.valid(independent.recipient))return false;
    for(size_t i=0;i<roster.size();++i)
        if(actual.members[i].player!=roster[i].player||actual.members[i].generation!=roster[i].generation||
           (actual.members[i].local&&(roster[i].player!=independent.recipient||roster[i].generation!=independent.generation)))return false;
    return true;
}
inline bool exactAttachedReady(const AttachedAgreement& offered,const AttachedAgreement& echo,
                                const TransferId& ownerChannel){
    return offered.valid()&&offered==echo&&offered.world==ownerChannel.world&&
           offered.fieldEpoch==ownerChannel.fieldEpoch&&offered.domainEpoch==ownerChannel.domainEpoch&&
           offered.recipient==ownerChannel.player&&offered.generation==ownerChannel.pawnGeneration&&
           !ownerChannel.serial&&!ownerChannel.transaction;
}
}
