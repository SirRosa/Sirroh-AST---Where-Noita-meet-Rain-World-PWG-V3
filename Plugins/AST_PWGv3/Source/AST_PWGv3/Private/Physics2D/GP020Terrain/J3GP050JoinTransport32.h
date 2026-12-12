// GP050 J2 transport only. Existing J1 Capture/Stage, M3 framing/window,
// native owner and admission reservation remain authoritative. No live root,
// solver, roster, render, input or grant mutation in this module.
#pragma once
#include "WorldField/GP050/CatchupCheckpoint.h"
#include "J3PeerIdentity32.h"
#include "J3TransferWindow32.h"
#include "J3RepairPacking32.h"
#include "J3GP050Subscription32.h"
#include "WorldField/J3InitialPacing32.h"
#include <memory>

namespace d32::terrain::j3::gp050join {
namespace C=pwg::gp050::catchup;
namespace W=C::W;namespace F=C::F;namespace J=C::J;
using Clock=std::chrono::steady_clock;
using Bytes=F::Bytes;
inline constexpr auto Profile=transport::Profile::Scaled;
inline constexpr auto Lifetime=std::chrono::seconds(30);
inline constexpr uint64_t MaxSerial=uint64_t((std::numeric_limits<int64_t>::max)());
inline constexpr uint32_t Magic=0x324a5047u; // GPJ2
inline constexpr uint16_t Version=1;
enum class Kind:uint8_t {Checkpoint=1,Tail=2,Activation=3};
enum class State:uint8_t {Transferring,CatchingUp,ReadyForBarrier,ActivationSent,Prepared,Finished,Aborted,BarrierPrepared};
enum class Result:uint8_t {Accepted,Pending,Duplicate,Stale,Rejected,Abort};
// AP transport endpoint is local to the observed UE server connection.
// It is NOT a server-issued PeerConnection or native admission proof.
// The local owner must re-observe its actual connection/possession before
// using this token. Neither role's endpoint is serialized.
struct ClientEndpoint {
    uint64_t serial=0;
    bool valid()const noexcept{return serial!=0;}
    bool operator==(const ClientEndpoint&)const=default;
};
struct Pin {
    C::TransferScope scope;
    PeerConnection connection; // independently observed native owner; never serialized
    uint64_t world=0,player=0,pawnGeneration=0,firstWireSerial=0;
    ClientEndpoint client{}; // AP only; never combined with native server identity
    bool operator==(const Pin&)const=default;
    bool serverEndpoint()const noexcept{return !client.valid()&&connection.valid()&&connection.epoch==scope.domain;}
    bool clientEndpoint()const noexcept{return client.valid()&&connection==PeerConnection{};}
    bool observes(const PeerConnection& actual)const noexcept{return serverEndpoint()&&actual==connection;}
    bool observes(ClientEndpoint actual)const noexcept{return clientEndpoint()&&actual==client;}
    bool valid()const noexcept{
        return scope.valid()&&(serverEndpoint()||clientEndpoint())&&
            world&&player&&pawnGeneration&&scope.generation<=MaxSerial&&scope.serial<=MaxSerial&&
            firstWireSerial&&firstWireSerial<=MaxSerial-F::MaxTransactions-2;
    }
    TransferId id(uint64_t ordinal,uint64_t tx)const noexcept{
        return {world,scope.field,scope.domain,player,pawnGeneration,firstWireSerial+ordinal,tx};
    }
    bool matches(const W::Identity& identity)const noexcept{
        return valid()&&identity.valid()&&identity.generalizedMaterials&&!identity.active.isLegacy()&&
            world==identity.config.world&&scope.field==identity.fieldEpoch&&scope.domain==identity.domainEpoch;
    }
};
// READY reports exact staged content. It is not a native install ACK.
struct Ready {
    Pin pin;
    F::Receipt head;
    J::ActivationId content;
    uint64_t wireSerial=0;
    bool operator==(const Ready&)const=default;
};
// Separate independent owner barrier observation. The native checkpoint
// must contain roster, bodies/joints/constraints, actions and mapping. The
// native owner/validator pins its exact bytes and verifies those semantics.
struct Barrier {
    Ready ready;
    uint64_t domainTick=0,rosterRevision=0;
    int64_t nativeOutputFrame=0;
    J::Digest nativeDigest{};
    bool operator==(const Barrier&)const=default;
    bool valid()const noexcept{
        const auto& a=ready.content;
        return ready.pin.valid()&&ready.head.tx&&ready.head.tx==a.content.nextTx&&
            ready.wireSerial>=ready.pin.firstWireSerial&&
            domainTick>=a.activationTick&&domainTick&&rosterRevision&&nativeOutputFrame>0&&
            nativeDigest!=J::Digest{};
    }
};
// Exact terminal cursor, minted only by a finished Sender or Receiver
// after their existing owner-confirmed finish. No live authority from it.
class Sender;
class Receiver;
class Completed final{
    friend class Sender;friend class Receiver;
    Pin pin_;Barrier barrier_;PartHeader terminal_;J::Digest identity_;
    enum class Role:uint8_t{Host,Client};
    Role role_;
    static J::Digest identityTag(const W::Identity& id)noexcept{
        pwg::field::a2::j1prep::Sha256 h;h.ascii("PWG-J2-TERMINAL-IDENTITY-V1");
        for(auto v:W::identityHash(id.config,*id.registry))h.byte(v);
        h.u64(id.fieldEpoch);h.u64(id.domainEpoch);
        h.u64(uint64_t(id.origin.chunk.x));h.u64(uint64_t(id.origin.chunk.z));
        h.u64(id.origin.revision);h.u32(uint32_t(id.origin.radius));
        h.u64(id.active.maxRuns());h.u64(id.active.owners().size());
        for(auto k:id.active.owners()){h.u64(uint64_t(k.x));h.u64(uint64_t(k.z));}
        h.u64(id.active.resident().size());
        for(auto k:id.active.resident()){h.u64(uint64_t(k.x));h.u64(uint64_t(k.z));}
        return h.finish();
    }
    Completed(Pin p,Barrier b,PartHeader h,const W::Identity& id,Role role):
        pin_(std::move(p)),barrier_(std::move(b)),terminal_(std::move(h)),identity_(identityTag(id)),role_(role){}
    bool validFor(const Pin& actual,const Barrier& confirmed,const W::Identity& id)const noexcept{
        const auto& t=terminal_;
        return actual==pin_&&confirmed==barrier_&&pin_.matches(id)&&identity_==identityTag(id)&&barrier_.valid()&&
            barrier_.ready.pin==pin_&&barrier_.ready.wireSerial<MaxSerial-1&&
            t.id.serial==barrier_.ready.wireSerial+1&&t.id.serial>=pin_.firstWireSerial&&
            t.id==pin_.id(t.id.serial-pin_.firstWireSerial,barrier_.ready.head.tx)&&
            t.id.world<=INT32_MAX&&t.id.domainEpoch<=INT32_MAX&&t.id.player<=INT32_MAX&&
            t.id.pawnGeneration<=INT32_MAX&&t.profile==Profile&&t.count&&t.index+1==t.count&&
            size_t(t.total)>size_t(t.index)*PartMax&&
            partValid(t,size_t(t.total)-size_t(t.index)*PartMax,Profile);
    }
    pwg::j3pace::Key key()const noexcept{
        const auto& h=terminal_;return {int32_t(h.id.world),int32_t(h.id.domainEpoch),
            int32_t(h.id.player),int32_t(h.id.pawnGeneration),int32_t(h.total),
            int64_t(h.id.serial),int64_t(h.id.transaction),h.index,h.count,h.digest,Profile};
    }
    bool adoptFence(const Pin& actual,const Barrier& confirmed,const W::Identity& id,
                    gp050::SubscriptionFence& fence)const noexcept{
        if(!validFor(actual,confirmed,id))return false;
        const auto& h=terminal_;
        return fence.adoptJ2(pin_.scope.generation,pin_.firstWireSerial,h.id.serial,
                             {h.id.transaction,h.total,h.count,h.digest},id.active);
    }
public:
    const PartHeader& terminal()const noexcept{return terminal_;}
    const Barrier& barrier()const noexcept{return barrier_;}
    bool adoptHost(const Pin& actual,const Barrier& confirmed,const W::Identity& id,
                   gp050::SubscriptionFence& fence)const noexcept{
        return role_==Role::Host&&adoptFence(actual,confirmed,id,fence);
    }
    bool adoptClient(const Pin& actual,const Barrier& confirmed,const W::Identity& id,
                     gp050::SubscriptionFence& fence,TransferRecovery& recovery,
                     pwg::j3pace::ProgressWindow& progress,Clock::time_point now=Clock::now())const noexcept{
        auto f=fence;auto r=recovery;auto p=progress;
        if(role_!=Role::Client||!adoptFence(actual,confirmed,id,f)||!r.adoptJ2(terminal_.id.serial)||!p.adoptJ2(key(),now))return false;
        // ProgressWindow has immutable initialTx_; assign only via its
        // narrow no-fail adoption on the original after all copy preflight.
        if(!progress.adoptJ2(key(),now))return false;
        fence=f;recovery=r;return true;
    }
};
struct Envelope {
    Kind kind{};
    std::optional<F::Receipt> before;
    F::Receipt after;
    J::ActivationId content;
    std::optional<Barrier> barrier;
    Bytes payload;
};
inline bool contentMatches(const Pin& p,const J::ActivationId& a,const F::Receipt& r)noexcept{
    return a.content.request.world==p.world&&a.content.request.domainEpoch==p.scope.domain&&
        a.content.request.fieldEpoch==p.scope.field&&a.content.nextTx==r.tx&&
        a.content.digest!=J::Digest{}&&a.activationTick&&a.content.job;
}
inline bool canonicalPrefix(std::span<const uint8_t> raw,Kind k,const J::ActivationId& a,const W::Identity& i)noexcept{
    W::Reader r{raw};
    return r.u(4)==0x33465750u&&r.u(2)==W::version(i.active)&&
        r.u(1)==uint8_t(k==Kind::Checkpoint?W::Kind::Snapshot:W::Kind::Delta)&&!r.u(1)&&
        W::activation(r)==a&&r.ok;
}
// Exact versioned envelope. No native connection/principal, request metadata,
// or WAL file is sent. The existing authenticated owner RPC supplies Pin.
inline std::optional<Bytes> encode(const Pin& pin,const W::Identity& i,uint64_t serial,Kind k,
    const F::Receipt* before,const F::Receipt& after,const J::ActivationId& a,
    std::span<const uint8_t> payload,const Barrier* barrier=nullptr){
    try{
        if(!pin.matches(i)||serial<pin.firstWireSerial||serial-pin.firstWireSerial>F::MaxTransactions+1||
           !contentMatches(pin,a,after)||payload.empty()||
           (k==Kind::Checkpoint&&(before||barrier||serial!=pin.firstWireSerial))||
           (k==Kind::Tail&&(!before||barrier||before->tx>=F::MaxTransactions||after.tx!=before->tx+1||a.content.baseTx!=before->tx))||
           (k==Kind::Activation&&(before||!barrier||!barrier->valid()||barrier->ready.pin!=pin||
               barrier->ready.head!=after||barrier->ready.content!=a||barrier->ready.wireSerial+1!=serial||
               payload.size()>transport::cutover(Profile)||payloadHash(payload)!=barrier->nativeDigest)))return {};
        if(k!=Kind::Checkpoint&&k!=Kind::Tail&&k!=Kind::Activation)return {};
        auto afterBytes=F::encodeWitnessV2(after,*i.registry);if(!afterBytes)return {};
        std::optional<Bytes> priorBytes;if(before){priorBytes=F::encodeWitnessV2(*before,*i.registry);if(!priorBytes)return {};}
        std::optional<Bytes> packed;
        if(k!=Kind::Activation){
            if(payload.size()>W::messageLimit(i.active)||!canonicalPrefix(payload,k,a,i))return {};
            packed=packRepairField(payload,true,Profile);if(!packed)return {};
            payload=*packed;
        }
        W::Writer w;w.u(Magic,4);w.u(Version,2);w.u(uint8_t(k),1);w.u(0,1);
        w.u(pin.scope.generation,8);w.u(pin.scope.serial,8);w.u(serial,8);
        W::activation(w,a);w.u(priorBytes?priorBytes->size():0,2);w.u(afterBytes->size(),2);
        w.u(payload.size(),4);
        if(barrier){w.u(barrier->ready.wireSerial,8);w.u(barrier->domainTick,8);w.u(barrier->rosterRevision,8);
            w.u(uint64_t(barrier->nativeOutputFrame),8);w.digest(barrier->nativeDigest);}
        if(priorBytes)w.bytes.insert(w.bytes.end(),priorBytes->begin(),priorBytes->end());
        w.bytes.insert(w.bytes.end(),afterBytes->begin(),afterBytes->end());
        if(w.bytes.size()>transport::field(Profile)||payload.size()>transport::field(Profile)-w.bytes.size())return {};
        w.bytes.insert(w.bytes.end(),payload.begin(),payload.end());return std::move(w.bytes);
    }catch(...){return {};}
}
inline std::optional<Envelope> decode(Bytes bytes,const Pin& pin,const W::Identity& i,const TransferId& tag){
    try{
        if(!pin.matches(i)||bytes.size()>transport::field(Profile)||tag.serial<pin.firstWireSerial||
           tag.serial-pin.firstWireSerial>F::MaxTransactions+1||tag!=pin.id(tag.serial-pin.firstWireSerial,tag.transaction))return {};
        W::Reader r{bytes};
        if(r.u(4)!=Magic||r.u(2)!=Version)return {};
        const auto kind=Kind(r.u(1));if(r.u(1)||r.u(8)!=pin.scope.generation||r.u(8)!=pin.scope.serial||r.u(8)!=tag.serial)return {};
        if(kind!=Kind::Checkpoint&&kind!=Kind::Tail&&kind!=Kind::Activation)return {};
        Envelope e;e.kind=kind;e.content=W::activation(r);
        const auto priorLen=r.u(2),afterLen=r.u(2),payloadLen=r.u(4);
        if(!r.ok||!afterLen||afterLen>F::ProductMarkerBytes||priorLen>F::ProductMarkerBytes||
           !payloadLen||(kind==Kind::Tail)!=(priorLen!=0))return {};
        Barrier b;
        if(kind==Kind::Activation){
            b.ready.pin=pin;b.ready.wireSerial=r.u(8);b.domainTick=r.u(8);b.rosterRevision=r.u(8);
            b.nativeOutputFrame=std::bit_cast<int64_t>(r.u(8));b.nativeDigest=r.digest();
        }
        if(!r.ok||priorLen>bytes.size()-r.pos||afterLen>bytes.size()-r.pos-priorLen||
           payloadLen!=bytes.size()-r.pos-priorLen-afterLen)return {};
        if(priorLen){e.before=F::decodeWitnessV2(r.bytes.subspan(r.pos,size_t(priorLen)),*i.registry);if(!e.before)return {};}
        r.pos+=size_t(priorLen);
        auto after=F::decodeWitnessV2(r.bytes.subspan(r.pos,size_t(afterLen)),*i.registry);if(!after)return {};
        e.after=*after;r.pos+=size_t(afterLen);
        if(e.after.tx!=tag.transaction||!contentMatches(pin,e.content,e.after))return {};
        if(kind==Kind::Checkpoint&&tag.serial!=pin.firstWireSerial)return {};
        if(kind==Kind::Tail&&(e.before->tx>=F::MaxTransactions||e.after.tx!=e.before->tx+1||e.content.content.baseTx!=e.before->tx))return {};
        if(kind==Kind::Activation){
            b.ready.head=e.after;b.ready.content=e.content;
            if(payloadLen>transport::cutover(Profile)||!b.valid()||b.ready.wireSerial+1!=tag.serial||
               payloadHash(r.bytes.subspan(r.pos))!=b.nativeDigest)return {};
            e.barrier=b;e.payload.assign(bytes.begin()+r.pos,bytes.end());
        }else{
            auto raw=unpackRepairField(Bytes(bytes.begin()+r.pos,bytes.end()),true,Profile);
            if(!raw||raw->size()>W::messageLimit(i.active)||!canonicalPrefix(*raw,kind,e.content,i))return {};
            e.payload=std::move(*raw);
        }
        return e;
    }catch(...){return {};}
}
// One existing owner capture and bounded send window. Capture is borrowed,
// never copied; caller keeps it alive and observes all live successors.
class Sender final{
    const Pin pin_;
    const W::Identity identity_;
    C::Capture& capture_;
    const Clock::time_point deadline_;
    TransferWindow window_{Profile};
    State state_=State::Transferring;
    Bytes wire_;
    PartHeader first_{};
    uint64_t ordinal_=0;
    F::Receipt delivered_{};
    J::ActivationId deliveredContent_{};
    F::Receipt sending_{};
    J::ActivationId sendingContent_{};
    std::optional<Ready> ready_;
    std::optional<Barrier> barrier_;
    bool ownerCommitted_=false;
    std::optional<Completed> completed_;
    bool activeCapture()const noexcept{return capture_.open()&&capture_.scope()==pin_.scope;}
    void clearWire()noexcept{Bytes{}.swap(wire_);window_.retire();}
    bool queue(Kind k,const F::Receipt* before,const F::Receipt& after,const J::ActivationId& a,
               std::span<const uint8_t> payload,const Barrier* b=nullptr){
        if(!wire_.empty())return false;
        const auto serial=pin_.firstWireSerial+ordinal_;
        auto bytes=encode(pin_,identity_,serial,k,before,after,a,payload,b);if(!bytes)return false;
        first_={pin_.id(ordinal_,after.tx),uint32_t(bytes->size()),0,uint16_t((bytes->size()+PartMax-1)/PartMax),payloadHash(*bytes),Profile};
        if(!window_.begin(serial,first_.count))return false;
        wire_=std::move(*bytes);sending_=after;sendingContent_=a;return true;
    }
public:
    Sender(Pin pin,W::Identity identity,C::Capture& capture,Clock::time_point now=Clock::now()):
        pin_(std::move(pin)),identity_(std::move(identity)),capture_(capture),deadline_(now+Lifetime){
        if(!pin_.serverEndpoint()||!pin_.matches(identity_)||!activeCapture())throw std::invalid_argument("J2 sender pin");
    }
    Sender(const Sender&)=delete;Sender& operator=(const Sender&)=delete;
    State state()const noexcept{return state_;}
    bool ownerCommitted()const noexcept{return ownerCommitted_;}
    uint64_t nextWireSerial()const noexcept{return pin_.firstWireSerial+ordinal_;}
    size_t wireCapacity()const noexcept{return wire_.capacity();}
    Clock::time_point expiresAt()const noexcept{return deadline_;}
    bool expired(Clock::time_point now)const noexcept{return now>=deadline_||now<deadline_-Lifetime;}
    // Called on actual owner thread; no stale callback can release a newer capture.
    bool abort(const Pin& pin)noexcept{
        if(pin!=pin_||state_==State::Finished||state_==State::Aborted)return false;
        clearWire();ready_.reset();barrier_.reset();
        if(activeCapture())capture_.release(pin_.scope);
        state_=State::Aborted;return true;
    }
    // Never lock the live world while checkpoint/tail is sending.
    Result pumpContent(const Pin& pin,Clock::time_point now=Clock::now()){
        if(pin!=pin_)return Result::Stale;
        if(state_==State::Aborted||state_==State::Finished||ownerCommitted_)return Result::Rejected;
        if(expired(now)||!activeCapture()){abort(pin);return Result::Abort;}
        if(state_==State::BarrierPrepared){
            // Short owner fence only: no tail or activation send while armed.
            if(!barrier_||capture_.head()!=barrier_->ready.head){abort(pin);return Result::Abort;}
            return Result::Pending;
        }
        if(!wire_.empty())return Result::Pending;
        if(!delivered_.tx){
            auto& base=capture_.snapshotBytes();if(!base)return Result::Pending;
            if(!queue(Kind::Checkpoint,nullptr,capture_.baseReceipt(),capture_.base()->id,*base)){abort(pin);return Result::Abort;}
            return Result::Accepted;
        }
        if(capture_.head()==delivered_)return Result::Pending;
        ready_.reset();state_=State::CatchingUp;
        for(const auto& r:capture_.tail())if(r.before==delivered_){
            if(r.bytes&&queue(Kind::Tail,&r.before,r.after,r.activation,*r.bytes))return Result::Accepted;
            break;
        }
        abort(pin);return Result::Abort;
    }
    struct View {PartHeader header;std::span<const uint8_t> bytes;};
    std::optional<View> peek(const Pin& pin,Clock::time_point now=Clock::now())const noexcept{
        if(pin!=pin_||expired(now)||wire_.empty()||state_==State::BarrierPrepared)return {};
        auto next=window_.peek();if(!next)return {};
        auto h=first_;h.index=*next;
        return View{h,std::span<const uint8_t>(wire_).subspan(size_t(*next)*PartMax,std::min(PartMax,wire_.size()-size_t(*next)*PartMax))};
    }
    bool sent(const Pin& pin,const PartHeader& h,Clock::time_point now=Clock::now())noexcept{
        auto v=peek(pin,now);return v&&v->header==h&&window_.next()==std::optional<uint16_t>(h.index);
    }
    AckProgress ack(const Pin& pin,uint64_t serial,uint16_t part,Clock::time_point now=Clock::now())noexcept{
        if(pin!=pin_)return AckProgress::Ignored;
        if(expired(now)||state_==State::Aborted)return AckProgress::Invalid;
        if(state_==State::BarrierPrepared)
            return serial&&serial<nextWireSerial()?AckProgress::Ignored:AckProgress::Invalid;
        auto a=window_.ack(serial,part);
        if(a==AckProgress::Complete){
            delivered_=sending_;deliveredContent_=sendingContent_;++ordinal_;clearWire();
            state_=ownerCommitted_?State::ActivationSent:State::CatchingUp;
        }
        return a;
    }
    // The host independently supplies its current published F5 head. An
    // old READY cannot freeze the host or consume the reservation.
    Result acceptReady(const Ready& r,const F::Receipt& actual,Clock::time_point now=Clock::now()){
        if(r.pin!=pin_)return Result::Stale;
        if(expired(now)||!activeCapture()){abort(pin_);return Result::Abort;}
        if(ownerCommitted_||!wire_.empty()||!delivered_.tx||
           r.wireSerial+1!=nextWireSerial()||r.head!=delivered_||r.content!=deliveredContent_||
           actual!=r.head||capture_.head()!=r.head)return Result::Rejected;
        if(ready_&&*ready_==r)return Result::Duplicate;
        ready_=r;state_=State::ReadyForBarrier;return Result::Accepted;
    }
    // Read-only witness from the same existing sender. Reject READY that
    // has been superseded, timed out, or never accepted by the owner.
    bool usesCapture(const C::Capture& capture)const noexcept{return &capture_==&capture;}
    bool readyAccepted(const Ready& r,const F::Receipt& actual,Clock::time_point now=Clock::now())const noexcept{
        return !expired(now)&&state_==State::ReadyForBarrier&&!ownerCommitted_&&activeCapture()&&
            ready_&&*ready_==r&&r.pin==pin_&&capture_.head()==actual&&r.head==actual&&wire_.empty();
    }
    // PRE-COMMIT only: owner has sealed the exact native barrier candidate.
    // Allocate and encode before irreversible native publication. A successful
    // prepare neither opens input nor exposes a single activation byte.
    bool prepareBarrier(const Barrier& b,std::span<const uint8_t> native,const F::Receipt& actual,
                        Clock::time_point now=Clock::now()){
        if(expired(now)||state_!=State::ReadyForBarrier||ownerCommitted_||!activeCapture()||
           !ready_||b.ready!=*ready_||actual!=b.ready.head||capture_.head()!=actual||!b.valid())return false;
        if(!queue(Kind::Activation,nullptr,actual,b.ready.content,native,&b))return false;
        barrier_=b;state_=State::BarrierPrepared;return true;
    }
    // Read-only exact preflight immediately before the existing owner's
    // common commit. Caller must hold its bounded terrain/roster fence.
    bool barrierPrepared(const Pin& p,const Barrier& candidate,const F::Receipt& actual,
                         Clock::time_point now=Clock::now())const noexcept{
        return p==pin_&&!expired(now)&&state_==State::BarrierPrepared&&!ownerCommitted_&&activeCapture()&&
            barrier_&&*barrier_==candidate&&candidate.ready.head==actual&&capture_.head()==actual&&!wire_.empty();
    }
    // POST-COMMIT ONLY, synchronous with the native owner's irreversible
    // publication. p is the independently retained sender pin from that
    // exact native reservation, NOT a Barrier/READY/RPC-derived identity.
    // Record the fact FIRST, even if timeout, abort, lost capture, wrong
    // head or absent preflight makes transmission impossible. No allocation
    // or fallible validation before the sticky classification except scope.
    // committed is the EXACT barrier the existing native owner committed
    // (or null when no exact activation proof survives). It is not a peer
    // echo. A missing/mismatched native frame, roster, or digest cannot send
    // stale activation but must still classify the published member.
    // Never call on failed native commit. The native owner is authoritative
    // for retirement; do not destroy its sender before reporting the commit.
    Result ownerPublished(const Pin& p,const Barrier* committed,const F::Receipt& actual,
                          Clock::time_point now=Clock::now())noexcept{
        if(p!=pin_)return Result::Stale;
        if(ownerCommitted_){
            if(state_==State::Aborted)return Result::Abort;
            return barrier_&&committed&&*barrier_==*committed&&barrier_->ready.head==actual?Result::Duplicate:Result::Rejected;
        }
        ownerCommitted_=true; // irreversible: even an already aborted sender
        if(expired(now)||state_!=State::BarrierPrepared||!activeCapture()||
           !barrier_||!committed||*barrier_!=*committed||barrier_->ready.head!=actual||capture_.head()!=actual||wire_.empty()){
            abort(p);return Result::Abort;
        }
        state_=State::ActivationSent;return Result::Accepted;
    }
    // Separate actual owner-confirmed local install/NP alignment, not byte
    // ACK and never a client READY. Owner verifies proof before calling.
    bool finish(const Barrier& confirmed,Clock::time_point now=Clock::now())noexcept{
        if(expired(now)||state_!=State::ActivationSent||!ownerCommitted_||!wire_.empty()||
           !barrier_||confirmed!=*barrier_)return false;
        // The exact retained durable cut must still exist at finish.
        // Never issue a successor cursor after losing/replacing that hold.
        if(!activeCapture()||capture_.head()!=confirmed.ready.head||!capture_.release(pin_.scope)){
            abort(pin_);return false;
        }
        auto terminal=first_;terminal.index=uint16_t(terminal.count-1);
        completed_=Completed(pin_,confirmed,terminal,identity_,Completed::Role::Host);
        state_=State::Finished;return true;
    }
    const std::optional<Completed>& completed()const noexcept{return completed_;}
};
// Receiver only builds a detached J1 stage. No method installs a live world.
class Receiver final{
    const Pin pin_;
    const W::Identity identity_;
    const F::Receipt base_;
    const Clock::time_point deadline_;
    FieldAssembler assembly_;
    std::unique_ptr<C::Stage> stage_;
    State state_=State::Transferring;
    uint64_t ordinal_=0;
    J::ActivationId content_{};
    std::optional<PartHeader> last_;
    std::optional<Barrier> expected_,prepared_;
    Bytes native_;
    C::Codec::Lease initial_; // exact final bound, fresh-install snapshot proof
    std::optional<Completed> completed_;
public:
    Receiver(Pin pin,W::Identity identity,F::Receipt trustedBase,Clock::time_point now=Clock::now()):
        pin_(std::move(pin)),identity_(std::move(identity)),base_(std::move(trustedBase)),deadline_(now+Lifetime),
        assembly_(pin_.id(0,base_.tx),Profile),stage_(std::make_unique<C::Stage>(identity_)){
        if(!pin_.matches(identity_)||!F::encodeWitnessV2(base_,*identity_.registry))throw std::invalid_argument("J2 receiver pin");
    }
    Receiver(const Receiver&)=delete;Receiver& operator=(const Receiver&)=delete;
    State state()const noexcept{return state_;}
    Clock::time_point expiresAt()const noexcept{return deadline_;}
    bool expired(Clock::time_point now)const noexcept{return now>=deadline_||now<deadline_-Lifetime;}
    size_t wireCapacity()const noexcept{return assembly_.bufferCapacity()+native_.capacity();}
    bool abort(const Pin& p)noexcept{
        if(p!=pin_||state_==State::Aborted||state_==State::Finished)return false;
        assembly_.discard();stage_.reset();expected_.reset();prepared_.reset();initial_.reset();Bytes{}.swap(native_);last_.reset();
        state_=State::Aborted;return true;
    }
    bool poll(const Pin& p,Clock::time_point now=Clock::now()){
        if(p!=pin_)return false;
        if(expired(now)||assembly_.expire(now)){abort(p);return false;}
        return state_!=State::Aborted;
    }
    std::optional<Ready> ready(const Pin& p)const{
        if(p!=pin_||!stage_||!stage_->content()||assembly_.assembling()||expected_||
           state_!=State::CatchingUp||!ordinal_)return {};
        return Ready{pin_,stage_->head(),content_,pin_.firstWireSerial+ordinal_-1};
    }
    // Independently authenticated owner announcement of the exact native
    // barrier, not a header/payload-derived expectation. No publication.
    bool expectBarrier(const Barrier& b,Clock::time_point now=Clock::now()){
        auto r=ready(pin_);if(expired(now)||!r||b.ready!=*r||!b.valid())return false;
        expected_=b;state_=State::ReadyForBarrier;return true;
    }
    // Read-only preflight for the existing scaled outer fragment adapter.
    // Before any fragment allocation, exact local serial and expected Tx.
    bool ownsPin(const Pin& p)const noexcept{return p==pin_;}
    bool admitsPart(const Pin& p,const PartHeader& h,Clock::time_point now=Clock::now())const noexcept{
        if(p!=pin_||expired(now)||state_==State::Aborted||state_==State::Finished||state_==State::Prepared||
           !stage_||ordinal_>F::MaxTransactions+1||h.id.serial!=pin_.firstWireSerial+ordinal_||
           !sameChannel(pin_.id(0,base_.tx),h.id)||h.profile!=Profile||h.index>=h.count)return false;
        const auto tx=!ordinal_?base_.tx:expected_?expected_->ready.head.tx:stage_->head().tx+1;
        return h.id.transaction==tx;
    }
    bool noteFragment(const Pin& p,const PartHeader& h,Clock::time_point now=Clock::now())noexcept{
        return admitsPart(p,h,now)&&(!assembly_.assembling()||assembly_.fragmentProgress(h,now));
    }
    // Existing native receipt validator runs only after full hash/codec
    // verification, and must stage (not publish) native/render resources.
    template<class VerifyNative> Result part(const Pin& p,const PartHeader& h,std::span<const uint8_t> bytes,
                    VerifyNative&& verifyNative,Clock::time_point now=Clock::now()){
        if(p!=pin_)return Result::Stale;
        if(state_==State::Aborted||state_==State::Finished)return Result::Rejected;
        const auto serial=pin_.firstWireSerial+ordinal_;
        if(!sameChannel(pin_.id(0,base_.tx),h.id)||!partValid(h,bytes.size(),Profile))return Result::Rejected;
        if(h.id.serial<serial){
            if(last_&&h.id.serial==last_->id.serial&&(h.id!=last_->id||h.total!=last_->total||h.count!=last_->count||h.digest!=last_->digest))
                return Result::Rejected;
            return Result::Stale;
        }
        if(h.id.serial!=serial||ordinal_>F::MaxTransactions+1||state_==State::Prepared)return Result::Rejected;
        if(expired(now)){abort(p);return Result::Abort;}
        const auto expectedTx=!ordinal_?base_.tx:expected_?expected_->ready.head.tx:stage_->head().tx+1;
        if(h.id.transaction!=expectedTx)return Result::Rejected;
        auto result=assembly_.accept(h,bytes,now);
        if(result==PartStatus::Duplicate)return Result::Duplicate;
        if(result==PartStatus::Pending)return Result::Pending;
        if(result!=PartStatus::Complete){
            if(result==PartStatus::Expired||result==PartStatus::Conflict){abort(p);return Result::Abort;}
            return Result::Rejected;
        }
        auto full=assembly_.take();if(!full){abort(p);return Result::Abort;}
        auto e=decode(std::move(*full),pin_,identity_,h.id);
        if(!e){abort(p);return Result::Abort;}
        bool good=false;
        try{
            if(!ordinal_&&e->kind==Kind::Checkpoint&&e->after==base_){
                good=stage_->start(pin_.scope,base_,e->payload);
            }else if(!expected_&&ordinal_&&e->kind==Kind::Tail&&e->before){
                C::Record rec{*e->before,e->after,e->content,std::make_shared<const Bytes>(std::move(e->payload))};
                good=stage_->apply(pin_.scope,rec)==C::Result::Accepted;
            }else if(expected_&&e->kind==Kind::Activation&&e->barrier&&*e->barrier==*expected_&&
                stage_->head()==e->after&&content_==e->content&&stage_->content()&&
                W::rootHash(*stage_->content())==e->after.root){
                good=verifyNative(*expected_,stage_->content(),std::span<const uint8_t>(e->payload));
                if(good){
                    initial_=stage_->initialLease(pin_.scope,e->after);
                    good=initial_&&initial_->bound()==stage_->verified()->bound()&&!initial_->expectedLocal();
                    if(good){prepared_=*expected_;native_=std::move(e->payload);state_=State::Prepared;}
                }
            }
        }catch(...){good=false;}
        if(!good){abort(p);return Result::Abort;}
        last_=h;content_=e->content;++ordinal_;
        if(state_!=State::Prepared)state_=State::CatchingUp;
        return Result::Accepted;
    }
    // Detached proof for the existing native owner. The root is not exposed
    // before native validation and exact barrier. MAIN owns final CAS/NP gate.
    struct Prepared {Barrier barrier;J::Root root;std::span<const uint8_t> native;uint64_t lastWireSerial;C::Codec::Lease verified,initial;};
    std::optional<Prepared> prepared(const Pin& p)const noexcept{
        if(p!=pin_||state_!=State::Prepared||!prepared_||!stage_||!stage_->verified()||!initial_||
           stage_->verified()->bound()->id!=prepared_->ready.content||stage_->verified()->bound()->finalRoot!=stage_->content())return {};
        return Prepared{*prepared_,stage_->content(),native_,pin_.firstWireSerial+ordinal_-1,stage_->verified(),initial_};
    }
    // Called after existing owner observed actual exact installation. Drops
    // detached bytes and roots; a later disconnect is normal owner retirement.
    bool finish(const Barrier& b,Clock::time_point now=Clock::now())noexcept{
        if(state_!=State::Prepared||!prepared_||!last_||b!=*prepared_)return false;
        if(expired(now)){abort(pin_);return false;}
        completed_=Completed(pin_,b,*last_,identity_,Completed::Role::Client);
        stage_.reset();expected_.reset();prepared_.reset();initial_.reset();Bytes{}.swap(native_);last_.reset();state_=State::Finished;return true;
    }
    const std::optional<Completed>& completed()const noexcept{return completed_;}
};
} // namespace d32::terrain::j3::gp050join
