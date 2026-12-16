#pragma once
#include "WorldField/Persistence/F5Journal.h"

namespace pwg::field::a2::f5 {
// Owner-thread protocol. No world, transport, solver, or authority is created.
// Native caller must independently verify game thread + authoritative GameMode.
// Never call the portable entry points from a client RPC.
class DurableOwner final {
    const W::Identity identity_;
    const std::shared_ptr<const DomainBoundaryPolicy> transition_;
    Journal journal_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool allowed(P::Access a)const noexcept{return a==P::Access::ServerInternal&&std::this_thread::get_id()==thread_;}
    const J::Root anchor_;
    J::Root live_;
    std::optional<Receipt> replayHead_;
    Ledger replayLedger_{};
    Digest replayRecord_{};
    J::BoundLease pending_;
    std::weak_ptr<const J::BoundView> published_;
    Receipt pendingReceipt_{};
    std::optional<RequestMetadata> pendingMetadata_;
    bool admitted_=false,poisoned_=false;
public:
    DurableOwner(fs::path dir,P::PhysicalPolicy policy,W::Identity identity,J::Root anchor,bool enabled,
                 std::shared_ptr<const DomainBoundaryPolicy> transition={},RotationTrust rotations={}):
        identity_(identity),transition_(std::move(transition)),
        journal_(std::move(dir),std::move(policy),std::move(identity),anchor,enabled,transition_,std::move(rotations)),
        anchor_(std::move(anchor)),replayLedger_(emptyLedger(identity_)){}
    DurableOwner(const DurableOwner&)=delete;
    DurableOwner& operator=(const DurableOwner&)=delete;
    Recovery inspect(P::Access a,const Receipt* witness=nullptr)const{
        return allowed(a)?journal_.recover(a,witness):Recovery{Status::Denied};
    }
    // Explicit R3 first-boundary startup. The independent policy already
    // pins the archive receipt/session and the fresh owner mapping.
    // No disk-derived receipt alone may authorize admission. Keep the
    // original WAL owner; this detached read does not install a world.
    Recovery inspectCheckpoint(P::Access a,const Receipt& witness)const{
        if(!allowed(a)||!transition_||admitted_||poisoned_)return {Status::Denied};
        if(witness!=transition_->priorReceipt())return {Status::Conflict};
        auto v=journal_.recover(a,&witness);
        if(v.status!=Status::Ok)return v;
        if(!v.root||!v.boundaryPrior||v.boundaryPrior->finalRoot!=v.root||v.tail||v.needsManifest||
           v.highestRequest!=transition_->priorRequestHighwater()||
           Receipt{v.root->transaction(),v.lastRecord,W::rootHash(*v.root),v.ledger}!=witness)
            return {Status::Conflict};
        return v;
    }
    // Called only AFTER the existing owner installed the real root plus
    // native/render/roster state. Receipt matching does not install it.
    // Retain the caller's exact pointer for the subsequent existing CAS.
    Status confirmCheckpoint(P::Access a,const Receipt& witness,const J::Root& actualRoot){
        auto v=inspectCheckpoint(a,witness);
        if(v.status!=Status::Ok)return v.status;
        if(!actualRoot||actualRoot->transaction()!=witness.tx||
           actualRoot->tick()!=v.root->tick()||
           !W::validPrior(*actualRoot,transition_->successorIdentity())||
           W::rootHash(*actualRoot)!=witness.root)return Status::Conflict;
        live_=actualRoot;admitted_=true;return Status::Ok;
    }
    // Explicit R4 restore is not historical replay, and never installs a
    // native world. Caller must have confirmed actual field/physics/render
    // activation through the existing native owner before this call.
    Status confirmCompacted(P::Access a,const Receipt& witness,const J::BoundLease& actual){
        if(!allowed(a)||admitted_||poisoned_||transition_)return Status::Denied;
        auto v=journal_.recover(a,&witness);
        if(v.status!=Status::Ok)return v.status;
        if(!v.rotation||v.tail||v.needsManifest||!actual||!actual->finalRoot||
           !v.root||v.root->transaction()!=witness.tx||actual->finalRoot->transaction()!=witness.tx||
           W::rootHash(*actual->finalRoot)!=witness.root||v.requests.empty()||
           actual->id!=v.requests.back().activation||
           !W::validPrior(*actual->finalRoot,identity_))return Status::Conflict;
        live_=actual->finalRoot;published_=actual;admitted_=true;return Status::Ok;
    }
    std::optional<RotationPin> prepareRotation(P::Access a,const J::BoundLease& actual,const Receipt& witness,
                                               const RetentionLease& lease){
        if(!lease||!lease->matches(identity_)||!matchesPublished(a,actual)||transition_)return {};
        return journal_.prepareRotation(a,actual,witness);
    }
    // Exact pin is independently persisted by the trusted server caller.
    Status commitRotation(P::Access a,const J::BoundLease& actual,const RotationPin& pinned,
                          const RetentionLease& lease,RotationFault fault=RotationFault::None,const RotationStop& stop={}){
        if(!lease||!lease->matches(identity_)||!matchesPublished(a,actual)||transition_)return Status::Denied;
        auto s=journal_.commitRotation(a,actual,pinned,fault,stop);
        if(s==Status::Io||s==Status::Interrupted||s==Status::Corrupt)poisoned_=true;
        return s;
    }
    Status pruneRotation(P::Access a,const J::BoundLease& actual,const Receipt& witness,const RetentionLease& lease){
        if(!lease||!lease->matches(identity_)||!matchesPublished(a,actual)||transition_)return Status::Denied;
        auto s=journal_.pruneRotation(a,witness,RotationFault::None,{});
        if(s==Status::Io||s==Status::Corrupt)poisoned_=true;
        return s;
    }
    // Only a genuinely new, empty journal may be admitted without a witness.
    Status startNew(P::Access a,const J::Root& actualAnchor){
        if(!allowed(a))return Status::Denied;
        if(admitted_||poisoned_||transition_)return Status::NotReady;
        auto v=journal_.recover(a);
        if(v.status!=Status::Ok)return v.status;
        if(!actualAnchor||v.root!=actualAnchor||v.root->transaction()||v.tail||v.needsManifest)return Status::Conflict;
        live_=actualAnchor;admitted_=true;return Status::Ok;
    }
    // Explicit recovery of an interrupted INITIAL preparation when the trusted
    // owner knows no committed or acknowledged head exists. Never clears a commit.
    Status repairEmpty(P::Access a,const J::Root& actualAnchor){
        if(!allowed(a))return Status::Denied;
        if(admitted_||poisoned_)return Status::NotReady;
        auto v=journal_.recover(a);
        if(v.status!=Status::Ok)return v.status;
        if(!actualAnchor||v.root!=actualAnchor||v.root->transaction()||v.needsManifest)return Status::Conflict;
        return v.tail?journal_.abort(a):Status::Ok;
    }
    // Repair only terminal uncommitted bytes / missing manifest, after comparing
    // an independently trusted acknowledged receipt. No truncation of committed WAL.
    Status repair(P::Access a,const Receipt& witness){
        if(!allowed(a))return Status::Denied;
        if(admitted_||poisoned_)return Status::NotReady;
        auto v=journal_.recover(a,&witness);
        if(v.status!=Status::Ok)return v.status;
        if(v.tail)return journal_.abort(a);
        if(v.needsManifest)return journal_.finishCheckpoint(a);
        return Status::Ok;
    }
    // actualRoot is supplied by the single existing field authority AFTER its
    // native restore. This method does NOT install the recovered field/geometry.
    Status confirmRecovered(P::Access a,const Receipt& witness,const J::Root& actualRoot){
        if(!allowed(a))return Status::Denied;
        if(admitted_||poisoned_||transition_)return Status::NotReady;
        auto v=journal_.recover(a,&witness);
        if(v.status!=Status::Ok)return v.status;
        if(v.rotation||v.tail||v.needsManifest||!actualRoot||actualRoot->transaction()!=v.root->transaction()||
           !W::validPrior(*actualRoot,identity_)||W::rootHash(*actualRoot)!=W::rootHash(*v.root))return Status::Conflict;
        live_=actualRoot;admitted_=true;return Status::Ok;
    }
    // Recovery admission is explicit: an external acknowledged receipt OR a
    // trusted supervisor independently establishing that no ACK was issued.
    // The local WAL head itself is not evidence that no newer ACK was lost.
    Status beginReplay(P::Access a,const J::Root& actualAnchor,const Receipt* witness,
                       bool independentlyKnownNoAck=false){
        if(!allowed(a))return Status::Denied;
        if(admitted_||poisoned_||transition_)return Status::NotReady;
        if(actualAnchor!=anchor_||!actualAnchor||bool(witness)==independentlyKnownNoAck)return Status::Invalid;
        auto v=journal_.recover(a,witness);
        if(v.status!=Status::Ok)return v.status;
        if(v.tail){
            auto s=journal_.abort(a);if(s!=Status::Ok)return s;
        }
        if(v.needsManifest){
            auto s=journal_.finishCheckpoint(a);if(s!=Status::Ok)return s;
        }
        v=journal_.recover(a,witness);
        if(v.status!=Status::Ok)return v.status;
        if(!v.root||v.tail||v.needsManifest)return Status::Corrupt;
        if(v.rotation)return Status::NotReady; // explicit native checkpoint install required
        if(v.root->transaction())replayHead_=Receipt{v.root->transaction(),v.lastRecord,W::rootHash(*v.root),v.ledger};
        live_=actualAnchor;admitted_=true;return Status::Ok;
    }
    std::optional<ReplayRecord> nextReplay(P::Access a)const{
        if(!allowed(a)||!admitted_||poisoned_||pending_||!replayHead_)return {};
        return journal_.readCommitted(a,live_,replayLedger_,*replayHead_,replayRecord_);
    }
    bool replaying()const noexcept{return std::this_thread::get_id()==thread_&&replayHead_.has_value();}
    bool matchesPublished(P::Access a,const J::BoundLease& b)const noexcept{
        return allowed(a)&&readyForAdmission()&&b&&b->finalRoot&&b->finalRoot==live_&&published_.lock()==b&&
            b->id.content.nextTx==live_->transaction();
    }
    bool readyForAdmission()const noexcept{
        return std::this_thread::get_id()==thread_&&admitted_&&!poisoned_&&!pending_&&!replayHead_;
    }
    // Exact permit + actual immutable bound, after all fallible native preparation.
    // Success is DURABLE, not a gameplay commit/ACK permit. Native CAS is separate.
    Status persist(P::Access a,const J::CommitPermit& permit,const J::BoundLease& bound,Receipt& out){
        out={};
        if(!allowed(a))return Status::Denied;
        if(!permit.live()||!permit.serial()||!bound||permit.id()!=bound->id||
           !bound->source||permit.oldRoot()!=bound->source->base)return Status::Invalid;
        return persistBound(a,permit.oldRoot(),bound,out);
    }
    // Portable test seam / trusted local owner; never exposed through UE/RPC.
    Status persistBound(P::Access a,const J::Root& actualPrior,const J::BoundLease& bound,Receipt& out,
                        Fault fault=Fault::None,const Stop& stop={},const std::optional<RequestMetadata>& metadata={}){
        out={};
        if(!allowed(a))return Status::Denied;
        if(!admitted_||poisoned_||pending_)return Status::NotReady;
        if(!actualPrior||actualPrior!=live_||!bound||!bound->source||bound->source->base!=actualPrior||
           !bound->finalRoot||bound->finalRoot->transaction()!=actualPrior->transaction()+1)return Status::Conflict;
        if(replayHead_){
            auto record=nextReplay(a);
            auto actual=record?encode(bound,identity_,record->metadata,replayRecord_):std::optional<Bytes>{};
            if(fault!=Fault::None||metadata||!record||!actual||bound->id!=record->bound->id||
               W::hash(*actual)!=record->receipt.record||
               W::rootHash(*bound->finalRoot)!=record->receipt.root){
                poisoned_=true;return Status::Conflict;
            }
            out=record->receipt;pending_=bound;pendingReceipt_=out;pendingMetadata_=record->metadata;return Status::Ok;
        }
        auto status=journal_.append(a,actualPrior,bound,out,fault,stop,metadata);
        if((status==Status::Ok||status==Status::Duplicate)&&out.tx==bound->finalRoot->transaction()&&
           out.root==W::rootHash(*bound->finalRoot)){
            pending_=bound;pendingReceipt_=out;pendingMetadata_=metadata;return Status::Ok;
        }
        // An I/O error can mean a commit marker reached disk without a response.
        // Never allow another live transaction until cold recovery reconciles it.
        if(status==Status::Io||status==Status::Interrupted||status==Status::Corrupt||
           status==Status::NotReady||status==Status::Duplicate||status==Status::Ok)poisoned_=true;
        out={};return status==Status::Ok?Status::Conflict:status;
    }
    std::optional<RequestMetadata> pendingRequestMetadata(P::Access a)const noexcept{
        return allowed(a)&&pending_?pendingMetadata_:std::nullopt;
    }
    // Must run after the existing authority's successful CAS and publication;
    // caller may ACK only after this returns Ok. Exact pointer, no digest-only CAS.
    Status observePublished(P::Access a,const J::BoundLease& actual,const J::Root& actualRoot,const Receipt& receipt){
        if(!allowed(a))return Status::Denied;
        if(!admitted_||poisoned_||!pending_)return Status::NotReady;
        if(actual!=pending_||actualRoot!=pending_->finalRoot||receipt!=pendingReceipt_){
            poisoned_=true;return Status::Conflict;
        }
        if(replayHead_){
            replayLedger_=receipt.ledger;replayRecord_=receipt.record;
            if(receipt.tx==replayHead_->tx){
                if(receipt!=*replayHead_){poisoned_=true;return Status::Conflict;}
                replayHead_.reset();
            }
        }
        live_=actualRoot;published_=actual;pending_.reset();pendingReceipt_={};pendingMetadata_.reset();return Status::Ok;
    }
    void poison()noexcept{if(std::this_thread::get_id()==thread_)poisoned_=true;}
    bool needsColdRecovery()const noexcept{return std::this_thread::get_id()!=thread_||poisoned_||bool(pending_)||bool(replayHead_);}
};
} // namespace pwg::field::a2::f5
