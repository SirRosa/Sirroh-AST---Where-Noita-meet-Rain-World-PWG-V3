#pragma once
#include "WorldField/J3FieldWireA.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/GP050/R3ToolClock.h"

// Client-only facade over the existing J1 owner. Exactly one Lifecycle and
// FieldStore, no public mutable store or authority submit method. D5 owns
// authenticated receive, worker scheduling, coordinator permit/ready set,
// physics/history staging and measured viewport gate.
namespace pwg::field::a2 {
class J3ReplicaOwner final {
    using Code=j1::Code;
    using Lease=J3FieldCodec::Lease;
    struct Pending {
        Lease verified;
        j1::Root expected;
        Prepared prepared;
        std::map<Key,Entry> entries;
        uint64_t serial=0;
        bool attempted=false;
        std::chrono::steady_clock::time_point deadline;
    };
    std::unique_ptr<J1FieldOwner> owner_;
    std::optional<Pending> pending_;
    j1::Digest packet_{};
    uint64_t lastSerial_=0;
    bool poisoned_=false;
    // Minted only by the actual successful R3 checkpoint CAS. The
    // historical BoundLease remains immutable; retain fresh clock identity.
    std::optional<j1::CheckpointStamp> checkpointClock_;
    // Initial proof identity is weak until stage has charged the full lease.
    std::weak_ptr<const J3FieldCodec::Verified> initial_;
    explicit J3ReplicaOwner(std::unique_ptr<J1FieldOwner> owner,Lease initial):
        owner_(std::move(owner)),initial_(std::move(initial)){}
    bool permit(const j1::CommitPermit& p)const noexcept{
        return pending_&&p.live()&&p.serial()&&p.oldRoot()==pending_->expected&&
            p.oldRoot()==owner_->field_->read()&&p.id()==pending_->verified->bound()->id;
    }
    bool track(const j1::Root& root){
        if(!root)return false;
        for(const auto& item:owner_->field_->roots_)if(item.weak.lock()==root)return true;
        return owner_->trackRoot(root);
    }
    bool expired()const noexcept{return pending_&&std::chrono::steady_clock::now()>=pending_->deadline;}
public:
    static std::unique_ptr<J3ReplicaOwner> create(const Lease& first,bool portableMock=false,Budget budget={},ActiveSet active=ActiveSet::legacy()){
        try{
            if(!first||first->kind()!=j3wire::Kind::Snapshot||first->expectedLocal()||
               !first->bound()||!first->bound()->source||!first->bound()->source->base||
               budget.records<active.resident().size()||budget.roots<3||budget.outputBytes<=24*1024*1024||
               !budget.rootBytes||!budget.inputBytes||!budget.jobs||!budget.running||
               budget.running>budget.jobs)return {};
            // This authentic prior proof is NOT an admitted committed root.
            // There is no gameplay root until first coordinated CAS, and no
            // synthetic tx0 for a late join. Initialize the sole store once.
            if(first->wireVersion()!=j3wire::version(active)||!admitContent(first->bound()->source,active))return {};
            const auto root=first->bound()->source->base;
            if(!active.acceptsRoot(*root,first->bound()->id.content.request.fieldEpoch))return {};
            const size_t bytes=rootCharge(*root);
            if(bytes>budget.rootBytes)return {};
            const auto l=active.fieldLimits();
            auto store=std::unique_ptr<FieldStore>(new FieldStore(root,l));
            auto lifecycle=std::unique_ptr<Lifecycle>(new Lifecycle(std::move(store),l,budget));
            lifecycle->roots_.push_back({root,bytes});
            for(const auto& item:root->chunks()){
                Entry e;e.expected=item.second->stamp();e.state=State::DataReady;
                lifecycle->entries_.emplace(item.first,e);
            }
            const auto& id=first->bound()->id.content;
            auto owner=std::unique_ptr<J1FieldOwner>(new J1FieldOwner(std::move(lifecycle),id.request.fieldEpoch,
                [](std::function<void()>){return false;},portableMock,10000,active));
            owner->domainEpoch_=id.request.domainEpoch;owner->origin_=id.origin;
            return std::unique_ptr<J3ReplicaOwner>(new J3ReplicaOwner(std::move(owner),first));
        }catch(...){return {};}
    }
    bool healthy()const noexcept{return owner_->onOwner()&&!poisoned_;}
    std::optional<j1::FieldAccounting> accounting()const noexcept{
        if(!healthy())return {};
        auto out=owner_->accounting();
        if(out)out->pending=pending_?1:0;
        return out;
    }
    j1::Root committedRoot()const noexcept{
        return healthy()&&owner_->active_?owner_->field_->read():j1::Root{};
    }
    j1::BoundLease activeBound()const noexcept{return healthy()?owner_->active_:j1::BoundLease{};}
    j1::BoundLease stagedBound()const noexcept{return healthy()&&pending_?pending_->verified->bound():j1::BoundLease{};}
    j1::Root expectedLocal()const noexcept{return healthy()&&pending_?pending_->expected:j1::Root{};}
    // Bounded exact retransmission check before decode; caller still checks
    // authenticated envelope/generation. Different bytes for same revision
    // go through decoder/identity checks and cannot replace current root.
    bool duplicate(std::span<const uint8_t> bytes)const noexcept{
        return healthy()&&owner_->active_&&bytes.size()<=j3wire::messageLimit(owner_->activeSet_)&&j3wire::hash(bytes)==packet_;
    }
    // Header-only pre-admission; complete message is required. Actual framing
    // and authenticated recipient/generation validation belong to D5. No
    // hash of unseen forward message until the bounded decode worker.
    Code inspect(std::span<const uint8_t> bytes)const noexcept{
        if(!healthy())return Code::Poisoned;
        if(bytes.size()>j3wire::messageLimit(owner_->activeSet_))return Code::Backpressure;
        if(bytes.size()<228)return Code::Invalid;
        j3wire::Reader r{bytes};
        if(r.u(4)!=0x33465750u||r.u(2)!=j3wire::version(owner_->activeSet_))return Code::Invalid;
        const auto kind=j3wire::Kind(uint8_t(r.u(1)));
        if((kind!=j3wire::Kind::Snapshot&&kind!=j3wire::Kind::Delta)||r.u(1))return Code::Invalid;
        const auto a=j3wire::activation(r);const auto& c=a.content;
        if(!r.ok||c.request.world!=owner_->field_->read()->config().world||
           c.request.fieldEpoch!=owner_->fieldEpoch_||c.request.domainEpoch!=owner_->domainEpoch_||
           c.origin!=owner_->origin_)return Code::Invalid;
        if(owner_->active_){
            const auto& old=owner_->active_->id.content;
            if(c.nextTx<old.nextTx)return Code::Stale;
            if(c.nextTx==old.nextTx)return duplicate(bytes)?Code::DuplicateCommitted:Code::Conflict;
        }
        if(pending_){
            if(c.nextTx==pending_->verified->bound()->id.content.nextTx)
                return j3wire::hash(bytes)==pending_->verified->packetHash()?Code::Pending:Code::Conflict;
            return Code::Busy;
        }
        return Code::Ok;
    }
    Code stage(const Lease& verified){
        try{
            if(!healthy())return Code::Poisoned;
            if(!verified||!verified->bound()||verified->wireVersion()!=j3wire::version(owner_->activeSet_)||
               !admitContent(verified->bound()->source,owner_->activeSet_))return Code::Invalid;
            if(owner_->active_&&verified->bound()->id==owner_->active_->id)
                return verified->packetHash()==packet_?Code::DuplicateCommitted:Code::Conflict;
            if(pending_){
                if(expired()&&!pending_->serial)pending_.reset();
                else return pending_->verified->packetHash()==verified->packetHash()?Code::Pending:Code::Busy;
            }
            const auto& b=verified->bound();const auto& c=b->source;const auto& id=b->id.content;
            const auto local=owner_->field_->read();
            if(!c||!b->finalRoot||!c->base||!c->unboundPreview||
               id.request.fieldEpoch!=owner_->fieldEpoch_||id.request.domainEpoch!=owner_->domainEpoch_||
               id.origin!=owner_->origin_||id.request.world!=local->config().world)return Code::Invalid;
            if(owner_->active_){
                const auto& old=owner_->active_->id.content;
                if(verified->expectedLocal()!=local||id.nextTx<=old.nextTx||
                   id.job<=old.job||id.geometryRevision<=old.geometryRevision||
                   id.request.id<=old.request.id||b->id.activationTick<=owner_->active_->id.activationTick||
                   !pwg::gp050::fresh::replicaNativeSuccessor(owner_->active_->id,b->id,
                       checkpointClock_?&*checkpointClock_:nullptr))return Code::Stale;
                if(verified->kind()==j3wire::Kind::Delta&&c->base!=local)return Code::Stale;
            }else if(verified!=initial_.lock()||verified->expectedLocal()||local!=c->base)return Code::Stale;
            // Conservative lease charges, including detached prior proof and
            // actual local root. External readers must retain charged leases,
            // not unmetered individual chunk/contour aliases.
            const bool known=std::any_of(owner_->contents_.begin(),owner_->contents_.end(),
                [&](const auto& entry){return entry.weak.lock()==c;});
            if((!known&&c->chargedBytes>owner_->availableContent())||
               !track(c->base)||!track(c->unboundPreview)||!track(b->finalRoot))return Code::Backpressure;
            if(!known)owner_->contents_.reserve(owner_->contents_.size()+1);
            auto entries=owner_->field_->entries_;
            for(const auto& [key,ch]:b->finalRoot->chunks()){
                auto at=entries.find(key);if(at==entries.end()||at->second.retiring||at->second.generation)return Code::Stale;
                at->second.expected=ch->stamp();at->second.state=b->finalRoot->derivedReady(key)?State::Active:State::DataReady;
            }
            Pending next;next.verified=verified;next.expected=local;next.entries=std::move(entries);
            // Prepared is created ONLY from opaque validated decode output.
            // Its base is real local expected root, not historical proof.
            next.prepared.base_=local;next.prepared.next_=b->finalRoot;
            next.prepared.owner_=owner_->field_->store_.get();
            next.deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            if(!known)owner_->contents_.push_back({c,c->chargedBytes});
            pending_.emplace(std::move(next));return Code::Ok;
        }catch(const std::bad_alloc&){return Code::Backpressure;}
        catch(...){return Code::Invalid;}
    }
    Code seal(const j1::CommitPermit& p,const j1::ReadySet& ready)noexcept{
        if(!healthy())return Code::Poisoned;
        if(!permit(p)||expired()||pending_->attempted)return Code::NotReady;
        const auto& b=pending_->verified->bound();
        if(!owner_->receiptsMatch(p,b,ready))return Code::NotReady;
        if(pending_->serial)return pending_->serial==p.serial()?Code::Ok:Code::Conflict;
        if(p.serial()<=lastSerial_)return Code::Stale;
        pending_->serial=p.serial();lastSerial_=p.serial();return Code::Ok;
    }
    // Exactly one CAS, last fallible step. D5 must have staged the exact
    // replacement physics/history/renderer and keep all gameplay readers
    // closed across this call and its own no-fail finalization.
    Code commit(const j1::CommitPermit& p)noexcept{
        if(!healthy())return Code::Poisoned;
        if(!permit(p)||expired()||!pending_->serial||pending_->serial!=p.serial()||pending_->attempted)return Code::NotReady;
        pending_->attempted=true;
        const auto result=owner_->field_->store_->commit(pending_->prepared,p.id().activationTick);
        if(result!=PublishError::None){
            if(owner_->field_->read()!=pending_->expected)poisoned_=true;
            return Code::Conflict;
        }
        owner_->field_->entries_.swap(pending_->entries);
        owner_->active_=pending_->verified->bound();
        checkpointClock_.reset(); // first fresh successor committed; ordinary clock thereafter
        packet_=pending_->verified->packetHash();initial_.reset();pending_.reset();
        return Code::Ok;
    }
    // Separate first R3 dormant CAS. The verified historical lease stays
    // immutable; the actual fresh-domain terrain proof is not an ordinary
    // old-domain mutation ReadySet. Only ReplicaDomain mints this permit.
    Code commitCheckpoint(const j1::CheckpointPermit& p,const j1::ReadySet& ready)noexcept{
        if(!healthy())return Code::Poisoned;
        if(!pending_||expired()||pending_->attempted||pending_->serial||owner_->active_||
           !p.live()||!p.serial()||p.serial()<=lastSerial_||p.oldRoot()!=pending_->expected||
           p.oldRoot()!=owner_->field_->read()||p.archived()!=pending_->verified->bound()||
           pending_->verified!=initial_.lock()||pending_->verified->expectedLocal()||
           pending_->verified->kind()!=j3wire::Kind::Snapshot)return Code::NotReady;
        const auto& b=p.archived();const auto& live=p.stamp();
        if(!b||!b->source||!b->finalRoot||b->id.content.nextTx<=2||
           live.domainEpoch<=owner_->domainEpoch_||live.domainTick<=b->finalRoot->tick()||
           live.nativeFrame<0||live.nativeFrame>=INT32_MAX)return Code::Invalid;
        const auto& c=*b->source;const auto& r=ready.render();const auto& ph=ready.physics();const auto& tr=ready.traversal();
        const bool evidence=r.evidence==j1::RenderEvidence::ResourcesReady||
            (owner_->portableMock_&&r.evidence==j1::RenderEvidence::PortableMock);
        if(!ready.preparedForCAS()||ready.bound()!=b||r.bound!=b||ph.bound!=b||tr.bound!=b||
           r.permitSerial!=p.serial()||ph.permitSerial!=p.serial()||tr.permitSerial!=p.serial()||
           !evidence||!r.resourceGeneration||r.ownerCount!=c.owners.size()||
           ph.worldEpoch!=live.domainEpoch||!ph.topologyRevision||ph.colliderCount!=c.totalRuns||
           ph.recordCount!=ph.colliderCount||tr.supportCount!=c.totalRuns||tr.invalidatedCount)return Code::NotReady;
        pending_->attempted=true;
        const auto result=owner_->field_->store_->commit(pending_->prepared,b->finalRoot->tick());
        if(result!=PublishError::None){
            if(owner_->field_->read()!=pending_->expected)poisoned_=true;
            return Code::Conflict;
        }
        owner_->field_->entries_.swap(pending_->entries);
        owner_->active_=b;owner_->domainEpoch_=live.domainEpoch;
        checkpointClock_=live;
        packet_=pending_->verified->packetHash();lastSerial_=p.serial();initial_.reset();pending_.reset();
        return Code::Ok;
    }
    void discard()noexcept{if(healthy())pending_.reset();}
    // Read the verified pending canonical feature, never a published
    // gameplay root. The current base and pending lease must still agree.
    bool resolveStagedFeature(const j1::BoundLease& b,const j1::FeatureKey& f,Run& out)const noexcept{
        return healthy()&&pending_&&!expired()&&!pending_->attempted&&b&&
            b==pending_->verified->bound()&&pending_->expected==owner_->field_->read()&&
            owner_->resolveAt(b->finalRoot,f,out);
    }
    bool resolveFeature(const j1::Root& r,const j1::FeatureKey& f,Run& out)const noexcept{
        return healthy()&&owner_->resolveFeature(r,f,out);
    }
};
} // namespace pwg::field::a2
