#pragma once
// GP-050 J1 owner/staging seam. A single existing owner calls capture and
// observes each published successor on its own thread. No second store,
// solver, transport, clock, admission gate or persistent history.
// Production callsites and native admission are separate integration work.
#include "WorldField/Persistence/F5Journal.h"
#include <thread>
namespace pwg::gp050::catchup {
namespace F=pwg::field::a2::f5;
namespace W=pwg::field::a2::j3wire;
namespace J=pwg::j1;
using Codec=pwg::field::a2::J3FieldCodec;
using Payload=std::shared_ptr<const F::Bytes>;
struct TransferScope {
    ExactIdentity session;
    uint64_t domain=0,field=0,generation=0,serial=0;
    bool operator==(const TransferScope&)const=default;
    bool valid()const noexcept{return session.valid()&&domain&&field&&generation&&serial;}
};
struct Budget {size_t retainedBytes=0,tailBytes=0,tailRecords=0;};
struct Record {
    F::Receipt before,after;
    J::ActivationId activation;
    Payload bytes;
};
enum class Result {Accepted,Duplicate,Stale,Restart,Rejected};
inline bool receiptMatches(const J::BoundLease& b,const F::Receipt& r,const W::Identity& id){
    return b&&b->source&&b->source->base&&b->finalRoot&&
        b->id.content.request.domainEpoch==id.domainEpoch&&
        b->id.content.request.fieldEpoch==id.fieldEpoch&&
        b->id.content.request.world==id.config.world&&
        b->id.content.origin==id.origin&&
        b->source->id==b->id.content&&
        b->finalRoot->tick()==b->id.activationTick&&
        b->finalRoot->transaction()==b->id.content.nextTx&&
        r.tx==b->id.content.nextTx&&r.record!=J::Digest{}&&
        W::validPrior(*b->finalRoot,id)&&r.root==W::rootHash(*b->finalRoot)&&
        r.ledger.isV2()==id.generalizedMaterials;
}
inline bool prefixMatches(const F::Bytes& bytes,W::Kind kind,const J::BoundLease& b,const W::Identity& id){
    if(!b||!b->source||!b->source->base||bytes.size()<220||bytes.size()>W::messageLimit(id.active))return false;
    W::Reader r{bytes};
    if(r.u(4)!=0x33465750u||r.u(2)!=W::version(id.active)||r.u(1)!=uint8_t(kind)||r.u(1))return false;
    const auto a=W::activation(r);
    const auto config=r.digest();const auto tick=r.u(8);const auto root=r.digest();
    return r.ok&&a==b->id&&config==W::identityHash(id.config,*id.registry)&&
        tick==b->source->base->tick()&&root==W::rootHash(*b->source->base);
}
class Capture final {
    const std::thread::id owner_=std::this_thread::get_id();
    const W::Identity identity_;
    const Budget budget_;
    const std::shared_ptr<F::RetentionFence> retention_;
    F::CaptureRetention hold_;
    TransferScope scope_{};
    J::BoundLease base_;
    F::Receipt baseReceipt_{},head_{};
    Payload snapshot_;
    std::vector<Record> tail_;
    size_t leaseBytes_=0,tailBytes_=0;
    bool open_=false;
    bool owner()const noexcept{return std::this_thread::get_id()==owner_;}
    void clear()noexcept{base_.reset();snapshot_.reset();tail_.clear();leaseBytes_=tailBytes_=0;open_=false;hold_.reset();}
    Result restart()noexcept{clear();return Result::Restart;}
public:
    Capture(W::Identity identity,Budget budget,std::shared_ptr<F::RetentionFence> retention={}):
        identity_(std::move(identity)),budget_(budget),
        retention_(retention?std::move(retention):std::make_shared<F::RetentionFence>(identity_)){
        if(!identity_.valid()||!identity_.generalizedMaterials||!retention_->matches(identity_)||!budget_.retainedBytes||!budget_.tailBytes||
           !budget_.tailRecords||budget_.tailRecords>F::MaxTransactions||
           budget_.tailBytes>budget_.retainedBytes)throw std::invalid_argument("J1 capture budget");
        tail_.reserve(budget_.tailRecords);
    }
    Capture(const Capture&)=delete;Capture& operator=(const Capture&)=delete;
    // Atomic on the actual owner thread: install the lease AND next-tail
    // cursor before returning to the owner pump. Snapshot encoding may
    // follow asynchronously; observe() does not depend on snapshot readiness.
    // Charge is the existing owner's conservative logical retained allocation
    // accounting, NOT physical RSS; never trust a peer to supply it.
    Result capture(const TransferScope& s,const J::BoundLease& bound,const F::Receipt& receipt,
                   const J::FieldAccounting& accounting){
        if(!owner()||!s.valid()||s.domain!=identity_.domainEpoch||s.field!=identity_.fieldEpoch)return Result::Rejected;
        if(scope_.valid()&&(s.session!=scope_.session||s.generation<=scope_.generation||s.serial<=scope_.serial))return Result::Stale;
        if(open_)return Result::Rejected; // explicit release or bounded restart
        if(!receiptMatches(bound,receipt,identity_)||!F::encodeWitnessV2(receipt,*identity_.registry)||
           !accounting.rootCount||!accounting.contentCount||
           accounting.rootChargeBytes>budget_.retainedBytes||
           accounting.contentChargeBytes>budget_.retainedBytes-accounting.rootChargeBytes)return Result::Rejected;
        const auto charge=accounting.rootChargeBytes+accounting.contentChargeBytes;
        const auto fixed=sizeof(Capture)+tail_.capacity()*sizeof(Record);
        if(charge<bound->source->chargedBytes||fixed>budget_.retainedBytes-charge)return Result::Rejected;
        auto hold=retention_->retain(receipt.tx);if(!hold)return Result::Rejected;
        hold_=std::move(hold);scope_=s;base_=bound;baseReceipt_=head_=receipt;leaseBytes_=charge+fixed;open_=true;
        return Result::Accepted;
    }
    // Existing owner hands off immutable canonical snapshot produced from
    // exactly the retained lease. This is not a client-provided receipt.
    Result snapshot(const TransferScope& s,Payload bytes){
        if(!owner()||s!=scope_||!open_)return Result::Stale;
        if(!bytes||!prefixMatches(*bytes,W::Kind::Snapshot,base_,identity_))return restart();
        if(snapshot_)return *snapshot_==*bytes?Result::Duplicate:restart();
        if(bytes->capacity()>budget_.retainedBytes-leaseBytes_-tailBytes_)return restart();
        leaseBytes_+=bytes->capacity();snapshot_=std::move(bytes);return Result::Accepted;
    }
    // Called at the same existing publication boundary for every successor.
    // Use existing immutable transport delta, not raw F5 metadata containing
    // other principals' connection/session IDs. No disk read or I/O here.
    Result observe(const TransferScope& s,const J::BoundLease& bound,const F::Receipt& receipt,Payload delta){
        if(!owner()||s!=scope_||!open_)return Result::Stale;
        if(receipt==baseReceipt_)return Result::Duplicate; // capture boundary in base
        if(receipt.tx<=head_.tx){
            for(const auto& r:tail_)if(r.after.tx==receipt.tx)
                return r.after==receipt&&delta&&*delta==*r.bytes?Result::Duplicate:restart();
            return Result::Stale;
        }
        if(head_.tx==UINT64_MAX||receipt.tx!=head_.tx+1||!receiptMatches(bound,receipt,identity_)||
           W::rootHash(*bound->source->base)!=head_.root||!delta||
           !prefixMatches(*delta,W::Kind::Delta,bound,identity_))return restart();
        auto ledger=F::accumulate(head_.ledger,bound->source->sink,identity_);
        if(!ledger||*ledger!=receipt.ledger||
           tail_.size()>=budget_.tailRecords||delta->capacity()>budget_.tailBytes-tailBytes_||
           delta->capacity()>budget_.retainedBytes-leaseBytes_-tailBytes_)return restart();
        tail_.push_back({head_,receipt,bound->id,std::move(delta)});
        tailBytes_+=tail_.back().bytes->capacity();head_=receipt;return Result::Accepted;
    }
    bool open()const noexcept{return open_;}
    const TransferScope& scope()const noexcept{return scope_;}
    const J::BoundLease& base()const noexcept{return base_;}
    const F::Receipt& baseReceipt()const noexcept{return baseReceipt_;}
    const F::Receipt& head()const noexcept{return head_;}
    const Payload& snapshotBytes()const noexcept{return snapshot_;}
    const std::vector<Record>& tail()const noexcept{return tail_;}
    size_t chargedBytes()const noexcept{return leaseBytes_+tailBytes_;}
    // Existing F5 retention owner must honor this minimum until release;
    // this seam never rotates or deletes a WAL segment.
    // Owner-thread fence: no new capture while the sole persistence worker
    // holds the permit. An active base/tail cannot be rotated underneath.
    F::RetentionLease freezeRetention(){
        return owner()?retention_->freeze():F::RetentionLease{};
    }
    // Carry this immutable handle into any detached task that still needs
    // the WAL base/tail. Cancel may clear Capture, not the consumer's hold.
    F::CaptureRetention retentionHold()const noexcept{return owner()?hold_:F::CaptureRetention{};}
    // Same identity is not the same maintenance fence. A replacement
    // F5 owner cannot inherit a capture retained by a previous gate.
    bool usesRetentionFence(const std::shared_ptr<F::RetentionFence>& expected)const noexcept{
        return owner()&&expected&&retention_==expected;
    }
    std::optional<uint64_t> retainedMinTx()const noexcept{return open_?std::optional<uint64_t>(baseReceipt_.tx):std::nullopt;}
    bool release(const TransferScope& s)noexcept{if(!owner()||s!=scope_||!open_)return false;clear();return true;}
};
// Detached client-side content staging only. No live physics, no READY
// authorization, no current root replacement. Existing J2 owner consumes
// a verified exact head after its independent barrier.
class Stage final {
    const W::Identity identity_;
    TransferScope scope_{};
    J::Root root_;
    Codec::Lease verified_; // one final verified content lease; detached only
    F::Receipt head_{};
    std::optional<Record> last_;
public:
    explicit Stage(W::Identity identity):identity_(std::move(identity)){}
    bool start(const TransferScope& s,const F::Receipt& trusted,const F::Bytes& snapshot){
        if(!s.valid()||!identity_.valid()||!identity_.generalizedMaterials||s.domain!=identity_.domainEpoch||
           s.field!=identity_.fieldEpoch||
           (scope_.valid()&&(s.session!=scope_.session||s.serial<=scope_.serial||s.generation<=scope_.generation)))return false;
        auto d=Codec::decode(snapshot,identity_,{},true);
        if(d.status!=W::Status::Ok||!d.value||d.value->kind()!=W::Kind::Snapshot||
           !receiptMatches(d.value->bound(),trusted,identity_)||!F::encodeWitnessV2(trusted,*identity_.registry))return false;
        scope_=s;verified_=std::move(d.value);root_=verified_->bound()->finalRoot;head_=trusted;last_.reset();return true;
    }
    Result apply(const TransferScope& s,const Record& r){
        if(s!=scope_||!root_)return Result::Stale;
        if(r.after==head_)return last_&&r.before==last_->before&&r.activation==last_->activation&&r.bytes&&*r.bytes==*last_->bytes?Result::Duplicate:Result::Rejected;
        if(r.after.tx<=head_.tx)return Result::Stale;
        if(r.before!=head_||head_.tx==UINT64_MAX||r.after.tx!=head_.tx+1||!r.bytes)return Result::Rejected;
        auto d=Codec::decode(*r.bytes,identity_,root_,false);
        if(d.status!=W::Status::Ok||!d.value||d.value->kind()!=W::Kind::Delta||
           d.value->bound()->id!=r.activation||!receiptMatches(d.value->bound(),r.after,identity_))return Result::Rejected;
        auto ledger=F::accumulate(head_.ledger,d.value->bound()->source->sink,identity_);
        if(!ledger||*ledger!=r.after.ledger)return Result::Rejected;
        verified_=std::move(d.value);root_=verified_->bound()->finalRoot;head_=r.after;last_=r;return Result::Accepted;
    }
    const F::Receipt& head()const noexcept{return head_;}
    const J::Root& content()const noexcept{return root_;}
    const Codec::Lease& verified()const noexcept{return verified_;}
    // Fresh replica starts from the final verified snapshot proof, not a
    // previous detached delta root mislabelled as an installed local store.
    Codec::Lease initialLease(const TransferScope& s,const F::Receipt& exact)const{
        if(s!=scope_||!verified_||head_!=exact||verified_->bound()->finalRoot!=root_||
           !receiptMatches(verified_->bound(),exact,identity_))return {};
        return Codec::forCatchupInitial(verified_,identity_);
    }
};
} // namespace pwg::gp050::catchup
