#pragma once
#include "WorldField/Persistence/F5CommitHooks.h"
#include <atomic>
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>
namespace pwg::field::a2::f5 {
// Exactly one long-lived I/O owner. The game-thread gate never touches
// filesystem, locks or waits in before()/published()/abandoned().
// Construction, startup inspection, cold replay reading and shutdown occur
// outside the active fixed-step callback. No UE objects cross the worker.
class AsyncCommitGate final : public ICommitGate {
    using Clock=std::chrono::steady_clock;
    const std::thread::id thread_=std::this_thread::get_id();
    const uint64_t lead_;
    const bool generalizedMaterials_;
    const bool checkpointMode_;
    const std::shared_ptr<const DomainBoundaryPolicy> checkpointPlan_;
    const std::shared_ptr<RetentionFence> retention_;
    RotationTrustRecord rotationTrust_;
    std::optional<RequestMetadata> nextMetadata_;
    const std::chrono::milliseconds faultDelay_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::function<void(DurableOwner&)> task_;
    bool stopping_=false;
    std::thread worker_;
    struct Job {
        J::BoundLease bound;
        Receipt receipt{};
        std::optional<RequestMetadata> metadata;
        Status status=Status::NotReady;
        uint64_t ioMicros=0;IoMetrics metrics{};
        bool replaying=false;
        std::optional<ReplayRecord> next;
        std::atomic<int> phase{0}; // 0 writing, 1 durable, 2 observed, 3 error
        std::atomic<int> signal{0}; // 0 waiting, 1 publish, -1 abandon
        explicit Job(J::BoundLease b):bound(std::move(b)){}
    };
    std::shared_ptr<Job> job_;
    struct RotationWork {
        J::BoundLease bound;
        Receipt witness;
        RetentionLease lease;
        std::optional<RotationPin> pin;
        std::optional<RotationTrustRecord> stagedTrust;
        Status status=Status::NotReady;
        // 0 prepare running, 1 prepared, 2 commit running, 3 complete, 4 awaiting ACTIVE pin.
        std::atomic<int> phase{0};
    };
    std::shared_ptr<RotationWork> rotation_;
    struct CompactedInstall {
        J::BoundLease bound;
        Receipt witness;
        std::optional<RequestMetadata> metadata;
        Status status=Status::NotReady;
        std::atomic<bool> done{false};
    };
    std::shared_ptr<CompactedInstall> compactedInstall_;
    mutable J::BoundLease compactedCandidate_;
    mutable std::optional<Receipt> compactedWitness_;
    struct ColdOpen {
        Recovery recovered{Status::NotReady};
        std::optional<ReplayRecord> next;
        std::atomic<bool> done{false};
    };
    std::shared_ptr<ColdOpen> coldOpen_;
    // Separate from the historical replay queue. Readiness is false until
    // the owner has confirmed the actual installed checkpoint root.
    struct CheckpointOpen {
        Receipt witness;
        Recovery recovered{Status::NotReady};
        std::atomic<bool> done{false};
    };
    struct CheckpointInstall {
        Status status=Status::NotReady;
        std::atomic<bool> done{false};
    };
    std::shared_ptr<CheckpointOpen> checkpointOpen_;
    std::shared_ptr<CheckpointInstall> checkpointInstall_;
    std::optional<Receipt> checkpointWitness_;
    J::BoundLease checkpointBound_;
    std::optional<ReplayRecord> replayNext_;
    bool cachedReplay_=false;
    J::BoundLease last_;
    Receipt lastReceipt_{};
    std::optional<RequestMetadata> lastMetadata_;
    uint64_t lastMicros_=0;IoMetrics lastMetrics_{};
    bool started_=false,replay_=false,poisoned_=false,cutover_=false,recoveredHead_=false;
    bool owner()const noexcept{return std::this_thread::get_id()==thread_;}
    bool enqueue(std::function<void(DurableOwner&)> task){
        std::lock_guard lock(mutex_);
        if(stopping_||task_)return false;
        task_=std::move(task);cv_.notify_one();return true;
    }
    template<class F> auto cold(F f)const{
        using R=std::invoke_result_t<F,DurableOwner&>;
        auto work=std::make_shared<std::packaged_task<R(DurableOwner&)>>(std::move(f));
        auto future=work->get_future();
        if(!const_cast<AsyncCommitGate*>(this)->enqueue([work](DurableOwner& o){(*work)(o);}))
            throw std::runtime_error("F5 worker queue");
        return future.get(); // explicitly cold startup / recovery diagnostic only
    }
public:
    AsyncCommitGate(fs::path dir,P::PhysicalPolicy policy,W::Identity identity,J::Root anchor,
                    uint64_t leadTicks,std::chrono::milliseconds testDelay={},
                    std::shared_ptr<const DomainBoundaryPolicy> transition={},RotationTrustRecord rotations={}):
        lead_(leadTicks),generalizedMaterials_(identity.generalizedMaterials),checkpointMode_(bool(transition)),
        checkpointPlan_(transition),retention_(generalizedMaterials_?std::make_shared<RetentionFence>(identity):nullptr),
        rotationTrust_(rotations),faultDelay_(testDelay){
        if(!lead_||lead_>uint64_t(INT32_MAX)||faultDelay_.count()<0)throw std::invalid_argument("F5 lead");
        if((!rotations.generation&&(rotations.pins.active||rotations.pins.prepared))||
           (rotations.generation&&!generalizedMaterials_)||!validRotationTrust(rotations.pins,identity))
            throw std::invalid_argument("F5 rotation trust");
        worker_=std::thread([this,dir=std::move(dir),policy=std::move(policy),identity=std::move(identity),anchor=std::move(anchor),transition=std::move(transition),rotations=std::move(rotations)]()mutable{
            DurableOwner o(std::move(dir),std::move(policy),std::move(identity),std::move(anchor),true,std::move(transition),std::move(rotations.pins));
            for(;;){
                std::function<void(DurableOwner&)> f;
                {
                    std::unique_lock lock(mutex_);cv_.wait(lock,[&]{return stopping_||bool(task_);});
                    if(stopping_&&!task_)break;
                    f=std::move(task_);task_={};
                }
                f(o);
            }
        });
    }
    ~AsyncCommitGate()override{
        abandoned();
        {std::lock_guard lock(mutex_);stopping_=true;}
        cv_.notify_one();if(worker_.joinable())worker_.join(); // teardown only
    }
    // R4 maintenance is queued on the ONE existing F5 worker.
    // MAIN must gate new mutation admission while rotationPending() is true;
    // ordinary movement and the already-published receipt remain available.
    // Existing native owner passes this same instance to ALL J1/J2
    // capture/transfer consumers, not a local replacement fence.
    std::shared_ptr<RetentionFence> retentionFence()const noexcept{
        return owner()&&!checkpointMode_?retention_:nullptr;
    }
    bool rotationPending()const noexcept{return owner()&&bool(rotation_);}
    bool rotationTrustUnresolved()const noexcept{return !owner()||bool(rotationTrust_.pins.prepared);}
    bool queueRotationPrepare(P::Access a,const J::BoundLease& active,const Receipt& witness,RetentionLease lease){
        if(!owner()||a!=P::Access::ServerInternal||!generalizedMaterials_||checkpointMode_||
           !readyForAdmission()||job_||rotation_||rotationTrustUnresolved()||nextMetadata_||!retention_||!retention_->owns(lease)||
           !active||last_!=active||lastReceipt_!=witness)return false;
        auto work=std::make_shared<RotationWork>();work->bound=active;work->witness=witness;work->lease=std::move(lease);
        if(!enqueue([work,a](DurableOwner& o){
            try{work->pin=o.prepareRotation(a,work->bound,work->witness,work->lease);
                work->status=work->pin?Status::Ok:Status::NotReady;}
            catch(...){work->status=Status::Io;}
            work->phase.store(1,std::memory_order_release);
        }))return false;
        rotation_=std::move(work);return true;
    }
    struct RotationPrepared {Status status;std::optional<RotationPin> pin;};
    std::optional<RotationPrepared> pollRotationPrepared()const{
        if(!owner()||!rotation_||rotation_->phase.load(std::memory_order_acquire)!=1)return {};
        return RotationPrepared{rotation_->status,rotation_->pin};
    }
    // Cancel ONLY before the replacement marker may become durable.
    bool cancelRotation()noexcept{
        if(!owner()||!rotation_||rotation_->stagedTrust||rotation_->phase.load(std::memory_order_acquire)!=1)return false;
        rotation_->lease.reset();rotation_.reset();return true;
    }
    // The local trusted supervisor has already durably persisted PREPARED
    // using the canonical external trust format and exact next generation.
    // No disk-derived or network receipt authorizes this call.
    bool queueRotationCommit(P::Access a,const RotationTrustRecord& independentlyPersisted){
        if(!owner()||a!=P::Access::ServerInternal||poisoned_||!rotation_||
           rotation_->phase.load(std::memory_order_acquire)!=1||!rotation_->pin||
           rotationTrust_.generation>=UINT64_MAX-1||rotationTrustUnresolved()||
           independentlyPersisted.generation!=rotationTrust_.generation+1||
           independentlyPersisted.pins.active!=rotationTrust_.pins.active||
           independentlyPersisted.pins.prepared!=rotation_->pin||
           (rotation_->stagedTrust&&*rotation_->stagedTrust!=independentlyPersisted))return false;
        auto work=rotation_;work->stagedTrust=independentlyPersisted;
        const auto pin=*work->pin;
        work->phase.store(2,std::memory_order_release);
        if(!enqueue([work,a,pin](DurableOwner& o){
            try{work->status=o.commitRotation(a,work->bound,pin,work->lease);}
            catch(...){o.poison();work->status=Status::Io;}
            work->phase.store(3,std::memory_order_release);
        })){work->phase.store(1,std::memory_order_release);return false;}
        return true;
    }
    bool queueRotationPrune(P::Access a,const J::BoundLease& active,const Receipt& witness,RetentionLease lease){
        if(!owner()||a!=P::Access::ServerInternal||!generalizedMaterials_||checkpointMode_||
           !readyForAdmission()||job_||rotation_||rotationTrustUnresolved()||nextMetadata_||!retention_||!retention_->owns(lease)||
           !active||last_!=active||lastReceipt_!=witness)return false;
        auto work=std::make_shared<RotationWork>();work->bound=active;work->witness=witness;work->lease=std::move(lease);
        work->phase.store(2,std::memory_order_release);
        if(!enqueue([work,a](DurableOwner& o){
            try{work->status=o.pruneRotation(a,work->bound,work->witness,work->lease);}
            catch(...){o.poison();work->status=Status::Io;}
            work->phase.store(3,std::memory_order_release);
        }))return false;
        rotation_=std::move(work);return true;
    }
    std::optional<Status> pollRotationCommit(){
        if(!owner()||!rotation_||rotation_->phase.load(std::memory_order_acquire)!=3)return {};
        auto status=rotation_->status;
        if(rotation_->stagedTrust){
            if(status!=Status::Ok)poisoned_=true; // prepared pin remains external; reconcile cold
            rotation_->phase.store(4,std::memory_order_release);
            return status; // hold actual retention fence until ACTIVE is durable
        }
        if(status==Status::Io||status==Status::Interrupted||status==Status::Corrupt)poisoned_=true;
        rotation_->lease.reset();rotation_.reset();return status;
    }
    bool confirmRotationActive(P::Access a,const RotationTrustRecord& independentlyPersisted){
        if(!owner()||a!=P::Access::ServerInternal||poisoned_||!rotation_||
           rotation_->phase.load(std::memory_order_acquire)!=4||rotation_->status!=Status::Ok||
           !rotation_->stagedTrust||!rotation_->pin||
           independentlyPersisted.generation!=rotation_->stagedTrust->generation+1||
           independentlyPersisted.pins.active!=rotation_->pin||independentlyPersisted.pins.prepared)return false;
        rotationTrust_=independentlyPersisted;
        rotation_->lease.reset();rotation_.reset();return true;
    }
    bool compactedReady(const J::BoundLease& actual,const Receipt& witness)const noexcept override{
        return owner()&&!started_&&!poisoned_&&!checkpointMode_&&generalizedMaterials_&&
            !rotationTrustUnresolved()&&!coldOpen_&&!checkpointOpen_&&!checkpointInstall_&&!compactedInstall_&&
            !job_&&!rotation_&&actual&&actual==compactedCandidate_&&compactedWitness_&&*compactedWitness_==witness;
    }
    // Explicit R4 same-domain checkpoint activation seam: only after the
    // existing native owner has installed actual field/physics/render state.
    // This does not substitute for R3 fresh domain installation.
    bool queueCompactedInstall(P::Access a,const Receipt& witness,const J::BoundLease& actual){
        if(!owner()||a!=P::Access::ServerInternal||checkpointMode_||!generalizedMaterials_||
           started_||poisoned_||rotationTrustUnresolved()||coldOpen_||checkpointOpen_||checkpointInstall_||compactedInstall_||job_||rotation_||!actual||actual!=compactedCandidate_||
           !compactedWitness_||*compactedWitness_!=witness)return false;
        auto work=std::make_shared<CompactedInstall>();work->bound=actual;work->witness=witness;
        if(!enqueue([work,a](DurableOwner& o){
            try{auto v=o.inspect(a,&work->witness);
                if(v.status==Status::Ok&&v.rotation&&!v.requests.empty()){
                    work->metadata=v.requests.back().metadata;
                    work->status=o.confirmCompacted(a,work->witness,work->bound);
                }else work->status=Status::Conflict;
            }catch(...){work->status=Status::Io;}
            if(work->status!=Status::Ok)o.poison();
            work->done.store(true,std::memory_order_release);
        }))return false;
        compactedInstall_=std::move(work);return true;
    }
    std::optional<Status> pollCompactedInstall(){
        if(!owner()||!compactedInstall_||!compactedInstall_->done.load(std::memory_order_acquire))return {};
        auto work=std::move(compactedInstall_);compactedCandidate_.reset();compactedWitness_.reset();
        if(work->status!=Status::Ok){poisoned_=true;return work->status;}
        last_=work->bound;lastReceipt_=work->witness;lastMetadata_=work->metadata;
        started_=recoveredHead_=true;return Status::Ok;
    }
    // Same worker and exact ACTIVE head, no blocking game-thread wait.
    bool queueCompactedOpen(P::Access a,Receipt witness){
        if(!owner()||a!=P::Access::ServerInternal||checkpointMode_||!generalizedMaterials_||
           started_||poisoned_||rotationTrustUnresolved()||!rotationTrust_.pins.active||
           rotationTrust_.pins.active->head!=witness||coldOpen_||job_||rotation_||
           checkpointOpen_||checkpointInstall_||compactedInstall_||compactedCandidate_)return false;
        auto j=std::make_shared<CheckpointOpen>();j->witness=witness;
        if(!enqueue([j,a,witness](DurableOwner& o){
            try{
                auto v=o.inspect(a,&witness);
                if(v.status==Status::Ok&&v.root&&v.rotation&&v.rotation->head==witness&&
                   !v.tail&&!v.needsManifest&&v.compactedBound&&v.compactedBound->finalRoot==v.root&&
                   Receipt{v.root->transaction(),v.lastRecord,W::rootHash(*v.root),v.ledger}==witness)
                    j->recovered=std::move(v);
                else j->recovered=Recovery{Status::Conflict};
            }catch(...){j->recovered=Recovery{Status::Io};}
            if(j->recovered.status!=Status::Ok)o.poison();
            j->done.store(true,std::memory_order_release);
        }))return false;
        checkpointOpen_=std::move(j);return true;
    }
    std::optional<Recovery> pollCompactedOpen(){
        if(!owner()||checkpointMode_||!checkpointOpen_||poisoned_)return Recovery{Status::Denied};
        if(!checkpointOpen_->done.load(std::memory_order_acquire))return {};
        auto j=std::move(checkpointOpen_);auto v=std::move(j->recovered);
        if(v.status!=Status::Ok||!v.compactedBound){poisoned_=true;return v;}
        compactedCandidate_=v.compactedBound;compactedWitness_=j->witness;
        return v;
    }
    bool queueCheckpoint(P::Access a,Receipt witness){
        if(!owner()||a!=P::Access::ServerInternal||!checkpointMode_||!generalizedMaterials_||
           started_||poisoned_||rotationTrustUnresolved()||coldOpen_||job_||checkpointOpen_||checkpointInstall_||checkpointWitness_||
           !witness.ledger.isV2()||witness.tx<=1||witness.tx>=MaxTransactions)return false;
        auto j=std::make_shared<CheckpointOpen>();j->witness=witness;
        if(!enqueue([j,a,witness](DurableOwner& o){
            try{j->recovered=o.inspectCheckpoint(a,witness);}
            catch(...){j->recovered=Recovery{Status::Io};}
            if(j->recovered.status!=Status::Ok)o.poison();
            j->done.store(true,std::memory_order_release);
        }))return false;
        checkpointOpen_=std::move(j);return true;
    }
    std::optional<Recovery> pollCheckpoint(){
        if(!owner()||!checkpointMode_||!checkpointOpen_||poisoned_)return Recovery{Status::Denied};
        if(!checkpointOpen_->done.load(std::memory_order_acquire))return {};
        auto j=std::move(checkpointOpen_);auto v=std::move(j->recovered);
        if(v.status!=Status::Ok||!v.root){poisoned_=true;return v;}
        checkpointWitness_=j->witness; // worker verified this exact head; no GT root hashing
        checkpointBound_=v.boundaryPrior;
        return v;
    }
    bool checkpointScope(const gp050::ExactIdentity& archived,uint64_t oldEpoch,const gp050::ExactIdentity& live,
                         uint64_t newEpoch,uint64_t base,int64_t native)const noexcept override{
        return owner()&&!started_&&!poisoned_&&checkpointPlan_&&
            checkpointPlan_->matchesCheckpoint(archived,oldEpoch,live,newEpoch,base,native);
    }
    bool checkpointReady(const J::BoundLease& bound,const Receipt& witness)const noexcept override{
        return owner()&&checkpointMode_&&!started_&&!poisoned_&&!checkpointOpen_&&!checkpointInstall_&&
            checkpointWitness_&&*checkpointWitness_==witness&&bound&&bound==checkpointBound_;
    }
    bool queueCheckpointInstall(P::Access a,const Receipt& witness,const J::Root& actualRoot){
        if(!owner()||a!=P::Access::ServerInternal||!checkpointMode_||started_||poisoned_||
           checkpointOpen_||checkpointInstall_||!checkpointWitness_||*checkpointWitness_!=witness||
           !checkpointBound_||!actualRoot||actualRoot!=checkpointBound_->finalRoot)return false;
        auto j=std::make_shared<CheckpointInstall>();
        if(!enqueue([j,a,witness,actualRoot](DurableOwner& o){
            try{j->status=o.confirmCheckpoint(a,witness,actualRoot);}
            catch(...){j->status=Status::Io;}
            if(j->status!=Status::Ok)o.poison();
            j->done.store(true,std::memory_order_release);
        }))return false;
        checkpointInstall_=std::move(j);return true;
    }
    std::optional<Status> pollCheckpointInstall(){
        if(!owner()||!checkpointInstall_||poisoned_)return Status::Denied;
        if(!checkpointInstall_->done.load(std::memory_order_acquire))return {};
        auto j=std::move(checkpointInstall_);
        if(j->status!=Status::Ok||!checkpointWitness_||!checkpointBound_){
            checkpointWitness_.reset();checkpointBound_.reset();poisoned_=true;
            return j->status==Status::Ok?Status::Conflict:j->status;
        }
        // Exact worker-verified and actually installed historical head.
        // No new transaction, request outcome, WAL write or gameplay grant.
        last_=std::move(checkpointBound_);lastReceipt_=*checkpointWitness_;checkpointWitness_.reset();
        lastMetadata_.reset();lastMicros_=0;lastMetrics_={};recoveredHead_=true;
        started_=true;return Status::Ok;
    }
    Status startNew(P::Access a,const J::Root& anchor){
        if(!owner()||a!=P::Access::ServerInternal||checkpointMode_||started_||coldOpen_||checkpointOpen_||compactedCandidate_||compactedInstall_||poisoned_||rotationTrustUnresolved()||rotationTrust_.pins.active)return Status::Denied;
        try{auto s=cold([anchor,a](DurableOwner& o){return o.startNew(a,anchor);});started_=s==Status::Ok;return s;}catch(...){return Status::Io;}
    }
    Status beginReplay(P::Access a,const J::Root& anchor,const Receipt* witness,bool knownNoAck=false){
        if(!owner()||a!=P::Access::ServerInternal||checkpointMode_||started_||coldOpen_||checkpointOpen_||compactedCandidate_||compactedInstall_||poisoned_||rotationTrustUnresolved())return Status::Denied;
        try{
            std::optional<Receipt> w;if(witness)w=*witness;
            auto r=cold([=](DurableOwner& o){auto s=o.beginReplay(a,anchor,w?&*w:nullptr,knownNoAck);return std::pair{s,o.replaying()};});
            started_=r.first==Status::Ok;replay_=r.second;return r.first;
        }catch(...){return Status::Io;}
    }
    Recovery inspect(P::Access a,const Receipt* witness=nullptr)const{
        if(!owner()||a!=P::Access::ServerInternal||job_||rotation_||compactedInstall_||coldOpen_||checkpointOpen_||checkpointMode_)return {Status::Denied};
        try{std::optional<Receipt> w;if(witness)w=*witness;
            auto v=cold([=](DurableOwner& o){return o.inspect(a,w?&*w:nullptr);});
            if(!started_){
                compactedCandidate_.reset();compactedWitness_.reset();
                if(w&&v.status==Status::Ok&&v.rotation&&!v.tail&&!v.needsManifest&&v.compactedBound&&
                   v.compactedBound->finalRoot==v.root&&v.rotation->head==*w){
                    compactedCandidate_=v.compactedBound;compactedWitness_=*w;
                }
            }
            return v;
        }catch(...){return {Status::Io};}
    }
    // Native cold startup: the same sole WAL owner validates clean receipt,
    // reads first record and subsequently prefetches the next after publication.
    // The game thread polls; no future.get() while NP is exchanging packets.
    bool queueVerifiedReplay(P::Access a,const J::Root& anchor,Receipt witness,uint64_t first,uint64_t budget){
        if(!owner()||a!=P::Access::ServerInternal||checkpointMode_||started_||poisoned_||rotationTrustUnresolved()||coldOpen_||checkpointOpen_||compactedCandidate_||compactedInstall_||job_||!anchor||
           (generalizedMaterials_?(!witness.ledger.isV2()||!witness.tx||witness.tx>MaxTransactions):(witness.ledger.isV2()||witness.tx!=2))||first>=uint64_t(INT32_MAX)||!budget||budget>uint64_t(INT32_MAX)-first)return false;
        auto j=std::make_shared<ColdOpen>();
        if(!enqueue([j,a,anchor,witness,first,budget](DurableOwner& o){
            try{
                auto v=o.inspect(a,&witness);
                if(v.status==Status::Ok&&v.root&&!v.tail&&!v.needsManifest&&(v.highestRequest||(witness.ledger.isV2()&&witness.tx==1))&&
                   Receipt{v.root->transaction(),v.lastRecord,W::rootHash(*v.root),v.ledger}==witness&&
                   v.root->tick()<=budget&&o.beginReplay(a,anchor,&witness)==Status::Ok&&o.replaying()){
                    auto initial=o.nextReplay(a);
                    if(initial&&initial->bound&&initial->bound->id.nativeOutputFrame==int64_t(first)&&initial->bound->id.activationTick==1){
                        j->recovered=std::move(v);j->next=std::move(initial);
                    }
                }
                if(!j->next){o.poison();j->recovered=Recovery{Status::Corrupt};}
            }catch(...){o.poison();j->recovered=Recovery{Status::Io};}
            j->done.store(true,std::memory_order_release);
        }))return false;
        coldOpen_=std::move(j);return true;
    }
    std::optional<Recovery> pollVerifiedReplay(){
        if(!owner()||!coldOpen_||poisoned_)return Recovery{Status::Denied};
        if(!coldOpen_->done.load(std::memory_order_acquire))return {};
        auto j=std::move(coldOpen_);auto result=std::move(j->recovered);
        if(result.status!=Status::Ok||!j->next){poisoned_=true;return result;}
        started_=replay_=cachedReplay_=true;replayNext_=std::move(j->next);
        return result;
    }
    bool deferred()const noexcept override{return true;}
    bool productViewport()const noexcept override{return generalizedMaterials_;}
    uint64_t leadTicks()const noexcept override{return lead_;}
    // MAIN calls once for the admitted request, before sealing/schedule.
    // The metadata must originate from the trusted D3 entry, never from RPC.
    bool setRequestMetadata(const RequestMetadata& metadata)noexcept{
        if(!owner()||!generalizedMaterials_||!started_||poisoned_||job_||rotation_||replay_||nextMetadata_||
           !metadata.request.id)return false;
        nextMetadata_=metadata;return true;
    }
    // Only a definitive pre-durable rejection may clear a staged entry.
    bool discardRequestMetadata(J::RequestKey request)noexcept{
        if(!owner()||job_||!nextMetadata_||nextMetadata_->request!=request)return false;
        nextMetadata_.reset();return true;
    }
    bool schedule(const J::BoundLease& bound)override{
        if(!owner()||!started_||poisoned_||job_||rotation_||!bound||!bound->source||!bound->finalRoot)return false;
        if(generalizedMaterials_&&!replay_){
            if(bool(nextMetadata_)!=bool(bound->id.content.request.id)||
               (nextMetadata_&&!validMetadata(*nextMetadata_,bound->id)))return false;
        }else if(nextMetadata_)return false;
        auto j=std::make_shared<Job>(bound);
        if(!enqueue([j,delay=faultDelay_,cached=cachedReplay_,metadata=nextMetadata_](DurableOwner& o){
            try{
                if(j->signal.load(std::memory_order_acquire)<0){o.poison();j->phase.store(3,std::memory_order_release);return;}
                if(delay.count())std::this_thread::sleep_for(delay);
                auto start=Clock::now();MeasureIo measured(j->metrics);
                j->status=o.persistBound(P::Access::ServerInternal,j->bound->source->base,j->bound,j->receipt,Fault::None,{},metadata);
                j->ioMicros=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count());
                if(j->status!=Status::Ok){o.poison();j->phase.store(3,std::memory_order_release);return;}
                j->metadata=o.pendingRequestMetadata(P::Access::ServerInternal);
                j->phase.store(1,std::memory_order_release);
                int signal=j->signal.load(std::memory_order_acquire);
                while(!signal){j->signal.wait(0,std::memory_order_acquire);signal=j->signal.load(std::memory_order_acquire);}
                if(signal!=1||o.observePublished(P::Access::ServerInternal,j->bound,j->bound->finalRoot,j->receipt)!=Status::Ok){
                    o.poison();j->phase.store(3,std::memory_order_release);return;
                }
                j->replaying=o.replaying();
                if(cached&&j->replaying){
                    j->next=o.nextReplay(P::Access::ServerInternal);
                    if(!j->next){o.poison();j->phase.store(3,std::memory_order_release);return;}
                }
                j->phase.store(2,std::memory_order_release);
            }catch(...){o.poison();j->phase.store(3,std::memory_order_release);}
        }))return false;
        nextMetadata_.reset();job_=std::move(j);return true;
    }
    bool pollIO()noexcept override{
        if(!owner()||poisoned_)return false;
        if(!job_)return true;
        const int phase=job_->phase.load(std::memory_order_acquire);
        if(phase==3){poisoned_=true;return false;}
        if(phase==2){
            if(!cutover_){poisoned_=true;return false;}
            last_=job_->bound;lastReceipt_=job_->receipt;lastMetadata_=job_->metadata;lastMicros_=job_->ioMicros;lastMetrics_=job_->metrics;
            recoveredHead_=replay_&&!job_->replaying;
            replay_=job_->replaying;if(cachedReplay_)replayNext_=std::move(job_->next);
            cutover_=false;job_.reset();
        }
        return true;
    }
    bool prepared(const J::BoundLease& b)const noexcept override{
        return owner()&&!poisoned_&&job_&&job_->bound==b&&!cutover_&&
               job_->phase.load(std::memory_order_acquire)==1&&job_->receipt.tx==b->id.content.nextTx;
    }
    J::Code before(const J::CommitPermit& permit,const J::BoundLease& bound)noexcept override{
        if(!prepared(bound)||!permit.live()||!permit.serial()||permit.id()!=bound->id||
           permit.oldRoot()!=bound->source->base){abandoned();return J::Code::Poisoned;}
        return J::Code::Ok;
    }
    bool published(const J::BoundLease& bound,const J::Root& root)noexcept override{
        if(!prepared(bound)||bound->finalRoot!=root){abandoned();return false;}
        cutover_=true;
        job_->signal.store(1,std::memory_order_release);job_->signal.notify_one();
        return true;
    }
    void abandoned()noexcept override{
        if(!owner())return;
        poisoned_=true;
        if(job_){job_->signal.store(-1,std::memory_order_release);job_->signal.notify_one();}
    }
    bool replaying()const noexcept override{return owner()&&!poisoned_&&replay_;}
    bool readyForAdmission()const noexcept override{return owner()&&started_&&!poisoned_&&!replay_&&!cutover_;}
    bool publicationPending()const noexcept override{return owner()&&cutover_;}
    bool recoveredHead(const J::BoundLease& b)const noexcept override{return readyForAdmission()&&recoveredHead_&&b&&b==last_;}
    std::optional<ReplayRecord> nextReplay()const override{
        if(!owner()||poisoned_||!replay_||job_)return {};
        if(cachedReplay_)return replayNext_;
        try{return cold([](DurableOwner& o){return o.nextReplay(P::Access::ServerInternal);});}catch(...){return {};}
    }
    std::optional<Receipt> publishedReceipt(const J::BoundLease& b)const noexcept override{
        if(!readyForAdmission()||!b||b!=last_||lastReceipt_.tx!=b->id.content.nextTx)return {};
        return lastReceipt_;
    }
    std::optional<RequestMetadata> publishedMetadata(const J::BoundLease& b)const noexcept{
        return publishedReceipt(b)?lastMetadata_:std::nullopt;
    }
    // Diagnostic only, including replay; not an external ACK.
    const Receipt& receipt()const noexcept{return lastReceipt_;}
    uint64_t ioMicros()const noexcept{return lastMicros_;}
    const IoMetrics& ioMetrics()const noexcept{return lastMetrics_;}
};
} // namespace pwg::field::a2::f5
