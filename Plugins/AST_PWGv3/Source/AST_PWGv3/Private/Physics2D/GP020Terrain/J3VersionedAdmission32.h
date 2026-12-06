// DEC-015 proposal: an explicitly incompatible opt-in session reconnect
// envelope. This is a private portable adapter contract, NOT UE NetSerialize,
// a new physics codec, production protocol or authentication implementation.
// v3 is immutable. No fallback from v4 to v3 after selection.
#pragma once
#include "J3AdmissionProjection32.h"
#include "J3CutoverReceipt32.h"
namespace d32::terrain::j3 {
inline constexpr uint32_t RejoinMagic=0x34574350u;
inline constexpr uint8_t RejoinVersion=4;
struct RejoinProfile{
    uint32_t magic=0;
    uint8_t version=0;
    bool operator==(const RejoinProfile&)const=default;
    bool supported()const noexcept{return magic==RejoinMagic&&version==RejoinVersion;}
};
inline constexpr RejoinProfile SessionRejoinProfile{RejoinMagic,RejoinVersion};
// local is selected by reviewed server/client configuration; peer is a
// capability advertisement, never proof of identity or permission to login.
inline bool compatibleRejoin(RejoinProfile local,RejoinProfile peer)noexcept{
    return local.supported()&&peer==local;
}
struct RejoinWorld {
    int32_t world=0,fieldEpoch=0,domainEpoch=0;
    bool valid()const noexcept{return world>0&&fieldEpoch>0&&domainEpoch>0;}
    bool operator==(const RejoinWorld&)const=default;
};
struct RejoinAdmission {
    RejoinProfile profile;
    RejoinWorld world;
    AdmissionProjection member;
    bool valid()const noexcept{
        return profile.supported()&&world.valid()&&member.valid()&&world.domainEpoch==member.domainEpoch;
    }
    bool operator==(const RejoinAdmission&)const=default;
};
inline std::optional<RejoinAdmission> projectRejoin(RejoinProfile selected,const j::BoundLease& bound,
                                                    const AdmissionProjection& member){
    if(!selected.supported()||!bound||!member.valid())return {};
    const auto& id=bound->id.content.request;
    if(!id.world||id.world>ProjectionIdMax||!id.fieldEpoch||id.fieldEpoch>ProjectionIdMax||
       id.domainEpoch!=uint64_t(member.domainEpoch))return {};
    RejoinAdmission result{selected,{int32_t(id.world),int32_t(id.fieldEpoch),int32_t(id.domainEpoch)},member};
    return result.valid()?std::optional<RejoinAdmission>(result):std::nullopt;
}
// Pin one independently observed world/session descriptor and local actor
// incarnation BEFORE allocating a client replica or accepting transfer data.
// The actual actor witness and world descriptor come from independent
// replicated owner state, NOT the admission packet or its physics receipt.
template<class Handle> class RejoinAdmissionGate final{
    using Witness=ClientAdmissionWitness<Handle>;
    const RejoinAdmission admission_;
    const Witness pins_;
    explicit RejoinAdmissionGate(RejoinAdmission a,Witness actual):admission_(a),pins_(std::move(actual)){}
public:
    static std::optional<RejoinAdmissionGate> accept(RejoinProfile local,RejoinProfile peer,
            const RejoinAdmission& advertised,const RejoinWorld& actualWorld,const Witness& actual){
        if(!compatibleRejoin(local,peer)||advertised.profile!=peer||!advertised.valid()||
           advertised.world!=actualWorld||advertised.member.remoteStage!=ActorAdmissionStage::Dormant||
           !actual.matches(advertised.member))return {};
        return RejoinAdmissionGate(advertised,actual);
    }
    const RejoinAdmission& admission()const noexcept{return admission_;}
    bool observed(const RejoinWorld& actualWorld,const Witness& actual)const noexcept{
        return actualWorld==admission_.world&&pins_.sameActors(actual)&&actual.matches(admission_.member);
    }
    bool channel(const TransferId& id)const noexcept{
        return id.valid()&&id.world==uint64_t(admission_.world.world)&&id.fieldEpoch==uint64_t(admission_.world.fieldEpoch)&&
            id.domainEpoch==uint64_t(admission_.world.domainEpoch)&&id.player==uint64_t(admission_.member.remote.player)&&
            id.pawnGeneration==uint64_t(admission_.member.remote.generation)&&id.serial<=ProjectionKeyMax&&
            id.transaction<=ProjectionKeyMax;
    }
    // Before FieldAssembler allocation and before CutoverReceipt retains
    // bytes: check negotiated profile, actual observation, exact owner
    // announced serial/transaction, bounded part/digest/receipt lengths.
    bool part(RejoinProfile incoming,const TransferId& expected,const PartHeader& h,size_t bytes,size_t receipt,
              const RejoinWorld& actualWorld,const Witness& actual)const noexcept{
        return incoming==admission_.profile&&observed(actualWorld,actual)&&channel(expected)&&h.id==expected&&
            partValid(h,bytes)&&(h.index?receipt==0:(receipt>=wire::HeaderBytes&&receipt<=CutoverReceiptMax));
    }
    // Uses existing receipt codec and independent actual roster. No second
    // solver, new geometry digest or trust derived from packet contents.
    bool receipt(const TransferId& expected,const wire::Packet& packet,const Roster& actualRoster,
                 const AttachedAdmission* attached=nullptr)const{
        if(!channel(expected)||packet.geometry.world!=expected.world||packet.geometry.fieldEpoch!=expected.fieldEpoch||
           packet.geometry.transaction!=expected.transaction||packet.seed.epoch!=expected.domainEpoch||
           !npSeedFits(packet.seed,1)||
           !(attached?attached->descriptor(packet,actualRoster,expected.player):
                      matchesRoster(packet.seed,actualRoster,expected.player)))return false;
        for(const auto& member:{admission_.member.host,admission_.member.remote}){
            const auto found=std::find_if(actualRoster.begin(),actualRoster.end(),[&](const auto& m){
                auto projected=projectMember({m.player,m.generation,m.capsule});
                return projected&&*projected==member&&m.capsule.epoch==expected.domainEpoch;
            });
            if(found==actualRoster.end())return false;
        }
        return true;
    }
    // No implicit new world/field or generation at activation. The existing
    // ClientJoinReplica still requires display and fresh postactivation NP.
    // Pure preflight only. ClientJoinReplica remains the sole activation
    // state owner and must additionally establish presentation/NP conditions.
    // Once activation succeeds the initial dormant transfer gate is discarded.
    bool permitsActivation(const RejoinAdmission& next,const RejoinWorld& actualWorld,const Witness& actual)const noexcept{
        return next.profile==admission_.profile&&next.world==admission_.world&&actualWorld==admission_.world&&
           next.valid()&&pins_.acceptsActivation(admission_.member,next.member,actual);
    }
};
}
