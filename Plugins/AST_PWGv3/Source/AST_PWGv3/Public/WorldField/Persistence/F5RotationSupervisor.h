#pragma once
#include "WorldField/Persistence/F5AsyncCommitGate.h"

namespace pwg::field::a2::f5 {
// Independently provisioned authority, never the WAL or an RPC. The
// provider owns durable CAS, readback and the independent generation anchor.
// Cold load may do I/O. Submit/Poll must be nonblocking on the native owner.
class IRotationTrustSupervisor {
public:
    struct Snapshot {
        uint64_t generation=0; // independently anchored, not parsed from bytes
        Bytes canonical;
        bool operator==(const Snapshot&)const=default;
    };
    enum class Result { Pending, Verified, ConflictOrUnknown };
    struct Reply { Result result=Result::Pending; Snapshot observed; };
    virtual ~IRotationTrustSupervisor()=default;
    virtual std::optional<Snapshot> Load(const W::Identity& id)=0;
    virtual bool SubmitCAS(const W::Identity& id,const Snapshot& expected,const Snapshot& next)=0;
    virtual Reply PollCAS()=0;
};
inline std::optional<RotationTrustRecord> DecodeSupervisorSnapshot(
        const IRotationTrustSupervisor::Snapshot& snapshot,const W::Identity& id){
    if(!id.valid()||!id.generalizedMaterials)return {};
    // Empty generation is permitted ONLY as an explicit attestation from
    // the independent authority of a known fresh, never-rotated namespace.
    if(!snapshot.generation)return snapshot.canonical.empty()?std::optional<RotationTrustRecord>(RotationTrustRecord{}):std::nullopt;
    auto r=decodeRotationTrust(snapshot.canonical,id,snapshot.generation);
    if(!r)return {};
    auto bytes=encodeRotationTrust(*r,id);
    if(!bytes||*bytes!=snapshot.canonical)return {};
    return r;
}
inline std::optional<IRotationTrustSupervisor::Snapshot> EncodeSupervisorSnapshot(
        const RotationTrustRecord& record,const W::Identity& id){
    if(!record.generation){
        if(record.pins.active||record.pins.prepared)return {};
        return IRotationTrustSupervisor::Snapshot{};
    }
    auto bytes=encodeRotationTrust(record,id);
    if(!bytes)return {};
    return IRotationTrustSupervisor::Snapshot{record.generation,std::move(*bytes)};
}
// Single existing F5 worker, exact actual bound/receipt and shared fence.
// No storage or authority is manufactured by this state machine. An
// uncertain external write is sticky; never cancel or resume mutations.
class NativeRotationMaintenance final {
public:
    enum class Phase { Idle, Preparing, PersistPrepared, QueueCommit, Committing, PersistActive, Complete, Failed };
private:
    AsyncCommitGate& gate_;
    IRotationTrustSupervisor& supervisor_;
    const W::Identity identity_;
    RotationTrustRecord current_;
    std::optional<RotationTrustRecord> next_;
    Phase phase_=Phase::Idle;
    bool submit(const RotationTrustRecord& next){
        auto old=EncodeSupervisorSnapshot(current_,identity_),desired=EncodeSupervisorSnapshot(next,identity_);
        if(!old||!desired)return false;
        next_=next;
        return supervisor_.SubmitCAS(identity_,*old,*desired);
    }
    // Only readback of the exact independently persisted next record
    // authorizes the following F5 operation.
    int readback(){
        auto r=supervisor_.PollCAS();
        if(r.result==IRotationTrustSupervisor::Result::Pending)return 0;
        if(r.result!=IRotationTrustSupervisor::Result::Verified||!next_)return -1;
        auto observed=DecodeSupervisorSnapshot(r.observed,identity_);
        if(!observed||*observed!=*next_)return -1;
        current_=*observed;next_.reset();return 1;
    }
public:
    NativeRotationMaintenance(AsyncCommitGate& gate,IRotationTrustSupervisor& supervisor,
        W::Identity identity,RotationTrustRecord current):
        gate_(gate),supervisor_(supervisor),identity_(std::move(identity)),current_(std::move(current)){
        if(!identity_.valid()||!identity_.generalizedMaterials||
           !validRotationTrust(current_.pins,identity_)||current_.pins.prepared)phase_=Phase::Failed;
    }
    Phase phase()const noexcept{return phase_;}
    bool pending()const noexcept{return gate_.rotationPending();}
    const RotationTrustRecord& trust()const noexcept{return current_;}
    bool begin(const J::BoundLease& bound,const Receipt& receipt){
        if(phase_!=Phase::Idle||!bound||receipt.tx<=1||
           current_.generation>UINT64_MAX-2||current_.pins.prepared||
           (current_.pins.active&&current_.pins.active->head.tx>=receipt.tx)||
           gate_.publishedReceipt(bound)!=receipt)return false;
        auto fence=gate_.retentionFence();
        if(!fence)return false;
        auto lease=fence->freeze();if(!lease)return false;
        if(!gate_.queueRotationPrepare(P::Access::ServerInternal,bound,receipt,std::move(lease)))return false;
        phase_=Phase::Preparing;return true;
    }
    Phase pump()noexcept{
        try{
            switch(phase_){
            case Phase::Preparing:
                if(auto v=gate_.pollRotationPrepared()){
                    if(v->status!=Status::Ok||!v->pin){
                        // No independent write has been attempted.
                        gate_.cancelRotation();phase_=Phase::Failed;break;
                    }
                    RotationTrustRecord next{current_.generation+1,{current_.pins.active,v->pin}};
                    phase_=submit(next)?Phase::PersistPrepared:Phase::Failed;
                }
                break;
            case Phase::PersistPrepared:{
                int r=readback();if(r<0)phase_=Phase::Failed;else if(r>0)phase_=Phase::QueueCommit;
                break;}
            case Phase::QueueCommit:
                // After durable PREPARED, retry only this exact enqueue.
                if(gate_.queueRotationCommit(P::Access::ServerInternal,current_))phase_=Phase::Committing;
                break;
            case Phase::Committing:
                if(auto v=gate_.pollRotationCommit()){
                    if(*v!=Status::Ok||!current_.pins.prepared){phase_=Phase::Failed;break;}
                    RotationTrustRecord next{current_.generation+1,{current_.pins.prepared,std::nullopt}};
                    phase_=submit(next)?Phase::PersistActive:Phase::Failed;
                }
                break;
            case Phase::PersistActive:{
                int r=readback();if(r<0)phase_=Phase::Failed;
                else if(r>0)phase_=gate_.confirmRotationActive(P::Access::ServerInternal,current_)?Phase::Complete:Phase::Failed;
                break;}
            default:break;
            }
        }catch(...){phase_=Phase::Failed;}
        return phase_;
    }
};
// Cold supervisor-only reconciliation. The expected ACK is independently
// supplied; neither the observed WAL head nor a checkpoint digest creates
// authority. No admission or root installation is performed here. Caller
// must hold an exclusive cold startup window and restart the existing gate
// with the newly resolved record before any real native activation.
inline std::optional<RotationTrustRecord> ResolvePreparedCold(
        const fs::path& journal,const P::PhysicalPolicy& physical,const W::Identity& id,
        const J::Root& anchor,IRotationTrustSupervisor& supervisor,const Receipt& independentlyKnownAck,
        std::chrono::milliseconds timeout=std::chrono::seconds(30)){
    try{
        if(!id.valid()||!id.generalizedMaterials||!anchor||timeout.count()<=0)return {};
        auto snapshot=supervisor.Load(id);
        auto current=snapshot?DecodeSupervisorSnapshot(*snapshot,id):std::nullopt;
        if(!current||!current->pins.prepared||current->generation==UINT64_MAX||
           current->pins.prepared->head!=independentlyKnownAck)return {};
        // This is the sole cold F5 owner. Hold its writer through external
        // CAS readback; no active game or second journal writer is admitted.
        AsyncCommitGate gate(journal,physical,id,anchor,1,{}, {},*current);
        auto recovered=gate.inspect(P::Access::ServerInternal,&independentlyKnownAck);
        if(recovered.status!=Status::Ok||!recovered.root||recovered.tail||recovered.needsManifest||
           Receipt{recovered.root->transaction(),recovered.lastRecord,W::rootHash(*recovered.root),recovered.ledger}!=independentlyKnownAck||
           recovered.witnesses.empty()||recovered.witnesses.back()!=independentlyKnownAck)return {};
        RotationTrustRecord next{current->generation+1,{current->pins.active,std::nullopt}};
        if(recovered.rotation==current->pins.prepared){
            if(!recovered.compactedBound||recovered.compactedBound->finalRoot!=recovered.root)return {};
            next.pins.active=current->pins.prepared;
        }else if(recovered.rotation!=current->pins.active)return {};
        auto desired=EncodeSupervisorSnapshot(next,id);
        if(!desired||!supervisor.SubmitCAS(id,*snapshot,*desired))return {};
        const auto limit=std::chrono::steady_clock::now()+timeout;
        while(std::chrono::steady_clock::now()<limit){
            auto reply=supervisor.PollCAS();
            if(reply.result==IRotationTrustSupervisor::Result::Verified){
                auto observed=DecodeSupervisorSnapshot(reply.observed,id);
                return observed&&*observed==next?observed:std::nullopt;
            }
            if(reply.result!=IRotationTrustSupervisor::Result::Pending)return {};
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        // Unknown persistence outcome: never resume with the old record.
        return {};
    }catch(...){return {};}
}
} // namespace pwg::field::a2::f5
