// GP050 M1: independently selected product compatibility, not identity/auth,
// not a new field codec, NP envelope, transaction owner or JoinOwner.
#pragma once
#include "J3FixedProfile32.h"
#include "WorldField/J3FieldWireA.h"
#include "WorldField/GP050/RequestKey.h"
#include <array>
#include <span>

namespace d32::terrain::j3::gp050profile {
namespace F=pwg::field::a2::j3wire;
inline constexpr uint32_t Magic=0x30355047u; // GP50, LE
inline constexpr uint16_t Version=1, IntentSchema=1, ProductF5=2;
inline constexpr size_t Bytes=4+2+2+2+2+4+1+1+32+32;
using Offer=std::array<uint8_t,Bytes>;
enum class Result:uint8_t { Accepted, LocalUnsupported, Malformed, Profile, Intent, Durable, Field, Schema, Action, Policy, Identity, Closure };

inline pwg::j1::Digest closureHash(const pwg::field::a2::ActiveSet& active)noexcept {
    pwg::field::a2::j1prep::Sha256 h;
    h.ascii("PWG-GP050-M1-ACTIVE-V1");
    h.u16(active.side());h.u64(active.maxRuns());
    h.u64(active.owners().size());
    for(const auto& k:active.owners()){h.u64(uint64_t(k.x));h.u64(uint64_t(k.z));}
    h.u64(active.resident().size());
    for(const auto& k:active.resident()){h.u64(uint64_t(k.x));h.u64(uint64_t(k.z));}
    return h.finish();
}

// Caller chooses actual trusted server or independently configured local
// product mode first. No offer or incoming material IDs choose that mode.
// Pass actual f5::format(identity), not a value read from the peer.
inline std::optional<Offer> make(const F::Identity& id,uint8_t np,uint16_t durableVersion)noexcept {
    if(!id.generalizedMaterials||!id.valid()||id.active.isLegacy()||
       durableVersion!=ProductF5||F::version(id.active)!=2||
       (np!=TraversalScaledNP&&np!=TraversalOwnersScaledNP&&np!=TraversalStepsScaledNP))return {};
    Offer out{};size_t at=0;
    auto put=[&](uint64_t v,size_t n){while(n--){out[at++]=uint8_t(v);v>>=8;}};
    put(Magic,4);put(Version,2);put(IntentSchema,2);put(durableVersion,2);
    put(F::version(id.active),2);put(id.config.schema,4);put(np,1);put(1,1);
    for(auto b:F::identityHash(id.config,*id.registry))put(b,1);
    for(auto b:closureHash(id.active))put(b,1);
    return out;
}

// Fixed, explicitly versioned framing. Never infer mode/version by length;
// no heap allocation, decompression or mutation on invalid offer. The local
// offer is reconstructed from the independent config/registry and policy,
// not accepted from the peer. Existing session/roster/channel checks still
// run, and acceptance here is NOT a gameplay grant or Ready ACK.
inline Result match(const F::Identity& local,uint8_t selectedNP,uint16_t localF5,
                    std::span<const uint8_t> peer)noexcept {
    const auto expected=make(local,selectedNP,localF5);
    if(!expected)return Result::LocalUnsupported;
    if(peer.size()!=Bytes)return Result::Malformed;
    auto same=[&](size_t off,size_t count){
        return std::equal(peer.begin()+off,peer.begin()+off+count,expected->begin()+off);
    };
    if(!same(0,4))return Result::Malformed;
    if(!same(4,2))return Result::Profile;
    if(!same(6,2))return Result::Intent;
    if(!same(8,2))return Result::Durable;
    if(!same(10,2))return Result::Field;
    if(!same(12,4))return Result::Schema;
    if(!same(16,1))return Result::Action;
    if(!same(17,1))return Result::Policy;
    if(!same(18,32))return Result::Identity;
    if(!same(50,32))return Result::Closure;
    return Result::Accepted;
}
static_assert(Bytes==82);
static_assert(pwg::gp050::ExactIdentity::MaxBytes==80);
}
