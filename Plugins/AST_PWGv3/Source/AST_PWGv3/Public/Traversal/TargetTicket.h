// GP-040: portable validity policy, NOT an AST movement/animation state machine.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace pwg::traversal {
constexpr unsigned RoleCount=4,PhaseCount=4;
enum class Role:uint8_t {Front,Back,Landing,Support};
enum class Phase:uint8_t {Approach,Attached,Transfer,Recovery};
enum class Source:uint8_t {Terrain,Body,POI};
constexpr uint8_t bit(Role r){return uint8_t(1u<<unsigned(r));}
inline constexpr bool nativeBracedHopAsset(uint64_t asset){return asset==36||asset==38;}
inline constexpr bool nativeBackHopAsset(uint64_t asset){return asset>=80&&asset<=83;}
// Actual same-side vertical rows of CHT_ParkourHopMontages (CP83).
inline constexpr bool nativeUpHopAsset(uint64_t asset){return (asset>=36&&asset<=39)||asset==56||asset==57;}
inline constexpr bool nativeDownHopAsset(uint64_t asset){return (asset>=40&&asset<=43)||(asset>=58&&asset<=61);}
inline constexpr bool nativeVerticalHopAsset(uint64_t asset){return nativeUpHopAsset(asset)||nativeDownHopAsset(asset);}
inline constexpr int nativeVerticalHopSourceStyle(uint64_t asset){return !nativeVerticalHopAsset(asset)?-1:(asset==37||asset==39||asset==41||asset==42||asset==56||asset==59||asset==61)?1:0;}
inline constexpr int nativeVerticalHopDestinationStyle(uint64_t asset){return !nativeVerticalHopAsset(asset)?-1:(asset>=56&&asset<=61)?1:0;}
inline constexpr double nativeHopRateScale(uint64_t asset){return (asset==41||asset==42||asset==57||asset==58||asset==60)?double(1.2f):1.;}
inline constexpr bool nativeLedgeHopAsset(uint64_t asset){return nativeVerticalHopAsset(asset)||nativeBackHopAsset(asset);}
inline constexpr bool nativeLowerDropAsset(uint64_t asset){return asset==78||asset==79;}
inline constexpr bool nativeVerticalStartAsset(uint64_t asset){return asset==84||asset==85;}
inline constexpr bool nativeVerticalSuccessAsset(uint64_t asset){return asset==86||asset==87;}
inline constexpr bool nativeExplicitSuccessorAsset(uint64_t asset){return nativeLedgeHopAsset(asset)||nativeVerticalSuccessAsset(asset);}
struct Scope {
    uint64_t world=0,domainEpoch=0,pawn=0,pawnEpoch=0;
    friend bool operator==(const Scope& a,const Scope& b){
        return a.world==b.world&&a.domainEpoch==b.domainEpoch&&a.pawn==b.pawn&&a.pawnEpoch==b.pawnEpoch;
    }
    bool valid()const{return world&&domainEpoch&&pawn&&pawnEpoch;}
};
// Opaque provider keys, NOT a new wire codec or hash-based authorization.
// Provider maps owner/bundle to full canonical identities/dependency leases.
struct Ref {
    Source source=Source::Terrain;
    uint64_t owner=0,generation=0,feature=0,bundle=0;
    double parameter=0; // normalized position on the feature, captured in action history
    bool valid()const{return unsigned(source)<=unsigned(Source::POI)&&owner&&generation&&feature&&bundle&&
        std::isfinite(parameter)&&parameter>=0&&parameter<=1;}
};
struct View {
    Scope scope;
    uint64_t tick=0,profile=0,receipt=0;
    bool coherent=false;
};
struct Anchor {
    double x=0,z=0,nx=0,nz=1,vx=0,vz=0; // local X/Z cm, cm/s after origin subtraction
    bool valid()const{
        const double n2=nx*nx+nz*nz;
        return std::isfinite(x)&&std::isfinite(z)&&std::isfinite(nx)&&std::isfinite(nz)&&
            std::isfinite(vx)&&std::isfinite(vz)&&std::isfinite(n2)&&std::abs(n2-1.)<1e-4;
    }
};
enum class Availability:uint8_t {Valid,Unavailable,Removed,Stale,Invalid};
struct Evidence {
    Availability status=Availability::Unavailable;
    uint64_t tick=0,receipt=0;
    Anchor anchor;
};
struct Clearance {
    Availability status=Availability::Unavailable;
    uint64_t tick=0,receipt=0;
};
struct Plan {
    Scope scope;
    uint64_t sequence=0,startTick=0,expiresTick=0,profile=0;
    std::array<Ref,RoleCount> targets{};
    std::array<uint8_t,PhaseCount> required{},grips{};
    // Authenticated exact predecessor for the scoped Hop continuation.
    // Zero for ordinary starts and existing HangUp; never inferred from sequence gaps.
    uint64_t predecessor=0;
    bool valid()const{
        if(!scope.valid()||!sequence||!profile||expiresTick<=startTick||predecessor>=sequence)return false;
        uint8_t all=0;
        for(unsigned i=0;i<PhaseCount;++i){
            if((required[i]&0xf0)||(grips[i]&uint8_t(~required[i])))return false;
            all|=required[i];
        }
        if(!all)return false;
        for(unsigned i=0;i<RoleCount;++i)if((all&(1u<<i))&&!targets[i].valid())return false;
        return true;
    }
};
class Provider {
public:
    virtual ~Provider()=default;
    // Implementations must pin ONE coherent immutable view; no latest-state fallback on replay.
    virtual Evidence resolve(const Ref&,const View&)const=0;
    // Includes approach/path/headroom/landing and physical profile checks for this phase.
    virtual Clearance clearance(const Plan&,Phase,uint8_t,
                                const std::array<Anchor,RoleCount>&,const View&)const=0;
};
enum class Outcome:uint8_t {Proceed,AwaitView,Abort,Complete,Ignored,InvalidCommand};
enum class Reason:uint8_t {None,MissingView,Removed,Revision,InvalidEvidence,Identity,Profile,Expired,TickGap};
enum class EventKind:uint8_t {None,ReleaseAbort,ReleaseComplete};
struct Event {
    Scope scope;uint64_t sequence=0,tick=0;EventKind kind=EventKind::None;
    friend bool operator==(const Event& a,const Event& b){
        return a.scope==b.scope&&a.sequence==b.sequence&&a.tick==b.tick&&a.kind==b.kind;
    }
};
struct State {
    Plan plan;
    Phase phase=Phase::Approach;
    uint64_t lastTick=0;
    uint8_t held=0;
    bool active=false;
};
struct Decision {
    State next;
    Outcome outcome=Outcome::InvalidCommand;
    Reason reason=Reason::None;
    std::array<Anchor,RoleCount> anchors{};
    uint8_t resolved=0,release=0;
    Event event;
    // Only Proceed exposes usable anchors. Await/Abort never reuse yesterday's transform.
};
inline bool sameView(uint64_t tick,uint64_t receipt,const View& v){
    return tick==v.tick&&receipt==v.receipt&&v.receipt!=0;
}
inline Reason evaluate(const Plan& p,Phase phase,uint8_t required,const View& v,const Provider& provider,
                       std::array<Anchor,RoleCount>& anchors){
    Reason failure=Reason::None;
    for(unsigned i=0;i<RoleCount;++i){
        if(!(required&(1u<<i)))continue;
        const auto e=provider.resolve(p.targets[i],v);
        Reason r=Reason::None;
        if(!sameView(e.tick,e.receipt,v))r=Reason::MissingView;
        else switch(e.status){
        case Availability::Valid:r=e.anchor.valid()?Reason::None:Reason::InvalidEvidence;break;
        case Availability::Unavailable:r=Reason::MissingView;break;
        case Availability::Removed:r=Reason::Removed;break;
        case Availability::Stale:r=Reason::Revision;break;
        default:r=Reason::InvalidEvidence;break;
        }
        // Confirmed invalidation beats missing data; result independent of role iteration order.
        if(unsigned(r)>unsigned(failure))failure=r;
        if(r==Reason::None)anchors[i]=e.anchor;
    }
    if(failure!=Reason::None)return failure;
    const auto c=provider.clearance(p,phase,required,anchors,v);
    if(!sameView(c.tick,c.receipt,v))return Reason::MissingView;
    switch(c.status){
    case Availability::Valid:return Reason::None;
    case Availability::Unavailable:return Reason::MissingView;
    case Availability::Removed:return Reason::Removed; // blocked/invalidated action corridor
    case Availability::Stale:return Reason::Revision;
    default:return Reason::InvalidEvidence;
    }
}
inline Decision stop(const State& s,const View& v,Reason why){
    Decision d;d.next=s;d.next.active=false;d.next.held=0;d.next.lastTick=v.tick;
    d.outcome=Outcome::Abort;d.reason=why;d.release=s.held;
    d.event={s.plan.scope,s.plan.sequence,v.tick,EventKind::ReleaseAbort};return d;
}
// Server authenticates the request before calling; prediction may use this policy on verified views.
// An unavailable begin creates NO active ticket; retain/retry the input command in the NP adapter.
inline Decision begin(const Plan& p,const View& v,const Provider& provider){
    Decision d;
    if(!p.valid()||!v.scope.valid()||!(p.scope==v.scope)||p.startTick!=v.tick||p.profile!=v.profile)return d;
    if(!v.coherent||!v.receipt){d.outcome=Outcome::AwaitView;d.reason=Reason::MissingView;return d;}
    uint8_t all=0;for(auto m:p.required)all|=m;
    std::array<Anchor,RoleCount> anchors{};
    const auto reason=evaluate(p,Phase::Approach,all,v,provider,anchors);
    if(reason!=Reason::None){
        d.outcome=reason==Reason::MissingView?Outcome::AwaitView:Outcome::Abort;d.reason=reason;return d;
    }
    d.next={p,Phase::Approach,v.tick,p.grips[0],true};d.outcome=Outcome::Proceed;
    d.anchors=anchors;d.resolved=all;return d;
}
// Restore State with NP history before replay. Do not rewind a live ticket by decrementing tick.
// desired is an AST phase INTENT: AST must not publish the transition until Proceed.
inline Decision advance(const State& s,const View& v,Phase desired,bool finish,const Provider& provider){
    Decision d;d.next=s;
    if(!s.active){d.outcome=Outcome::Ignored;return d;}
    if(!s.plan.valid()||unsigned(s.phase)>=PhaseCount||unsigned(desired)>=PhaseCount||
       unsigned(desired)<unsigned(s.phase)||unsigned(desired)>unsigned(s.phase)+1||
       (finish&&desired!=Phase::Recovery))return d;
    if(!(s.plan.scope==v.scope))return stop(s,v,Reason::Identity);
    if(v.tick<=s.lastTick){d.outcome=Outcome::Ignored;return d;}
    if(v.profile!=s.plan.profile)return stop(s,v,Reason::Profile);
    if(v.tick>=s.plan.expiresTick)return stop(s,v,Reason::Expired);
    if(s.lastTick==UINT64_MAX||v.tick!=s.lastTick+1){
        d.outcome=Outcome::AwaitView;d.reason=Reason::TickGap;return d; // no gap silently consumed
    }
    if(!v.coherent||!v.receipt){
        d.outcome=Outcome::AwaitView;d.reason=Reason::MissingView;d.next.lastTick=v.tick;return d;
    }
    const auto mask=s.plan.required[unsigned(desired)];
    std::array<Anchor,RoleCount> anchors{};
    const auto reason=evaluate(s.plan,desired,mask,v,provider,anchors);
    if(reason==Reason::MissingView){
        d.outcome=Outcome::AwaitView;d.reason=reason;d.next.lastTick=v.tick;return d;
    }
    if(reason!=Reason::None)return stop(s,v,reason);
    d.next.phase=desired;d.next.lastTick=v.tick;
    d.release=uint8_t(s.held&uint8_t(~s.plan.grips[unsigned(desired)]));
    d.next.held=s.plan.grips[unsigned(desired)];
    if(finish){
        d.outcome=Outcome::Complete;d.release=s.held;d.next.held=0;d.next.active=false;
        d.event={s.plan.scope,s.plan.sequence,v.tick,EventKind::ReleaseComplete};
    }else{
        d.outcome=Outcome::Proceed;d.anchors=anchors;d.resolved=mask;
    }
    return d;
}
} // namespace pwg::traversal
