// Typed owner callback contract; NOT serialized, not an authenticator.
 // It is independent of every PREPARED part and of the eventual pair seed.
#pragma once
#include "J3PreparedField32.h"
#include "J3ClientDomain32.h"
#include "PWGv3J3Transport.h"
namespace PWGv3J3UE {
struct FPreparedClientContract {
    FPWGv3J3Admission Actors; // observed actor descriptors, NOT solver members
    d32::terrain::j3::PreparedFieldPin Field;
    d32::terrain::j3::AttachedAdmission Original;
    bool Valid()const{
        const auto& I=Field.id;const auto& A=Actors;const auto& C=Field.activation.content;
        if(!A.Valid()||!Field.valid()||I.world!=uint64_t(A.World)||
           I.fieldEpoch!=uint64_t(A.Epoch)||I.domainEpoch!=uint64_t(A.Epoch)||
           I.player!=uint64_t(A.Recipient)||A.Recipient!=A.Second.Player||
           I.pawnGeneration!=uint64_t(A.Second.Generation)||Field.capsule!=uint64_t(A.Second.Capsule)||
           A.First.Capsule>=A.Second.Capsule||Field.revision>uint64_t(MAX_int32)||
           Field.capsule>uint64_t(MAX_int32)||I.serial>uint64_t(MAX_int64)||
           !Original.fixedContent||*Original.fixedContent!=C.digest||
           Original.world!=I.world||Original.fieldEpoch!=I.fieldEpoch||Original.domainEpoch!=I.domainEpoch||
           Original.origin!=C.origin.revision||Original.feature.fieldEpoch!=I.fieldEpoch||
           Original.feature.originRevision!=Original.origin||!Original.semanticFeature||
           !Original.binding.generation||!Original.binding.anchorFeature.id||
           Original.binding.anchorFeature.epoch!=I.domainEpoch||Original.binding.anchorFeature.id>=Field.capsule||
           Original.group.kind!=d32::topology::Assembly::HybridPendulum||
           Original.group.bodies.size()!=Original.bodies.size()||Original.group.joints.size()!=Original.joints.size())return false;
        for(size_t n=0;n<Original.bodies.size();++n){
            auto K=Original.group.bodies[n];
            if(!K.id||K.epoch!=I.domainEpoch||K.id>=Field.capsule||K.id==uint64_t(A.First.Capsule)||
               Original.bodies[n].key!=K)return false;
        }
        for(size_t n=0;n<Original.joints.size();++n){
            auto K=Original.group.joints[n];
            if(!K.id||K.epoch!=I.domainEpoch||K.id>=Field.capsule||K.id==uint64_t(A.First.Capsule)||
               Original.joints[n].key!=K)return false;
        }
        return true;
    }
};
// Explicit fixed-size canonical value encoding on the already owned
// reliable J3 controller channel. Reuse the existing primitive codec;
// no native handles, arbitrary container counts or fabricated Seed.
inline std::optional<d32::wire::Bytes> EncodePreparedContract(const FPreparedClientContract& V){
    if(!V.Valid())return {};
    d32::wire::Writer w(FPWGv3J3PreparedContractOffer::MaxContract);
    const auto& A=V.Actors;const auto& P=V.Field;const auto& I=P.id;
    const auto& T=P.activation;const auto& C=T.content;const auto& O=V.Original;
    auto i32=[&](int32 x){w.u(std::bit_cast<uint32_t>(x),4);};
    auto fk=[&](pwg::field::Key k){w.u(std::bit_cast<uint64_t>(k.x),8);w.u(std::bit_cast<uint64_t>(k.z),8);};
    auto member=[&](const FPWGv3J3Member& M){i32(M.Player);i32(M.Generation);w.u(uint64_t(M.Capsule),8);w.f(M.Radius);w.f(M.Half);w.f(M.Mass);};
    w.u(0x3150434au,4);w.u(1,1);
    i32(A.World);i32(A.Epoch);i32(A.Recipient);i32(A.Seed);i32(A.Bottom);i32(A.Thickness);i32(A.Half);
    member(A.First);member(A.Second);
    for(auto X:{I.world,I.fieldEpoch,I.domainEpoch,I.player,I.pawnGeneration,I.serial,I.transaction,P.capsule,P.revision})w.u(X,8);
    for(auto X:{C.request.world,C.request.fieldEpoch,C.request.domainEpoch,C.request.id,C.baseTx,C.nextTx,C.job,C.geometryRevision})w.u(X,8);
    fk(C.origin.chunk);w.u(C.origin.revision,8);i32(C.origin.radius);for(auto X:C.digest)w.u(X,1);
    w.u(T.completedDomainTick,8);w.u(T.activationTick,8);w.u(std::bit_cast<uint64_t>(T.nativeOutputFrame),8);
    for(auto X:{O.world,O.fieldEpoch,O.domainEpoch,O.origin,O.binding.generation,O.semanticFeature})w.u(X,8);
    w.key(O.binding.anchorFeature);w.u(O.feature.fieldEpoch,8);fk(O.feature.owner);
    for(const auto& S:O.feature.halo){fk(S.key);w.u(S.epoch,8);w.u(S.revision,8);}
    i32(O.feature.start.x);i32(O.feature.start.z);w.u(O.feature.direction,1);w.u(O.feature.originRevision,8);
    w.xz(O.surface);w.u(O.group.id,8);w.u(uint8_t(O.group.kind),1);
    for(auto K:O.group.bodies)w.key(K);for(auto K:O.group.joints)w.key(K);
    for(const auto& B:O.bodies){w.key(B.key);w.u(uint8_t(B.shape),1);w.xz(B.half);w.f(B.mass);w.f(B.friction);w.flag(B.lock);w.flag(B.noContacts);w.pose(B.pose);}
    for(const auto& J:O.joints){w.key(J.key);w.key(J.a);w.key(J.b);w.xz(J.localA);w.xz(J.localB);}
    for(auto X:*O.fixedContent)w.u(X,1);
    if(w.b.size()>FPWGv3J3PreparedContractOffer::MaxContract)return {};
    return std::move(w.b);
}
inline std::optional<FPreparedClientContract> DecodePreparedContract(std::span<const uint8_t> Bytes){
    using namespace d32;
    if(Bytes.empty()||Bytes.size()>FPWGv3J3PreparedContractOffer::MaxContract)return {};
    wire::Reader r(Bytes);if(r.u(4)!=0x3150434au||r.u(1)!=1)return {};
    auto i32=[&](){return std::bit_cast<int32>(uint32_t(r.u(4)));};
    auto fk=[&](){return pwg::field::Key{std::bit_cast<int64_t>(r.u(8)),std::bit_cast<int64_t>(r.u(8))};};
    auto member=[&](FPWGv3J3Member& M){
        M.Player=i32();M.Generation=i32();M.Capsule=std::bit_cast<int64_t>(r.u(8));M.Radius=r.f();M.Half=r.f();M.Mass=r.f();
    };
    FPreparedClientContract V;auto& A=V.Actors;auto& P=V.Field;auto& I=P.id;
    auto& T=P.activation;auto& C=T.content;auto& O=V.Original;
    A.World=i32();A.Epoch=i32();A.Recipient=i32();A.Seed=i32();A.Bottom=i32();A.Thickness=i32();A.Half=i32();
    member(A.First);member(A.Second);
    I.world=r.u(8);I.fieldEpoch=r.u(8);I.domainEpoch=r.u(8);I.player=r.u(8);I.pawnGeneration=r.u(8);I.serial=r.u(8);I.transaction=r.u(8);P.capsule=r.u(8);P.revision=r.u(8);
    C.request={r.u(8),r.u(8),r.u(8),r.u(8)};C.baseTx=r.u(8);C.nextTx=r.u(8);C.job=r.u(8);C.geometryRevision=r.u(8);
    C.origin.chunk=fk();C.origin.revision=r.u(8);C.origin.radius=i32();for(auto& X:C.digest)X=uint8_t(r.u(1));
    T.completedDomainTick=r.u(8);T.activationTick=r.u(8);T.nativeOutputFrame=std::bit_cast<int64_t>(r.u(8));
    O.world=r.u(8);O.fieldEpoch=r.u(8);O.domainEpoch=r.u(8);O.origin=r.u(8);O.binding.generation=r.u(8);O.semanticFeature=r.u(8);
    O.binding.anchorFeature=r.key();O.feature.fieldEpoch=r.u(8);O.feature.owner=fk();
    for(auto& S:O.feature.halo){S.key=fk();S.epoch=r.u(8);S.revision=r.u(8);}
    O.feature.start={i32(),i32()};O.feature.direction=uint8_t(r.u(1));O.feature.originRevision=r.u(8);
    O.surface=r.xz();O.group.id=r.u(8);O.group.kind=topology::Assembly(r.u(1));
    for(auto& K:O.group.bodies)K=r.key();for(auto& K:O.group.joints)K=r.key();
    for(auto& B:O.bodies){B.key=r.key();B.shape=topology::Shape(r.u(1));B.half=r.xz();B.mass=r.f();B.friction=r.f();B.lock=r.flag();B.noContacts=r.flag();B.pose=r.pose();}
    for(auto& J:O.joints){J.key=r.key();J.a=r.key();J.b=r.key();J.localA=r.xz();J.localB=r.xz();}
    O.fixedContent.emplace();for(auto& X:*O.fixedContent)X=uint8_t(r.u(1));
    if(!r.done()||!V.Valid()||C.request.id||C.geometryRevision!=1||!C.job||
       T.nativeOutputFrame<0||T.nativeOutputFrame>MAX_int32||C.origin.radius<0||C.origin.radius>8||
       O.feature.direction>3||!O.group.id||!topology::bounded(O.surface))return {};
    // All five retained assembly keys and the anchor must be distinct and
    // disjoint from both actor capsules; no client-supplied topology.
    std::set<uint64_t> Keys{uint64_t(A.First.Capsule),uint64_t(A.Second.Capsule)};
    if(!Keys.insert(O.binding.anchorFeature.id).second)return {};
    for(const auto& B:O.bodies){
        if(!Keys.insert(B.key.id).second||!topology::bounded(B.half)||B.half.x<=0||B.half.z<=0||
           !topology::bounded(B.pose.p)||!topology::bounded(B.pose.v)||B.mass<0||B.friction<0||B.friction>2||
           (B.shape!=topology::Shape::StaticBox&&B.shape!=topology::Shape::Box&&B.shape!=topology::Shape::Circle))return {};
    }
    for(const auto& J:O.joints){
        if(!Keys.insert(J.key.id).second||J.a==J.b||
           std::find(O.group.bodies.begin(),O.group.bodies.end(),J.a)==O.group.bodies.end()||
           std::find(O.group.bodies.begin(),O.group.bodies.end(),J.b)==O.group.bodies.end()||
           !topology::bounded(J.localA)||!topology::bounded(J.localB))return {};
    }
    return V;
}
}
