#pragma once
#include "WorldField/Persistence/F5Journal.h"

namespace pwg::field::a2::f5 {
// Owner-thread protocol. No world, transport, solver, or authority is created.
// Native caller must independently verify game thread + authoritative GameMode.
// Never call the portable entry points from a client RPC.
class DurableOwner final {
    const W::Identity identity_;
    Journal journal_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool allowed(P::Access a)const noexcept{return a==P::Access::ServerInternal&&std::this_thread::get_id()==thread_;}
    J::Root live_;
    J::BoundLease pending_;
    Receipt pendingReceipt_{};
    bool admitted_=false,poisoned_=false;
public:
    DurableOwner(fs::path dir,P::PhysicalPolicy policy,W::Identity identity,J::Root anchor,bool enabled):
        identity_(identity),journal_(std::move(dir),std::move(policy),std::move(identity),std::move(anchor),enabled){}
    DurableOwner(const DurableOwner&)=delete;
    DurableOwner& operator=(const DurableOwner&)=delete;
    Recovery inspect(P::Access a,const Receipt* witness=nullptr)const{
        return allowed(a)?journal_.recover(a,witness):Recovery{Status::Denied};
    }
    // Only a genuinely new, empty journal may be admitted without a witness.
    Status startNew(P::Access a,const J::Root& actualAnchor){
        if(!allowed(a))return Status::Denied;
        if(admitted_||poisoned_)return Status::NotReady;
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
        if(admitted_||poisoned_)return Status::NotReady;
        auto v=journal_.recover(a,&witness);
        if(v.status!=Status::Ok)return v.status;
        if(v.tail||v.needsManifest||!actualRoot||actualRoot->transaction()!=v.root->transaction()||
           !W::validPrior(*actualRoot,identity_)||W::rootHash(*actualRoot)!=W::rootHash(*v.root))return Status::Conflict;
        live_=actualRoot;admitted_=true;return Status::Ok;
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
                        Fault fault=Fault::None,const Stop& stop={}){
        out={};
        if(!allowed(a))return Status::Denied;
        if(!admitted_||poisoned_||pending_)return Status::NotReady;
        if(!actualPrior||actualPrior!=live_||!bound||!bound->source||bound->source->base!=actualPrior||
           !bound->finalRoot||bound->finalRoot->transaction()!=actualPrior->transaction()+1)return Status::Conflict;
        auto status=journal_.append(a,actualPrior,bound,out,fault,stop);
        if((status==Status::Ok||status==Status::Duplicate)&&out.tx==bound->finalRoot->transaction()&&
           out.root==W::rootHash(*bound->finalRoot)){
            pending_=bound;pendingReceipt_=out;return Status::Ok;
        }
        // An I/O error can mean a commit marker reached disk without a response.
        // Never allow another live transaction until cold recovery reconciles it.
        if(status==Status::Io||status==Status::Interrupted||status==Status::Corrupt||
           status==Status::NotReady||status==Status::Duplicate||status==Status::Ok)poisoned_=true;
        out={};return status==Status::Ok?Status::Conflict:status;
    }
    // Must run after the existing authority's successful CAS and publication;
    // caller may ACK only after this returns Ok. Exact pointer, no digest-only CAS.
    Status observePublished(P::Access a,const J::BoundLease& actual,const J::Root& actualRoot,const Receipt& receipt){
        if(!allowed(a))return Status::Denied;
        if(!admitted_||poisoned_||!pending_)return Status::NotReady;
        if(actual!=pending_||actualRoot!=pending_->finalRoot||receipt!=pendingReceipt_){
            poisoned_=true;return Status::Conflict;
        }
        live_=actualRoot;pending_.reset();pendingReceipt_={};return Status::Ok;
    }
    void poison()noexcept{if(std::this_thread::get_id()==thread_)poisoned_=true;}
    bool needsColdRecovery()const noexcept{return std::this_thread::get_id()!=thread_||poisoned_||bool(pending_);}
};
} // namespace pwg::field::a2::f5
