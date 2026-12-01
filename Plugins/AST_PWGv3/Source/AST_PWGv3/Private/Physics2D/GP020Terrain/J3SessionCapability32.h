// DEC-015 isolated ephemeral pilot. Server-side capability LIFECYCLE seam.
// The adapter must generate an actual high-entropy secret and verify it on
// the exact new native connection via a reviewed protected transport.
// No token generation, credential parser, network delivery, UE login or
// production authentication implemented here. VerifierRef is an opaque
// nonsecret server-only reference to a cryptographically verified record;
// it is NOT a bearer token. No client can create TrustedClaim directly.
#pragma once
#include "J3NativeJoinOwner32.h"
#include "J3VersionedAdmission32.h"
#include <array>
namespace d32::terrain::j3 {
struct SessionScope{
    uint64_t sessionHi=0,sessionLo=0,domainEpoch=0;
    bool valid()const noexcept{return (sessionHi||sessionLo)&&domainEpoch;}
    bool operator==(const SessionScope&)const=default;
};
using VerifierRef=std::array<uint8_t,32>;
inline bool validVerifier(const VerifierRef& ref)noexcept{
    return std::any_of(ref.begin(),ref.end(),[](uint8_t b){return b!=0;});
}
template<class Handle> struct TrustedSessionClaim{
    SessionScope scope;
    VerifierRef verifier{};
    Handle exactChannel;
    // Actual trusted adapter sequence in the SAME epoch as bootstrap.
    uint64_t proofSequence=0;
    RejoinProfile negotiatedProfile{}; // actual channel negotiation, not a proof itself
};
template<class Handle> class SessionReconnectCapability final{
    using Clock=std::chrono::steady_clock;
    using Owner=NativeJoinOwner<Handle>;
    using Objects=NativeObjects<Handle>;
    struct Issued{
        VerifierRef verifier;
        PeerConnection issuer;
        Handle issuedChannel;
        Clock::time_point at;
    };
    Owner& owner_;
    const SessionScope scope_;
    const RejoinProfile profile_;
    const std::chrono::seconds lifetime_;
    const size_t capacity_;
    std::vector<VerifierRef> retired_; // all issued refs, including current; no evictions
    std::optional<Issued> current_;
    std::optional<PeerPrincipal> principal_;
    uint64_t logicalPlayer_=0,claimHigh_=0;
    bool closed_=false;
    bool open()const noexcept{return !closed_&&owner_.epochOpen();}
    bool live(Clock::time_point now)const noexcept{
        return open()&&current_&&now>=current_->at&&now-current_->at<lifetime_;
    }
public:
    SessionReconnectCapability(Owner& owner,SessionScope scope,RejoinProfile selected,std::chrono::seconds lifetime,size_t maxIssued):
        owner_(owner),scope_(scope),profile_(selected),lifetime_(lifetime),capacity_(maxIssued){
        if(!profile_.supported()||!scope_.valid()||scope_.domainEpoch!=owner.membership_.host().capsule.epoch||
           lifetime_<=std::chrono::seconds::zero()||!capacity_||capacity_>4096)
            throw std::invalid_argument("J3 session capability policy");
        retired_.reserve(capacity_);
        if(!owner_.claimCapabilityOwner())throw std::invalid_argument("J3 sole session capability owner");
    }
    SessionReconnectCapability(const SessionReconnectCapability&)=delete;
    SessionReconnectCapability& operator=(const SessionReconnectCapability&)=delete;
    SessionReconnectCapability(SessionReconnectCapability&&)=delete;
    SessionReconnectCapability& operator=(SessionReconnectCapability&&)=delete;

    // Initial issue/rotation only for the exact already active native remote.
    // Adapter has already produced a new protected verifier record; if
    // secure delivery cannot be proven, native integration MUST stay denied.
    bool issue(const PeerConnection& id,const Objects& actual,const Objects& actualHost,
               const VerifierRef& verifier,Clock::time_point now=Clock::now()){
        if(!open()||!validVerifier(verifier)||retired_.size()>=capacity_||
           std::find(retired_.begin(),retired_.end(),verifier)!=retired_.end())return false;
        const auto entitled=owner_.gameplayIdentity(id,actual,actualHost);
        if(!entitled||id.epoch!=scope_.domainEpoch||
           (principal_&&(*principal_!=id.principal||logicalPlayer_!=entitled->player)))return false;
        if(!principal_){principal_=id.principal;logicalPlayer_=entitled->player;}
        retired_.push_back(verifier);
        current_=Issued{verifier,id,actual.connection,now}; // atomically supersede old ref
        return true;
    }
    // Called only after actual cryptographic verification by trusted adapter,
    // with an independent fresh exact channel observation. A denied verified
    // claim cannot become eligible later by replaying the same receipt.
    // Consume on successful native reservation; a failed/expired reservation
    // thereafter needs explicit trusted recovery, never reuse the old proof.
    std::optional<typename Owner::Reservation> reserve(const TrustedSessionClaim<Handle>& claim,
            const Handle& actualChannel,const Objects& actualHost,Clock::time_point now=Clock::now()){
        if(!compatibleRejoin(profile_,claim.negotiatedProfile)||!live(now)||!principal_||claim.scope!=scope_||!claim.proofSequence||
           claim.proofSequence<=claimHigh_||claim.verifier!=current_->verifier||
           !actualChannel.valid()||claim.exactChannel!=actualChannel||!claim.exactChannel.valid()||
           actualChannel==current_->issuedChannel)return {};
        claimHigh_=claim.proofSequence;
        auto reservation=owner_.reserveVerified(VerifiedConnection<Handle>{scope_.domainEpoch,*principal_,claim.proofSequence,actualChannel},
                                        actualHost,now);
        if(reservation)current_.reset();
        return reservation;
    }
    // Trusted operator/owner revoke. No RPC may call this; reissue requires
    // exact active owner observation, a new unique verifier and capacity.
    void revoke()noexcept{current_.reset();}
    bool outstanding(Clock::time_point now=Clock::now())const noexcept{return live(now);}
    void closeSession(){revoke();closed_=true;owner_.closeEpoch();}
};
}
