#pragma once
#include "ConsumerA1.h"
#include <tuple>

namespace pwg::field::a2 {
// Single coordinator thread owns this object. Workers receive immutable Work values.
// No thread pool, UE object, persistence implementation or gameplay activation.
enum class State {Absent,Requested,DataReady,DerivedReady,Active,Retiring,Persisted,Error};
enum class Code {Ok,Invalid,Backpressure,Unknown,Stale,Busy,MissingHalo,Dirty,Referenced,NotReady};
enum class Kind {Load,Derive};
enum class Phase {Queued,Running,CancelledRunning,Staged};
struct Budget {
    size_t records=64,jobs=8,running=2,inputBytes=64*1024*1024,
           outputBytes=64*1024*1024,roots=8,rootBytes=128*1024*1024;
};
struct Receipt {Stamp stamp;uint64_t contentHash=0, durableTransaction=0;};
struct Entry {
    State state=State::Absent;
    Stamp expected{};
    std::optional<Receipt> persisted;
    uint64_t generation=0;
    size_t gameplayRefs=0;
    bool retiring=false;
};
struct Work {
    uint64_t generation=0;
    Kind kind=Kind::Load;
    Stamp expected{};
    std::shared_ptr<const Snapshot> root;
    std::optional<a1::Origin> origin;
    size_t edgeLimit=0,outputReservation=0;
};
struct WorkerResult {
    uint64_t generation=0;
    BuildError error=BuildError::Invalid;
    std::shared_ptr<const Chunk> chunk;
    std::shared_ptr<const Contour> contour;
};
inline WorkerResult derive(const Work& w){
    if(w.kind!=Kind::Derive||!w.root)return {};
    auto result=contours(w.root->chunks(),w.expected.key,w.root->config().side,
                         w.root->registry(),w.edgeLimit);
    return {w.generation,result.error,{},std::move(result.value)};
}
// Deliberately conservative logical allocation charge (not actual RSS). Shared
// chunks are double charged across roots; includes estimated map/node overhead.
inline size_t rootCharge(const Snapshot& s){
    size_t n=sizeof(Snapshot);
    for(const auto& item:s.chunks()){
        n+=sizeof(Chunk)+item.second->allocatedCellBytes()+128;
        auto d=s.derived(item.first);
        if(d)n+=sizeof(Contour)+d->runs.capacity()*sizeof(Run)+128;
    }
    return n;
}
class J1FieldOwner;
class Lifecycle {
    friend class J1FieldOwner;
    friend class J3ReplicaOwner;
    PrepareResult bindJointTick(const Prepared& source,uint64_t tick)const{
        return store_->bindPreparedTick(source,tick);
    }
    struct Job {Work work;Phase phase=Phase::Queued;size_t input=0;WorkerResult result;};
    struct TrackedRoot {std::weak_ptr<const Snapshot> weak;size_t bytes;};
    std::unique_ptr<FieldStore> store_;
    Limits limits_;
    Budget budget_;
    std::map<Key,Entry> entries_;
    std::map<uint64_t,Job> jobs_;
    std::vector<TrackedRoot> roots_;
    uint64_t serial_=0;
    a1::Origin origin_{{0,0},1,2};
    size_t input_=0,output_=0,running_=0;
    explicit Lifecycle(std::unique_ptr<FieldStore> s,Limits l,Budget b):
        store_(std::move(s)),limits_(l),budget_(b){}
    bool room(size_t prospective){
        roots_.erase(std::remove_if(roots_.begin(),roots_.end(),[](const auto& r){return r.weak.expired();}),roots_.end());
        if(roots_.size()>=budget_.roots||prospective>budget_.rootBytes)return false;
        size_t used=0;
        for(const auto& r:roots_){
            if(r.bytes>budget_.rootBytes-used)return false;
            used+=r.bytes;
        }
        return prospective<=budget_.rootBytes-used;
    }
    void release(std::map<uint64_t,Job>::iterator i){
        if(i->second.phase==Phase::Running||i->second.phase==Phase::CancelledRunning)--running_;
        input_-=i->second.input;output_-=i->second.work.outputReservation;jobs_.erase(i);
    }
    void resetEntry(const Job& j){
        auto& e=entries_.at(j.work.expected.key);
        if(e.generation!=j.work.generation)return;
        if(j.work.kind==Kind::Load)e.state=e.persisted?State::Persisted:State::Absent;
        else e.state=store_->read()->derivedReady(j.work.expected.key)?State::DerivedReady:State::DataReady;
        e.generation=0;
    }
    bool fresh(const Job& j)const{
        const auto& w=j.work;
        const auto i=entries_.find(w.expected.key);
        return i!=entries_.end()&&i->second.generation==w.generation&&
               w.root==store_->read()&&(!w.origin||*w.origin==origin_);
    }
    Code enqueue(Entry& e,Kind kind,Stamp expected,std::optional<a1::Origin> origin){
        auto s=store_->read();
        if(jobs_.size()>=budget_.jobs||serial_==UINT64_MAX)return Code::Backpressure;
        const size_t in=rootCharge(*s);
        // Reserve worst-case vector capacity for the bounded trusted contour worker.
        const size_t out=kind==Kind::Load?sizeof(Chunk)+size_t(s->config().side)*s->config().side*sizeof(MaterialId):
            sizeof(Contour)+2*limits_.unitEdgesPerChunk*sizeof(Run);
        if(in>budget_.inputBytes-input_||out>budget_.outputBytes-output_)return Code::Backpressure;
        const uint64_t id=++serial_;
        Work w{id,kind,expected,s,origin,limits_.unitEdgesPerChunk,out};
        jobs_.emplace(id,Job{std::move(w),Phase::Queued,in,{}});
        input_+=in;output_+=out;e.generation=id;
        if(kind==Kind::Load)e.state=State::Requested;
        return Code::Ok;
    }
    // One monotonically increasing tick per commit. Candidate is not exposed.
    Code publish(PrepareResult& p,uint64_t tick){
        if(p.error!=PublishError::None){
            if(p.error==PublishError::MissingHalo)return Code::MissingHalo;
            if(p.error==PublishError::Budget)return Code::Backpressure;
            return Code::Stale;
        }
        auto candidate=p.prepared.preview();
        const size_t charge=rootCharge(*candidate);
        if(!room(charge))return Code::Backpressure;
        // Reserve tracking storage before CAS, not on the publication path.
        roots_.reserve(roots_.size()+1);
        const TrackedRoot tracked{candidate,charge};
        if(store_->commit(p.prepared,tick)!=PublishError::None)return Code::Stale;
        roots_.push_back(tracked);return Code::Ok;
    }
    bool canPrepare(uint64_t tick,size_t extra){
        auto s=store_->read();
        if(tick<=s->tick()||s->transaction()==UINT64_MAX)return false;
        const size_t base=rootCharge(*s);
        return extra<=budget_.rootBytes&&base<=budget_.rootBytes-extra&&room(base+extra);
    }
    bool hasDerivedDependent(Key key)const{
        auto s=store_->read();
        for(const auto& item:s->chunks()){
            auto d=s->derived(item.first);
            if(d)for(const auto& stamp:d->dependencies)if(stamp.key==key)return true;
        }
        return false;
    }
public:
    static std::unique_ptr<Lifecycle> create(Config cfg,std::shared_ptr<const Registry> registry,
                                              Chunks initial,Limits limits={},Budget budget={}){
        // Keep arithmetic and maximum worker allocations explicitly bounded.
        if(!budget.records||!budget.jobs||!budget.running||budget.running>budget.jobs||!budget.inputBytes||!budget.outputBytes||
           budget.roots<2||!budget.rootBytes||initial.size()>budget.records||
           limits.chunks>4096||limits.unitEdgesPerChunk>2*size_t(512)*512+2048||
           limits.totalRuns>4*size_t(512)*512+4096||limits.editedChunks>64)return {};
        auto s=FieldStore::create(cfg,std::move(registry),std::move(initial),limits);
        if(!s)return {};
        auto owner=std::unique_ptr<Lifecycle>(new Lifecycle(std::move(s),limits,budget));
        auto root=owner->store_->read();
        if(rootCharge(*root)>budget.rootBytes)return {};
        owner->roots_.push_back({root,rootCharge(*root)});
        for(const auto& item:root->chunks()){
            Entry e;e.state=State::DataReady;e.expected=item.second->stamp();
            owner->entries_.emplace(item.first,e);
        }
        return owner;
    }
    // External roots are tracked by weak identity even after jobs/owner release.
    // Consumers must not clone Snapshot or retain individual chunks/contours outside
    // their charged root lease; those external allocations cannot be metered here.
    std::shared_ptr<const Snapshot> read()const{return store_->read();}
    const Entry* entry(Key key)const{auto i=entries_.find(key);return i==entries_.end()?nullptr:&i->second;}
    State state(Key key)const{auto e=entry(key);return e?e->state:State::Absent;}
    size_t pending()const{return jobs_.size();}
    size_t running()const{return running_;}
    size_t inputBytes()const{return input_;}
    size_t outputBytes()const{return output_;}
    uint64_t ticket(Key key)const{auto e=entry(key);return e?e->generation:0;}
    a1::Origin currentOrigin()const{return origin_;}
    void setOrigin(a1::Origin o){if(o.revision>origin_.revision&&o.radius>=0)origin_=o;}
    Code request(Stamp expected){
        if(!expected.epoch||!expected.revision)return Code::Invalid;
        auto i=entries_.find(expected.key);
        const bool inserted=i==entries_.end();
        if(inserted){
            if(entries_.size()>=budget_.records)return Code::Backpressure;
            i=entries_.emplace(expected.key,Entry{}).first;
        }
        auto& e=i->second;
        if(e.generation||e.retiring||store_->read()->chunks().count(expected.key))return Code::Busy;
        // A persisted tombstone is bounded and never forgotten/replaced by an older
        // epoch/revision. New epoch/regeneration belongs to a later stage.
        if(e.persisted&&!(e.persisted->stamp==expected))return Code::Stale;
        if(e.expected.epoch&&!(e.expected==expected))return Code::Stale;
        auto code=enqueue(e,Kind::Load,expected,{});
        if(code==Code::Ok)e.expected=expected;
        else if(inserted)entries_.erase(i);
        return code;
    }
    Code requestDerived(Key key,std::optional<a1::Origin> origin={}){
        auto i=entries_.find(key);
        if(i==entries_.end())return Code::Unknown;
        auto& e=i->second;
        if(e.generation||e.retiring||e.gameplayRefs||e.state==State::Active)return Code::Busy;
        auto s=store_->read();
        if(!s->chunks().count(key))return Code::Unknown;
        if(origin&&(!origin->revision||!(*origin==origin_)))return Code::Stale;
        // Unknown halo is a retryable failure, not empty occupancy.
        for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){
            auto k=neighbor(key,x,z);
            if(!k||!s->chunks().count(*k)){e.state=State::Error;return Code::MissingHalo;}
            if(entries_.at(*k).retiring)return Code::Referenced;
        }
        return enqueue(e,Kind::Derive,e.expected,origin);
    }
    std::optional<Work> take(){
        if(running_>=budget_.running)return {};
        for(auto& item:jobs_)if(item.second.phase==Phase::Queued){
            item.second.phase=Phase::Running;++running_;return item.second.work;
        }
        return {};
    }
    Code cancel(uint64_t id){
        auto i=jobs_.find(id);if(i==jobs_.end())return Code::Stale;
        if(i->second.phase==Phase::CancelledRunning)return Code::Ok;
        resetEntry(i->second);
        if(i->second.phase==Phase::Running)i->second.phase=Phase::CancelledRunning;
        else release(i);
        return Code::Ok;
    }
    // Worker returns once, releases Work and result aliases before calling.
    // Cancelled-running reservations are retained until this acknowledgement.
    Code complete(WorkerResult result){
        auto i=jobs_.find(result.generation);
        if(i==jobs_.end())return Code::Stale;
        auto& j=i->second;
        if(j.phase!=Phase::Running&&j.phase!=Phase::CancelledRunning)return Code::Invalid;
        // A worker must transfer exclusive result ownership. Keep reservation
        // charged if an alias still exists; caller may retry completion after release.
        if((result.chunk&&result.chunk.use_count()!=1)||
           (result.contour&&result.contour.use_count()!=1))return Code::Busy;
        if(j.phase==Phase::CancelledRunning){release(i);return Code::Stale;}
        if(!fresh(j)){resetEntry(j);release(i);return Code::Stale;}
        const auto& w=j.work;
        bool valid=result.error==BuildError::None;
        if(w.kind==Kind::Load){
            valid=valid&&result.chunk&&!result.contour&&result.chunk->stamp()==w.expected&&
                  result.chunk->side()==w.root->config().side&&
                  sizeof(Chunk)+result.chunk->allocatedCellBytes()<=w.outputReservation;
            const auto& e=entries_.at(w.expected.key);
            if(valid&&e.persisted)valid=result.chunk->contentHash()==e.persisted->contentHash;
        }else{
            valid=valid&&result.contour&&!result.chunk&&result.contour->owner==w.expected&&
                  result.contour->unitEdges<=w.edgeLimit&&
                  result.contour->runs.capacity()<=(w.outputReservation-sizeof(Contour))/sizeof(Run);
        }
        if(!valid){
            auto& e=entries_.at(w.expected.key);e.state=State::Error;e.generation=0;
            release(i);return result.error==BuildError::MissingHalo?Code::MissingHalo:Code::Invalid;
        }
        --running_;j.phase=Phase::Staged;j.result=std::move(result);return Code::Ok;
    }
    Code commit(uint64_t id,uint64_t tick){
        auto i=jobs_.find(id);if(i==jobs_.end())return Code::Stale;
        auto& j=i->second;
        if(j.phase!=Phase::Staged)return Code::NotReady;
        if(!fresh(j)){resetEntry(j);release(i);return Code::Stale;}
        if(j.work.kind==Kind::Derive){
            for(const auto& stamp:j.result.contour->dependencies){
                auto e=entries_.find(stamp.key);
                if(e==entries_.end()||e->second.retiring){resetEntry(j);release(i);return Code::Referenced;}
            }
        }
        // Preflight reserves one candidate root, even if old roots are externally held.
        if(!canPrepare(tick,j.work.outputReservation+256))return Code::Backpressure;
        auto root=store_->read();const auto key=j.work.expected.key;
        auto p=j.work.kind==Kind::Load?
            store_->prepareResidency(root,root->transaction()+1,tick,{{key,j.result.chunk}},{}):
            store_->prepareDerived(root,root->transaction()+1,tick,key,j.result.contour);
        auto code=publish(p,tick);
        if(code==Code::Ok){
            auto& e=entries_.at(key);e.state=j.work.kind==Kind::Load?State::DataReady:State::DerivedReady;
            e.generation=0;release(i);
        }else if(code!=Code::Backpressure){resetEntry(j);release(i);}
        return code;
    }
    // Only the real durable owner may supply this receipt in production.
    // This checks identity/content, NOT that disk IO happened.
    Code recordDurableReceipt(Receipt receipt){
        auto i=entries_.find(receipt.stamp.key);if(i==entries_.end())return Code::Unknown;
        auto root=store_->read();auto c=root->chunks().find(receipt.stamp.key);
        if(c==root->chunks().end()||!receipt.durableTransaction||
           !(c->second->stamp()==receipt.stamp)||c->second->contentHash()!=receipt.contentHash)return Code::Stale;
        i->second.persisted=receipt;return Code::Ok;
    }
    // The following activation is a test-only modeled acknowledgement.
    Code markActiveForOfflineTest(Key key,bool allConsumersReady){
        auto i=entries_.find(key);if(i==entries_.end())return Code::Unknown;
        if(!allConsumersReady||i->second.state!=State::DerivedReady||i->second.generation)return Code::NotReady;
        i->second.state=State::Active;return Code::Ok;
    }
    Code pinGameplay(Key key){
        auto i=entries_.find(key);if(i==entries_.end())return Code::Unknown;
        if(i->second.state!=State::Active||i->second.gameplayRefs==SIZE_MAX)return Code::NotReady;
        ++i->second.gameplayRefs;return Code::Ok;
    }
    Code unpinGameplay(Key key){
        auto i=entries_.find(key);if(i==entries_.end()||!i->second.gameplayRefs)return Code::Invalid;
        --i->second.gameplayRefs;return Code::Ok;
    }
    Code deactivateForOfflineTest(Key key){
        auto i=entries_.find(key);if(i==entries_.end())return Code::Unknown;
        if(i->second.state!=State::Active||i->second.gameplayRefs)return Code::Referenced;
        i->second.state=State::DerivedReady;return Code::Ok;
    }
    Code dropDerived(Key key,uint64_t tick){
        auto i=entries_.find(key);if(i==entries_.end())return Code::Unknown;
        auto& e=i->second;
        if(e.state==State::Active||e.gameplayRefs||e.generation||e.retiring)return Code::Referenced;
        auto root=store_->read();if(!root->derivedReady(key))return Code::NotReady;
        if(!canPrepare(tick,0))return Code::Backpressure;
        auto p=store_->prepareResidency(root,root->transaction()+1,tick,{}, {},{key});
        auto code=publish(p,tick);if(code==Code::Ok)e.state=State::DataReady;return code;
    }
    Code beginRetire(Key key){
        auto i=entries_.find(key);if(i==entries_.end())return Code::Unknown;
        auto& e=i->second;
        if(e.generation||e.retiring||e.state==State::Active||e.gameplayRefs||hasDerivedDependent(key))return Code::Referenced;
        if(!store_->read()->chunks().count(key))return Code::Unknown;
        if(!e.persisted||!(e.persisted->stamp==e.expected))return Code::Dirty;
        e.retiring=true;e.state=State::Retiring;return Code::Ok;
    }
    Code cancelRetire(Key key){
        auto i=entries_.find(key);if(i==entries_.end()||!i->second.retiring)return Code::NotReady;
        i->second.retiring=false;i->second.state=State::DataReady;return Code::Ok;
    }
    Code finishRetire(Key key,uint64_t tick){
        auto i=entries_.find(key);if(i==entries_.end()||!i->second.retiring)return Code::NotReady;
        if(hasDerivedDependent(key))return Code::Referenced;
        if(!canPrepare(tick,0))return Code::Backpressure;
        auto root=store_->read();
        auto p=store_->prepareResidency(root,root->transaction()+1,tick,{}, {key});
        auto code=publish(p,tick);
        if(code==Code::Ok){i->second.retiring=false;i->second.state=State::Persisted;}
        return code;
    }
    // Offline mutation only; active consumer integration requires joint barrier.
    Code editOffline(const std::vector<Edit>& edits,uint64_t tick){
        if(edits.empty()||edits.size()>limits_.editedChunks)return Code::Invalid;
        for(const auto& item:entries_)if(item.second.state==State::Active||item.second.retiring)return Code::Referenced;
        auto root=store_->read();
        for(const auto& edit:edits){
            auto i=entries_.find(edit.expected.key);
            if(i==entries_.end()||i->second.generation)return Code::Busy;
        }
        // Only affected derived consumers are rebuilt by existing FieldStore.
        size_t affected=0;
        for(const auto& item:root->chunks()){
            auto d=root->derived(item.first);if(!d)continue;
            bool dirty=false;
            for(const auto& stamp:d->dependencies)for(const auto& edit:edits)
                if(stamp.key==edit.expected.key)dirty=true;
            if(dirty)++affected;
        }
        const size_t extra=edits.size()*(sizeof(Chunk)+size_t(root->config().side)*root->config().side*sizeof(MaterialId)+128)+
            affected*(sizeof(Contour)+128+2*limits_.unitEdgesPerChunk*sizeof(Run));
        if(!canPrepare(tick,extra))return Code::Backpressure;
        auto p=store_->prepare(root,root->transaction()+1,tick,edits);
        auto code=publish(p,tick);
        if(code==Code::Ok){
            auto now=store_->read();
            for(const auto& edit:edits){
                auto& e=entries_.at(edit.expected.key);e.expected=now->chunks().at(edit.expected.key)->stamp();
                e.state=now->derivedReady(edit.expected.key)?State::DerivedReady:State::DataReady;
            }
        }
        return code;
    }
};
} // namespace pwg::field::a2
