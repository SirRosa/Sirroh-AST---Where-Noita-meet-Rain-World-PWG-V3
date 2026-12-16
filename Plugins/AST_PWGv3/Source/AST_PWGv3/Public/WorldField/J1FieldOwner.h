#pragma once
#include "WorldField/JointFixtureA.h"
#include "WorldField/J1DigestA.h"
#include "WorldField/ContentAdmissionA.h"
#include <atomic>
#include <chrono>
#include <climits>
#include <functional>
#include <new>
#include <thread>
#include <type_traits>

// One Lifecycle and its one canonical FieldStore. The D4-issued permit is
// the only route to a joint CAS. A legacy mutable Lifecycle is never exposed.
namespace pwg::field::a2 {
class J1FieldOwner final : public j1::IFieldOwner {
    friend class J3FieldCodec;
    friend class J3ReplicaOwner;
public:
    // Dispatcher returns true iff it accepted one asynchronous invocation.
    // The UE composition uses UE Tasks; portable tests use an actual thread.
    // Task captures only an immutable FieldStore::Capture and mailbox.
    using Dispatch=std::function<bool(std::function<void()>)>;
private:
    using Clock=std::chrono::steady_clock;
    using Code=j1::Code;
    struct WorkerOutput {
        Code code=Code::Invalid;
        Prepared prepared;
        j1::ContentLease content;
    };
    struct Mailbox {
        std::atomic<bool> done{false},cancelled{false};
        WorkerOutput output;
        uint64_t workerMicros=0;
    };
    struct Pending {
        j1::Request request;
        uint64_t generation=0,serial=0;
        Clock::time_point deadline;
        std::shared_ptr<Mailbox> mailbox;
        Prepared prepared,boundPrepared;
        j1::ContentLease content;
        j1::BoundLease bound;
        j1::FieldCommitToken* sealed=nullptr;
        bool cancelled=false;
    };
    struct Record {j1::Request request;j1::ActivationId outcome;};
    struct TrackedContent {std::weak_ptr<const j1::ContentView> weak;size_t bytes;};
    struct Life {J1FieldOwner* owner=nullptr;};
    struct Token final : j1::FieldCommitToken {
        std::weak_ptr<Life> life;
        Prepared prepared;
        std::map<Key,Entry> entries;
        Record record;
        bool attempted=false,committed=false,finished=false;
        Token(J1FieldOwner& owner,j1::BoundLease b,uint64_t serial,
              std::map<Key,Entry> next,Record rec):
            j1::FieldCommitToken(&owner,std::move(b),serial),life(owner.life_),
            entries(std::move(next)),record(std::move(rec)){}
        ~Token() override{
            if(auto l=life.lock();l&&l->owner)l->owner->abandon(*this);
        }
    };
    static_assert(std::is_nothrow_move_constructible_v<Record>);
    std::unique_ptr<Lifecycle> field_;
    Dispatch dispatch_;
    const std::thread::id ownerThread_=std::this_thread::get_id();
    const uint64_t fieldEpoch_;
    const bool portableMock_;
    const std::chrono::milliseconds timeout_;
    std::shared_ptr<Life> life_=std::make_shared<Life>();
    std::optional<Pending> pending_;
    std::vector<TrackedContent> contents_;
    j1::BoundLease active_;
    std::optional<j1::ActivationId> initialOutcome_;
    j1::FixtureLimits limits_;
    const ActiveSet activeSet_;
    j1::Origin origin_;
    uint64_t domainEpoch_=0,generation_=0,highestSeen_=0,highWater_=0,lastPermit_=0;
    std::optional<j1::Request> lastRequest_;
    std::array<std::optional<Record>,j1::RetainedOutcomes> history_{};
    size_t historyNext_=0;
    bool poisoned_=false;
    uint64_t lastWorkerJob_=0,lastWorkerMicros_=0;
    // Conservative scratch reservation: contour builds are sequential and retain
    // the same 65536 unit-edge ceiling per build. Output/roots charged separately.
    // Logical accounting, not an actual RSS limit or production SLA.
    static constexpr size_t ScratchReserve=24*1024*1024;
    static constexpr size_t MaxRequestCells=2*size_t(j1prep::Side)*j1prep::Side;
    explicit J1FieldOwner(std::unique_ptr<Lifecycle> field,uint64_t epoch,
                         Dispatch dispatch,bool portableMock,uint64_t timeoutMs,ActiveSet active=ActiveSet::legacy()):
        field_(std::move(field)),dispatch_(std::move(dispatch)),fieldEpoch_(epoch),
        portableMock_(portableMock),timeout_(static_cast<int64_t>(timeoutMs)),activeSet_(std::move(active)){
        life_->owner=this;
    }
    bool onOwner()const noexcept{return std::this_thread::get_id()==ownerThread_;}
    static bool sameRequest(const j1::Request& a,const j1::Request& b)noexcept{
        if(!(a.key==b.key)||a.authorityPlayer!=b.authorityPlayer||a.intentTick!=b.intentTick||
           a.baseTransaction!=b.baseTransaction||a.cells.size()!=b.cells.size())return false;
        for(size_t i=0;i<a.cells.size();++i){
            const auto& x=a.cells[i];const auto& y=b.cells[i];
            if(x.address.chunk!=y.address.chunk||x.address.x!=y.address.x||x.address.z!=y.address.z||
               !(x.expectedOwner==y.expectedOwner)||x.expectedSolid!=y.expectedSolid)return false;
        }
        return true;
    }
    bool validKey(j1::RequestKey k)const noexcept{
        return k.world==field_->read()->config().world&&k.fieldEpoch==fieldEpoch_&&
               domainEpoch_&&k.domainEpoch==domainEpoch_;
    }
    static Code mapError(j1prep::Error e)noexcept{
        switch(e){
        case j1prep::Error::None:return Code::Ok;
        case j1prep::Error::Stale:return Code::Stale;
        case j1prep::Error::MissingHalo:return Code::MissingHalo;
        case j1prep::Error::Bounds:return Code::Backpressure;
        default:return Code::Invalid;
        }
    }
    static WorkerOutput work(const FieldStore::Capture& input,const j1::Request& req,
                             j1::Origin origin,uint64_t job,uint64_t revision,size_t budget,
                             j1::FixtureLimits limits,const ActiveSet& active=ActiveSet::legacy()){
        std::vector<j1prep::Removal> cells;
        cells.reserve(req.cells.size());
        for(const auto& c:req.cells)cells.push_back({c.address,c.expectedOwner,c.expectedSolid});
        auto result=req.key.id==0?
            j1prep::prepareInitial(input,req.key.fieldEpoch,origin,job,budget,active):
            j1prep::prepareRemoval(input,req.key.fieldEpoch,req.baseTransaction,cells,origin,job,budget,active);
        WorkerOutput out;out.code=mapError(result.error);
        if(!result.content)return out;
        auto& source=*result.content;
        if(source.runs>limits.maxRuns||source.cells>limits.maxCells||
           source.render.size()!=active.owners().size()||source.geometry.size()!=active.owners().size()){
            out.code=Code::Backpressure;return out;
        }
        auto view=std::make_shared<j1::ContentView>();
        view->id.request=req.key;view->id.baseTx=req.baseTransaction;
        view->id.nextTx=source.prepared.preview()->transaction();view->id.job=job;
        view->id.geometryRevision=revision;view->id.origin=origin;
        view->base=source.base;view->unboundPreview=source.prepared.preview();
        view->geometry=std::move(source.geometry);view->render=std::move(source.render);
        view->totalCells=source.cells;view->totalRuns=source.runs;view->chargedBytes=source.chargedBytes;
        for(auto key:active.owners()){
            auto c=view->unboundPreview->derived(key);
            if(!c){out.code=Code::Invalid;return out;}
            view->owners.push_back({key,c->owner,c->dependencies});
        }
        for(const auto& item:source.sink)view->sink.push_back({item.first,item.second});
        for(const auto& f:source.invalidated)
            view->invalidated.push_back({f.owner.epoch,f.owner.key,f.halo,f.descriptor.a,f.descriptor.direction,origin.revision});
        std::sort(view->invalidated.begin(),view->invalidated.end(),j1prep::featureLess);
        if(std::adjacent_find(view->invalidated.begin(),view->invalidated.end())!=view->invalidated.end()){
            out.code=Code::Invalid;return out;
        }
        const size_t extra=sizeof(j1::ContentView)+view->owners.capacity()*sizeof(j1::OwnerManifest)+
            view->sink.capacity()*sizeof(j1::SinkCount)+view->invalidated.capacity()*sizeof(j1::FeatureKey);
        if(!j1prep::charge(view->chargedBytes,extra,budget)){out.code=Code::Backpressure;return out;}
        view->id.digest=j1prep::canonicalDigest(*view);
        out.prepared=std::move(source.prepared);out.content=std::move(view);out.code=Code::Ok;
        return out;
    }
    size_t availableContent(){
        contents_.erase(std::remove_if(contents_.begin(),contents_.end(),[](const auto& c){return c.weak.expired();}),contents_.end());
        if(contents_.size()>=field_->budget_.roots)return 0;
        size_t used=0;
        for(const auto& c:contents_)
            if(!j1prep::charge(used,c.bytes,field_->budget_.outputBytes))return 0;
        return field_->budget_.outputBytes-used;
    }
    bool trackRoot(const j1::Root& root){
        if(!root)return false;
        const size_t bytes=rootCharge(*root);
        if(!field_->room(bytes))return false;
        field_->roots_.reserve(field_->roots_.size()+1);
        field_->roots_.push_back({root,bytes});return true;
    }
    void reapCancelled()noexcept{
        if(pending_&&pending_->cancelled&&pending_->mailbox->done.load(std::memory_order_acquire))pending_.reset();
    }
    void cancelPending()noexcept{
        if(!pending_)return;
        pending_->cancelled=true;pending_->mailbox->cancelled.store(true,std::memory_order_release);
        pending_->bound.reset();pending_->boundPrepared=Prepared{};
        reapCancelled();
    }
    bool expired()const noexcept{return pending_&&Clock::now()>=pending_->deadline;}
    j1::Outcome start(const j1::Request& req){
        reapCancelled();
        if(pending_)return {Code::Busy,{}};
        if(generation_==UINT64_MAX)return {Code::Backpressure,{}};
        const auto base=field_->read();
        auto captured=field_->store_->captureForPreparation(base);
        if(!captured)return {Code::Stale,{}};
        // Input copies (pending, last retry, worker, worker's converted cells)
        // are conservatively charged. History has a separate explicit bound:
        // 64 * MaxRequestCells * sizeof(RemoveCell), no unbounded ID table.
        size_t input=rootCharge(*base);
        if(!j1prep::charge(input,req.cells.size()*(3*sizeof(j1::RemoveCell)+sizeof(j1prep::Removal)),field_->budget_.inputBytes))
            return {Code::Backpressure,{}};
        auto available=availableContent();
        if(available<=ScratchReserve||!field_->room(rootCharge(*base)))return {Code::Backpressure,{}};
        if(active_&&active_->id.content.geometryRevision==UINT64_MAX)return {Code::Backpressure,{}};
        const auto revision=active_?active_->id.content.geometryRevision+1:1;
        const auto job=++generation_;
        auto mailbox=std::make_shared<Mailbox>();
        Pending next;
        next.request=req;next.generation=job;
        next.deadline=Clock::now()+timeout_;next.mailbox=mailbox;
        const auto owner=ownerThread_;const auto origin=origin_;const auto limits=limits_;const auto active=activeSet_;
        std::function<void()> invoke=[mailbox,capture=*captured,req,origin,limits,active,owner,job,revision,budget=available-ScratchReserve](){
            const auto begin=Clock::now();
            try{
                if(mailbox->cancelled.load(std::memory_order_acquire))
                    mailbox->output.code=Code::Cancelled;
                else if(std::this_thread::get_id()==owner)
                    mailbox->output.code=Code::Invalid; // never fake asynchronous work on owner
                else
                    mailbox->output=work(capture,req,origin,job,revision,budget,limits,active);
            }catch(const std::bad_alloc&){
                mailbox->output=WorkerOutput{};mailbox->output.code=Code::Backpressure;
            }catch(...){
                mailbox->output=WorkerOutput{};mailbox->output.code=Code::Invalid;
            }
            if(mailbox->cancelled.load(std::memory_order_acquire)){
                mailbox->output=WorkerOutput{};mailbox->output.code=Code::Cancelled;
            }
            mailbox->workerMicros=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-begin).count());
            mailbox->done.store(true,std::memory_order_release);
        };
        pending_.emplace(std::move(next));
        try{
            if(!dispatch_(std::move(invoke))){pending_.reset();return {Code::Backpressure,{}};}
        }catch(...){
            // Dispatcher violated its accepted/not-accepted contract. It may
            // have queued work; keep mailbox lifetime, prevent any publication.
            mailbox->cancelled.store(true,std::memory_order_release);
            poisoned_=true;return {Code::Poisoned,{}};
        }
        return {Code::Pending,{}};
    }
    bool permitMatches(const j1::CommitPermit& permit,const j1::ContentLease& c)const noexcept{
        if(!pending_||!c||pending_->content!=c||!permit.live()||!permit.serial()||
           !(permit.id().content==c->id)||permit.oldRoot()!=c->base||c->base!=field_->read()||
           permit.id().completedDomainTick==UINT64_MAX||
           permit.id().activationTick!=permit.id().completedDomainTick+1||
           permit.id().activationTick<=c->base->tick()||permit.id().nativeOutputFrame<0||
           pending_->request.intentTick>permit.id().completedDomainTick)return false;
        if(c->id.request.id==0)return permit.id().completedDomainTick==0&&permit.id().activationTick==1&&!active_;
        return active_&&active_->finalRoot==c->base&&permit.id().completedDomainTick>=active_->id.activationTick;
    }
    static bool equivalent(const Snapshot& a,const Snapshot& b)noexcept{
        if(&a.registry()!=&b.registry()||a.transaction()!=b.transaction()||a.chunks()!=b.chunks())return false;
        const auto& x=a.config();const auto& y=b.config();
        if(std::tie(x.world,x.generatorVersion,x.generatorHash,x.seed,x.schema,x.cellCmNumerator,x.cellCmDenominator,x.side)!=
           std::tie(y.world,y.generatorVersion,y.generatorHash,y.seed,y.schema,y.cellCmNumerator,y.cellCmDenominator,y.side))return false;
        for(const auto& item:a.chunks())if(a.derived(item.first)!=b.derived(item.first))return false;
        return true;
    }
    bool boundMatches(const j1::CommitPermit& permit,const j1::BoundLease& b)const noexcept{
        return b&&pending_&&pending_->bound==b&&pending_->serial==permit.serial()&&
               b->id==permit.id()&&permitMatches(permit,b->source)&&
               b->finalRoot&&b->finalRoot->tick()==b->id.activationTick&&
               equivalent(*b->source->unboundPreview,*b->finalRoot);
    }
    bool receiptsMatch(const j1::CommitPermit& p,const j1::BoundLease& b,const j1::ReadySet& ready)const noexcept{
        const auto& r=ready.render();const auto& ph=ready.physics();const auto& t=ready.traversal();
        const auto& c=*b->source;
        const bool evidence=r.evidence==j1::RenderEvidence::ResourcesReady||
            (portableMock_&&r.evidence==j1::RenderEvidence::PortableMock);
        return ready.preparedForCAS()&&ready.bound()==b&&r.bound==b&&ph.bound==b&&t.bound==b&&
            r.permitSerial==p.serial()&&ph.permitSerial==p.serial()&&t.permitSerial==p.serial()&&
            evidence&&r.resourceGeneration&&r.ownerCount==c.owners.size()&&
            ph.worldEpoch==domainEpoch_&&ph.topologyRevision&&ph.colliderCount==c.totalRuns&&
            ph.recordCount>=ph.colliderCount&&t.supportCount==c.totalRuns&&t.invalidatedCount==c.invalidated.size();
    }
    Token* tokenFor(j1::FieldCommitToken& token)noexcept{
        if(!pending_||pending_->sealed!=&token||token.owner()!=this||
           token.bound()!=pending_->bound||token.permitSerial()!=pending_->serial)return nullptr;
        return static_cast<Token*>(&token); // exact pointer was registered by seal
    }
    void abandon(Token& token)noexcept{
        if(!onOwner()||!pending_||pending_->sealed!=&token)return;
        if(token.committed&&!token.finished)poisoned_=true; // no rollback after CAS
        pending_->sealed=nullptr;
        pending_->bound.reset();pending_->boundPrepared=Prepared{};
    }
public:
    // Read-only initial expectation. Reuse the exact canonical worker.
    // No retained owner, CAS, commit, renderer or gameplay authority.
    static j1::ContentLease previewInitial(const FieldStore::Capture& input,uint64_t fieldEpoch,
            uint64_t domainEpoch,j1::Origin origin){
        if(!input.root()||!fieldEpoch||!domainEpoch)return {};
        j1::Request req;req.key={input.root()->config().world,fieldEpoch,domainEpoch,0};
        auto output=work(input,req,origin,1,1,40*1024*1024,j1::FixtureLimits{});
        return output.code==Code::Ok?output.content:j1::ContentLease{};
    }
    static std::unique_ptr<J1FieldOwner> create(Config cfg,std::shared_ptr<const Registry> registry,
            Chunks initial,uint64_t fieldEpoch,Dispatch dispatch,bool portableMock=false,
            Budget budget={},uint64_t timeoutMs=10000,ActiveSet active=ActiveSet::legacy()){
        if(!dispatch||!fieldEpoch||!timeoutMs||timeoutMs>60000||budget.roots<3||
           budget.outputBytes<=ScratchReserve)return {};
        const auto limits=active.fieldLimits();
        auto field=Lifecycle::create(cfg,std::move(registry),std::move(initial),limits,budget);
        if(!field||j1prep::validateRoot(*field->read(),fieldEpoch,active)!=j1prep::Error::None)return {};
        return std::unique_ptr<J1FieldOwner>(new J1FieldOwner(std::move(field),fieldEpoch,std::move(dispatch),portableMock,timeoutMs,std::move(active)));
    }
    ~J1FieldOwner() override{
        life_->owner=nullptr;
        if(pending_)pending_->mailbox->cancelled.store(true,std::memory_order_release);
        // No join/wait; worker holds only immutable capture and independent mailbox.
    }
    // Diagnostic immutable root; gameplay must use D4's coherent active bundle.
    j1::Root diagnosticRoot()const noexcept{return field_->read();}
    // Install only a verified dormant checkpoint under the sole joint
    // coordinator's explicit permit, after native/render preparation.
    // No synthetic Tx, no historical request replay or rewritten stamp.
    Code commitCheckpoint(const j1::CheckpointPermit& p,const j1::ReadySet& ready)noexcept override{
        if(!onOwner()||poisoned_)return Code::Poisoned;
        if(!p.live()||!p.serial()||p.serial()<=lastPermit_||pending_||active_||domainEpoch_||
           initialOutcome_||!p.oldRoot()||p.oldRoot()!=field_->read()||
           p.oldRoot()->transaction()||p.oldRoot()->tick())return Code::NotReady;
        try{
            const auto& b=p.archived();const auto& live=p.stamp();
            if(!b||!b->source||!b->finalRoot||!b->source->unboundPreview)return Code::Invalid;
            const auto& a=b->id;const auto& c=*b->source;const auto& id=a.content;
            const auto& root=*b->finalRoot;const auto& old=*p.oldRoot();
            if(id!=c.id||id.request.fieldEpoch!=fieldEpoch_||!id.request.domainEpoch||
               (live.sameDomainCompacted?live.domainEpoch!=id.request.domainEpoch:live.domainEpoch<=id.request.domainEpoch)||live.domainTick<=root.tick()||
               live.nativeFrame<0||live.nativeFrame>=INT32_MAX||!id.request.id||
               !id.job||!id.geometryRevision||id.nextTx<=1||root.transaction()!=id.nextTx||
               a.activationTick!=root.tick()||!a.activationTick||a.completedDomainTick!=a.activationTick-1||
               a.nativeOutputFrame<0||&root.registry()!=&old.registry()||
               !equivalent(*c.unboundPreview,root)||!admitContent(b->source,activeSet_))return Code::Invalid;
            const auto& x=root.config();const auto& y=old.config();
            if(std::tie(x.world,x.generatorVersion,x.generatorHash,x.seed,x.schema,x.cellCmNumerator,x.cellCmDenominator,x.side)!=
               std::tie(y.world,y.generatorVersion,y.generatorHash,y.seed,y.schema,y.cellCmNumerator,y.cellCmDenominator,y.side))
                return Code::Conflict;
            const auto& r=ready.render();const auto& ph=ready.physics();const auto& tr=ready.traversal();
            const bool evidence=r.evidence==j1::RenderEvidence::ResourcesReady||
                (portableMock_&&r.evidence==j1::RenderEvidence::PortableMock);
            if(!ready.preparedForCAS()||ready.bound()!=b||r.bound!=b||ph.bound!=b||tr.bound!=b||
               r.permitSerial!=p.serial()||ph.permitSerial!=p.serial()||tr.permitSerial!=p.serial()||
               !evidence||!r.resourceGeneration||r.ownerCount!=c.owners.size()||
               ph.worldEpoch!=live.domainEpoch||!ph.topologyRevision||ph.colliderCount!=c.totalRuns||
               ph.recordCount<ph.colliderCount||tr.supportCount!=c.totalRuns||tr.invalidatedCount)
                return Code::NotReady;
            if(c.chargedBytes>availableContent()||!trackRoot(c.base)||!trackRoot(c.unboundPreview)||!trackRoot(b->finalRoot))
                return Code::Backpressure;
            auto entries=field_->entries_;
            if(entries.size()!=root.chunks().size())return Code::Conflict;
            for(const auto& [key,ch]:root.chunks()){
                auto at=entries.find(key);
                if(at==entries.end()||at->second.generation||at->second.retiring||
                   ch->stamp().epoch!=fieldEpoch_)return Code::Conflict;
                at->second.expected=ch->stamp();at->second.state=root.derivedReady(key)?State::Active:State::DataReady;
            }
            contents_.reserve(contents_.size()+1);
            Prepared prepared;prepared.base_=p.oldRoot();prepared.next_=b->finalRoot;prepared.owner_=field_->store_.get();
            // The one canonical CAS installs the immutable archived pointer
            // and its original tick; live clock coordinates are separate.
            if(field_->store_->commit(prepared,root.tick())!=PublishError::None)return Code::Conflict;
            field_->entries_.swap(entries);contents_.push_back({b->source,c.chargedBytes});
            active_=b;domainEpoch_=live.domainEpoch;origin_=id.origin;
            limits_.maxOwners=activeSet_.owners().size();limits_.maxResidentChunks=activeSet_.resident().size();
            limits_.maxRuns=activeSet_.maxRuns();limits_.maxCells=activeSet_.cells();
            generation_=id.job;highestSeen_=highWater_=id.request.id;lastPermit_=p.serial();
            return Code::Ok;
        }catch(...){return Code::Invalid;}
    }
    // Trusted cold-start replay only. The caller must supply a record decoded
    // by the exclusive F5 owner against this exact current root, before admission.
    // Reconstruct via the existing worker/store; no second mutable authority.
    j1::Outcome stageRecovered(const j1::BoundLease& expected,uint64_t epoch,
                               j1::Origin origin,const j1::FixtureLimits& limits)override{
        if(!onOwner()||poisoned_||pending_||!expected||!expected->source||!expected->finalRoot)
            return {Code::NotReady,{}};
        const auto base=field_->read();const auto& a=expected->id;const auto& c=a.content;
        if(!epoch||!activeSet_.accepts(origin)||limits.maxOwners!=activeSet_.owners().size()||
           limits.maxResidentChunks!=activeSet_.resident().size()||!limits.maxRuns||
           limits.maxRuns>activeSet_.maxRuns()||limits.maxCells<activeSet_.cells()||
           limits.maxPendingRequests!=1||c.origin!=origin||c.request.world!=base->config().world||
           c.request.fieldEpoch!=fieldEpoch_||c.request.domainEpoch!=epoch||
           expected->source->base!=base||expected->source->id!=c||
           c.baseTx!=base->transaction()||c.baseTx==UINT64_MAX||c.nextTx!=c.baseTx+1||
           expected->finalRoot->transaction()!=c.nextTx||expected->finalRoot->tick()!=a.activationTick||
           a.completedDomainTick==UINT64_MAX||a.activationTick!=a.completedDomainTick+1||
           a.activationTick<=base->tick()||a.nativeOutputFrame<0||c.job<=generation_)
            return {Code::Invalid,{}};
        if(active_){
            if(domainEpoch_!=epoch||origin_!=origin||active_->finalRoot!=base||
               !c.request.id||c.request.id<=highWater_||c.geometryRevision!=active_->id.content.geometryRevision+1)
                return {Code::Conflict,{}};
        }else if(c.baseTx||c.request.id||c.geometryRevision!=1||a.activationTick!=1||
                 (domainEpoch_&&domainEpoch_!=epoch))return {Code::Conflict,{}};
        try{
            j1::Request req;req.key=c.request;req.baseTransaction=c.baseTx;
            req.intentTick=a.completedDomainTick; // historical intent not a new authenticated player action
            if(c.baseTx){
                const auto side=activeSet_.side();
                for(auto key:activeSet_.owners()){
                    const auto& old=*base->chunks().at(key);
                    const auto& next=*expected->finalRoot->chunks().at(key);
                    for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x){
                        auto from=old.at(x,z),to=next.at(x,z);
                        if(from==to)continue;
                        auto m=base->registry().find(from);
                        if(!m||!m->solid||to||req.cells.size()>=MaxRequestCells)return {Code::Invalid,{}};
                        req.cells.push_back({{key,x,z},old.stamp(),from});
                    }
                }
                if(req.cells.empty())return {Code::Invalid,{}};
            }
            auto capture=field_->store_->captureForPreparation(base);
            auto available=availableContent();
            if(!capture||available<=ScratchReserve)return {Code::Backpressure,{}};
            auto mailbox=std::make_shared<Mailbox>();
            Pending next;next.request=req;next.generation=c.job;
            next.deadline=Clock::now()+timeout_;next.mailbox=mailbox;
            std::function<void()> invoke=[mailbox,input=*capture,req,origin,c,limits,active=activeSet_,
                    owner=ownerThread_,allowMock=portableMock_,budget=available-ScratchReserve](){
                const auto begin=Clock::now();
                try{
                    if(mailbox->cancelled.load(std::memory_order_acquire))mailbox->output.code=Code::Cancelled;
                    else if(std::this_thread::get_id()==owner&&!allowMock)mailbox->output.code=Code::Invalid;
                    else{
                        mailbox->output=work(input,req,origin,c.job,c.geometryRevision,budget,limits,active);
                        if(mailbox->output.code!=Code::Ok||!mailbox->output.content||mailbox->output.content->id!=c){
                            mailbox->output=WorkerOutput{};mailbox->output.code=Code::Conflict;
                        }
                    }
                }catch(const std::bad_alloc&){mailbox->output=WorkerOutput{};mailbox->output.code=Code::Backpressure;}
                catch(...){mailbox->output=WorkerOutput{};mailbox->output.code=Code::Invalid;}
                if(mailbox->cancelled.load(std::memory_order_acquire)){
                    mailbox->output=WorkerOutput{};mailbox->output.code=Code::Cancelled;
                }
                mailbox->workerMicros=uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-begin).count());
                mailbox->done.store(true,std::memory_order_release);
            };
            pending_.emplace(std::move(next));
            try{
                if(!dispatch_(std::move(invoke))){pending_.reset();return {Code::Backpressure,{}};}
            }catch(...){mailbox->cancelled.store(true,std::memory_order_release);poisoned_=true;return {Code::Poisoned,{}};}
            domainEpoch_=epoch;origin_=origin;limits_=limits;generation_=c.job;
            highestSeen_=c.request.id;lastRequest_.reset();
            return {Code::Pending,{}};
        }catch(...){poisoned_=true;return {Code::Poisoned,{}};}
    }
    j1::Outcome beginInitial(uint64_t domainEpoch,j1::Origin origin,const j1::FixtureLimits& limits)override{
        if(!onOwner()||poisoned_)return {Code::Poisoned,{}};
        if(!domainEpoch||!activeSet_.accepts(origin)||limits.maxOwners!=activeSet_.owners().size()||
           limits.maxResidentChunks!=activeSet_.resident().size()||!limits.maxRuns||limits.maxRuns>activeSet_.maxRuns()||
           limits.maxCells<activeSet_.cells()||limits.maxCells>std::max(j1prep::MaxResidentCells,activeSet_.cells())||
           limits.maxPendingRequests!=1)return {Code::Invalid,{}};
        if(domainEpoch_&&(domainEpoch_!=domainEpoch||!(origin_==origin)))return {Code::Stale,{}};
        if(initialOutcome_)return {Code::DuplicateCommitted,initialOutcome_};
        if(active_)return {Code::Conflict,{}}; // checkpoint install is not Tx1
        reapCancelled();if(pending_)return {Code::Busy,{}};
        domainEpoch_=domainEpoch;origin_=origin;limits_=limits;
        j1::Request req;req.key={field_->read()->config().world,fieldEpoch_,domainEpoch_,0};
        return start(req);
    }
    j1::Outcome submit(const j1::Request& req)override{
        if(!onOwner()||poisoned_)return {Code::Poisoned,{}};
        if(!active_||!validKey(req.key)||!req.key.id||!req.authorityPlayer||
           req.cells.empty()||req.cells.size()>MaxRequestCells)return {Code::Invalid,{}};
        // Authority identity is supplied by validated D4 runtime, not a client.
        for(const auto& h:history_)if(h&&h->request.key==req.key)
            return sameRequest(h->request,req)?j1::Outcome{Code::DuplicateCommitted,h->outcome}:j1::Outcome{Code::Conflict,{}};
        if(req.key.id<=highWater_||req.key.id<highestSeen_)return {Code::ExpiredRequest,{}};
        if(lastRequest_&&lastRequest_->key==req.key&&!sameRequest(*lastRequest_,req))return {Code::Conflict,{}};
        reapCancelled();
        if(pending_){
            if(pending_->request.key==req.key&&!sameRequest(pending_->request,req))return {Code::Conflict,{}};
            return {pending_->request.key==req.key?Code::Pending:Code::Busy,{}};
        }
        if(req.baseTransaction!=field_->read()->transaction())return {Code::Stale,{}};
        lastRequest_=req;highestSeen_=req.key.id;
        return start(req);
    }
    std::optional<j1::FieldAccounting> accounting()const noexcept override{
        if(!onOwner()||!field_)return {};
        j1::FieldAccounting out;
        for(const auto& item:field_->roots_)if(!item.weak.expired()){
            ++out.rootCount;out.rootChargeBytes+=item.bytes;
        }
        for(const auto& item:contents_)if(!item.weak.expired()){
            ++out.contentCount;out.contentChargeBytes+=item.bytes;
        }
        out.pending=pending_?1:0;out.workerJob=lastWorkerJob_;out.workerMicros=lastWorkerMicros_;
        return out;
    }
    j1::CandidateResult poll(j1::RequestKey key)override{
        if(!onOwner()||poisoned_)return {Code::Poisoned,{}};
        if(!pending_||!(pending_->request.key==key))return {Code::Stale,{}};
        if(expired()&&!pending_->sealed)cancelPending();
        if(!pending_||pending_->cancelled){reapCancelled();return {Code::Cancelled,{}};}
        if(pending_->content)return {Code::Ok,pending_->content};
        auto mailbox=pending_->mailbox;
        if(!mailbox->done.load(std::memory_order_acquire))return {Code::Pending,{}};
        lastWorkerJob_=pending_->generation;lastWorkerMicros_=mailbox->workerMicros;
        auto result=std::move(mailbox->output);
        if(result.code!=Code::Ok||!result.content){pending_.reset();return {result.code==Code::Ok?Code::Invalid:result.code,{}};}
        const auto& c=result.content;
        if(c->base!=field_->read()||c->id.job!=pending_->generation||!(c->id.request==key)||
           !(c->id.origin==origin_)){pending_.reset();return {Code::Stale,{}};}
        if(c->chargedBytes>availableContent()||!trackRoot(c->unboundPreview)){
            pending_.reset();return {Code::Backpressure,{}};
        }
        contents_.reserve(contents_.size()+1);contents_.push_back({c,c->chargedBytes});
        pending_->prepared=std::move(result.prepared);pending_->content=std::move(result.content);
        return {Code::Ok,pending_->content};
    }
    Code cancel(j1::RequestKey key)override{
        if(!onOwner()||poisoned_)return Code::Poisoned;
        if(!pending_||!(pending_->request.key==key))return Code::Stale;
        if(pending_->sealed)return Code::Busy;
        cancelPending();return Code::Cancelled;
    }
    j1::BindResult bind(const j1::CommitPermit& permit,const j1::ContentLease& content)override{
        if(!onOwner()||poisoned_)return {Code::Poisoned,{}};
        if(expired()&&pending_&&!pending_->sealed){cancelPending();return {Code::Cancelled,{}};}
        if(!permitMatches(permit,content)||pending_->cancelled)return {Code::WrongTick,{}};
        if(pending_->sealed)return {Code::Busy,{}};
        if(pending_->bound&&pending_->serial==permit.serial())
            return pending_->bound->id==permit.id()?j1::BindResult{Code::Ok,pending_->bound}:j1::BindResult{Code::Conflict,{}};
        if(permit.serial()<=lastPermit_)return {Code::Stale,{}};
        pending_->bound.reset();pending_->boundPrepared=Prepared{};
        if(!field_->room(rootCharge(*content->unboundPreview)))return {Code::Backpressure,{}};
        auto p=field_->bindJointTick(pending_->prepared,permit.id().activationTick);
        auto root=p.prepared.preview();
        if(p.error!=PublishError::None||!root||root==content->unboundPreview||
           !equivalent(*content->unboundPreview,*root))return {Code::Stale,{}};
        if(!trackRoot(root))return {Code::Backpressure,{}};
        auto bound=std::make_shared<j1::BoundView>(j1::BoundView{permit.id(),content,root});
        pending_->boundPrepared=std::move(p.prepared);pending_->bound=std::move(bound);
        pending_->serial=permit.serial();lastPermit_=permit.serial();
        return {Code::Ok,pending_->bound};
    }
    j1::SealResult seal(const j1::CommitPermit& permit,const j1::BoundLease& bound,const j1::ReadySet& ready)override{
        if(!onOwner()||poisoned_)return {Code::Poisoned,{}};
        if(expired()&&pending_&&!pending_->sealed){cancelPending();return {Code::Cancelled,{}};}
        if(!boundMatches(permit,bound)||pending_->sealed||pending_->cancelled||
           pending_->boundPrepared.preview()!=bound->finalRoot||!receiptsMatch(permit,bound,ready))
            return {Code::NotReady,{}};
        auto entries=field_->entries_;
        for(const auto& item:bound->finalRoot->chunks()){
            auto i=entries.find(item.first);
            auto old=bound->source->base->chunks().find(item.first);
            if(i==entries.end()||old==bound->source->base->chunks().end()||
               !(i->second.expected==old->second->stamp())||i->second.retiring||i->second.generation)return {Code::Stale,{}};
            i->second.expected=item.second->stamp();
            i->second.state=bound->finalRoot->derivedReady(item.first)?State::Active:State::DataReady;
        }
        // All metadata, history payload and root tracking allocations are complete
        // before CAS. Only a pointer/map/vector move remains in finalize.
        Record record{pending_->request,bound->id};
        auto token=std::make_unique<Token>(*this,bound,permit.serial(),std::move(entries),std::move(record));
        token->prepared=std::move(pending_->boundPrepared);
        pending_->sealed=token.get();
        return {Code::Ok,std::move(token)};
    }
    Code commit(const j1::CommitPermit& permit,j1::FieldCommitToken& token)noexcept override{
        if(!onOwner()||poisoned_)return Code::Poisoned;
        auto* t=tokenFor(token);
        if(!t||t->attempted||!boundMatches(permit,t->bound())||t->prepared.preview()!=t->bound()->finalRoot)
            return Code::Invalid;
        t->attempted=true;
        const auto result=field_->store_->commit(t->prepared,permit.id().activationTick);
        if(result!=PublishError::None){
            if(field_->read()!=t->bound()->source->base)poisoned_=true;
            return Code::Conflict;
        }
        t->committed=true;return Code::Ok; // no normal fallible work after CAS
    }
    void finalizeCommitted(j1::FieldCommitToken& token)noexcept override{
        if(!onOwner()||poisoned_)return;
        auto* t=tokenFor(token);
        if(!t||!t->committed||t->finished){poisoned_=true;return;}
        field_->entries_.swap(t->entries);
        active_=t->bound();
        if(t->record.request.key.id){
            highWater_=t->record.request.key.id;
            history_[historyNext_].emplace(std::move(t->record));
            historyNext_=(historyNext_+1)%history_.size();
        }else initialOutcome_=t->record.outcome;
        t->finished=true;pending_.reset();
    }
    void discard(j1::FieldCommitToken& token)noexcept override{
        if(!onOwner())return;
        if(auto* t=tokenFor(token))abandon(*t);
    }
private:
    // Same exact canonical support resolver, usable by the sole replica
    // owner for its verified staged lease. Never authorizes gameplay.
    bool resolveAt(const j1::Root& root,const j1::FeatureKey& feature,Run& out)const noexcept{
        if(!onOwner()||poisoned_||!root||
           feature.fieldEpoch!=fieldEpoch_||feature.originRevision!=origin_.revision)return false;
        auto c=root->derived(feature.owner);
        if(!c||c->dependencies!=feature.halo||c->owner.epoch!=fieldEpoch_)return false;
        for(const auto& stamp:feature.halo){
            auto i=root->chunks().find(stamp.key);
            if(i==root->chunks().end()||!(i->second->stamp()==stamp))return false;
        }
        const Run* found=nullptr;
        for(const auto& run:c->runs)if(run.a==feature.start&&run.direction==feature.direction){
            if(found)return false;
            found=&run;
        }
        if(!found)return false;
        out=*found;return true; // D4 compares this exact full descriptor
    }
public:
    bool resolveFeature(const j1::Root& root,const j1::FeatureKey& feature,Run& out)const noexcept override{
        return onOwner()&&!poisoned_&&active_&&root&&root==active_->finalRoot&&root==field_->read()&&resolveAt(root,feature,out);
    }
};
} // namespace pwg::field::a2
