#pragma once
#include "Contour.h"
#include <atomic>

namespace pwg::field {
namespace a2 { class Lifecycle; class J3FieldCodec; class J3ReplicaOwner; class J1FieldOwner; }
struct Limits {size_t chunks=256,editedChunks=16,unitEdgesPerChunk=65536,totalRuns=65536;};
struct CellEdit {uint16_t x=0,z=0;MaterialId material=0;};
struct Edit {Stamp expected;std::vector<CellEdit> cells;};
enum class PublishError {None,Invalid,Conflict,WrongTick,AlreadyCommitted,MissingChunk,MissingHalo,Budget,Overflow,Topology};
// Runtime-only handle. Retains its immutable bundle; never serialize a pointer.
class FeatureRef {
    friend class Snapshot;
    std::shared_ptr<const Contour> bundle_;
    size_t index_=0;
public:
    FeatureRef()=default;
};
class Snapshot {
    friend class FieldStore;
    friend class a2::J3FieldCodec;
    Config config_;std::shared_ptr<const Registry> registry_;
    Chunks chunks_;std::map<Key,std::shared_ptr<const Contour>> derived_;
    uint64_t tx_=0,tick_=0;
public:
    const Config& config()const{return config_;}
    const Registry& registry()const{return *registry_;}
    const Chunks& chunks()const{return chunks_;}
    uint64_t transaction()const{return tx_;}
    uint64_t tick()const{return tick_;}
    std::shared_ptr<const Contour> derived(Key k)const{
        auto i=derived_.find(k);return i==derived_.end()?nullptr:i->second;
    }
    bool derivedReady(Key k)const{return bool(derived(k));}
    FeatureRef feature(Key k,size_t index)const{
        FeatureRef result;auto bundle=derived(k);
        if(bundle&&index<bundle->runs.size()){result.bundle_=std::move(bundle);result.index_=index;}
        return result;
    }
    const Run* resolve(const FeatureRef& feature)const{
        if(!feature.bundle_)return nullptr;
        auto current=derived(feature.bundle_->owner.key);
        if(current!=feature.bundle_||feature.index_>=current->runs.size())return nullptr;
        return &current->runs[feature.index_];
    }
};
class Prepared {
    friend class FieldStore;
    friend class a2::J3ReplicaOwner;
    friend class a2::J1FieldOwner;
    std::shared_ptr<const Snapshot> base_,next_;
    const void* owner_=nullptr;
public:
    Prepared()=default;
    Prepared(const Prepared&)=delete;Prepared& operator=(const Prepared&)=delete;
    Prepared(Prepared&&)=default;Prepared& operator=(Prepared&&)=default;
    std::shared_ptr<const Snapshot> preview()const{return next_;} // never install in gameplay before commit
};
struct PrepareResult {PublishError error=PublishError::Invalid;Prepared prepared;};
class FieldStore {
    friend class a2::Lifecycle;
    friend class a2::J3FieldCodec;
    friend class a2::J3ReplicaOwner;
#if defined(__cpp_lib_atomic_shared_ptr) && __cpp_lib_atomic_shared_ptr >= 201711L
    std::atomic<std::shared_ptr<const Snapshot>> current_;
#else
    std::shared_ptr<const Snapshot> current_;
#endif
    const Limits limits_;
    FieldStore(std::shared_ptr<const Snapshot> initial,Limits l):current_(std::move(initial)),limits_(l){}
    static bool validChunks(const Config& cfg,const Registry& r,const Chunks& chunks){
        for(const auto& item:chunks){
            const auto& c=item.second;
            if(!c||c->stamp().key!=item.first||c->side()!=cfg.side)return false;
            for(uint16_t z=0;z<cfg.side;++z)for(uint16_t x=0;x<cfg.side;++x)
                if(!r.find(c->at(x,z)))return false;
        }
        return true;
    }
    // J1 owner-only precommit tick bind: no geometry rebuild, no publication.
    // The source is still immutable and retains its provisional tick.
    PrepareResult bindPreparedTick(const Prepared& source,uint64_t actualTick)const{
        PrepareResult out;
        if(source.owner_!=this||!source.base_||!source.next_)return out;
        if(source.base_!=read()){out.error=PublishError::Conflict;return out;}
        if(actualTick<=source.base_->tick_){out.error=PublishError::WrongTick;return out;}
        auto next=std::make_shared<Snapshot>(*source.next_);
        next->tick_=actualTick;
        out.prepared.base_=source.base_;
        out.prepared.next_=std::move(next);
        out.prepared.owner_=this;
        out.error=PublishError::None;
        return out;
    }
public:
    static std::unique_ptr<FieldStore> create(Config cfg,std::shared_ptr<const Registry> registry,
                                              Chunks data,Limits limits={}){
        if(!cfg.valid()||!registry||data.size()>limits.chunks||
           !limits.editedChunks||!limits.unitEdgesPerChunk||!limits.totalRuns||
           !validChunks(cfg,*registry,data))return {};
        auto s=std::make_shared<Snapshot>();s->config_=cfg;s->registry_=std::move(registry);s->chunks_=std::move(data);
        // Initial chunks are DataReady, NOT implicitly collision-ready.
        return std::unique_ptr<FieldStore>(new FieldStore(std::move(s),limits));
    }
    std::shared_ptr<const Snapshot> read()const noexcept{
#if defined(__cpp_lib_atomic_shared_ptr) && __cpp_lib_atomic_shared_ptr >= 201711L
        return current_.load();
#else
        return std::atomic_load(&current_);
#endif
    }
    // A worker carries an immutable root, bounded limits and opaque store
    // identity, never a pointer it may dereference after owner destruction.
    class Capture {
        friend class FieldStore;
        friend class a2::J3FieldCodec;
        std::shared_ptr<const Snapshot> base_;
        Limits limits_;
        const void* owner_=nullptr;
        Capture(std::shared_ptr<const Snapshot> b,Limits l,const void* o):
            base_(std::move(b)),limits_(l),owner_(o){}
    public:
        const std::shared_ptr<const Snapshot>& root()const noexcept{return base_;}
        PrepareResult prepare(uint64_t tx,uint64_t tick,const std::vector<Edit>& edits,
                              const std::vector<Key>& activate={})const{
            return FieldStore::prepareCaptured(base_,tx,tick,edits,activate,limits_,owner_);
        }
    };
    std::optional<Capture> captureForPreparation(const std::shared_ptr<const Snapshot>& base)const{
        if(!base||base!=read())return {};
        return Capture(base,limits_,this);
    }
    // Legacy callers retain the original stale-base admission check.
    PrepareResult prepare(std::shared_ptr<const Snapshot> base,uint64_t tx,uint64_t tick,
                          const std::vector<Edit>& edits,const std::vector<Key>& activate={})const{
        auto captured=captureForPreparation(base);
        if(!captured){PrepareResult r;r.error=PublishError::Conflict;return r;}
        return captured->prepare(tx,tick,edits,activate);
    }
private:
    static PrepareResult prepareCaptured(std::shared_ptr<const Snapshot> base,uint64_t tx,uint64_t tick,
                        const std::vector<Edit>& edits,const std::vector<Key>& activate,
                        const Limits& limits,const void* owner){
        PrepareResult out;
        if(!base||!owner){out.error=PublishError::Invalid;return out;}
        if(!tx||tx<=base->tx_||tick<=base->tick_||edits.size()>limits.editedChunks||
           activate.size()>limits.chunks){out.error=PublishError::Invalid;return out;}
        auto next=std::make_shared<Snapshot>(*base);
        std::set<Key> changed,build;
        for(const auto& e:edits){
            if(!changed.insert(e.expected.key).second){out.error=PublishError::Invalid;return out;}
            auto i=next->chunks_.find(e.expected.key);
            if(i==next->chunks_.end()){out.error=PublishError::MissingChunk;return out;}
            if(!(i->second->stamp()==e.expected)){out.error=PublishError::Conflict;return out;}
            if(e.expected.revision==UINT64_MAX){out.error=PublishError::Overflow;return out;}
            const auto n=base->config_.side;
            if(e.cells.empty()||e.cells.size()>size_t(n)*n){out.error=PublishError::Invalid;return out;}
            auto cells=i->second->copyCells();std::set<size_t> seen;
            for(const auto& cell:e.cells){
                if(cell.x>=n||cell.z>=n||!base->registry_->find(cell.material)){
                    out.error=PublishError::Invalid;return out;
                }
                const size_t index=size_t(cell.z)*n+cell.x;
                if(!seen.insert(index).second){out.error=PublishError::Invalid;return out;}
                cells[index]=cell.material;
            }
            Stamp stamp=e.expected;++stamp.revision;
            i->second=Chunk::create(stamp,n,std::move(cells),*base->registry_);
            if(!i->second){out.error=PublishError::Invalid;return out;}
        }
        for(auto key:activate){
            if(!next->chunks_.count(key)){out.error=PublishError::MissingChunk;return out;}
            build.insert(key);
        }
        // Every published consumer whose halo changed is rebuilt in THIS transaction.
        // Thus its own revision may stay unchanged while its dependency bundle changes.
        for(const auto& item:base->derived_)
            for(const auto& stamp:item.second->dependencies)
                if(changed.count(stamp.key)){build.insert(item.first);break;}
        for(auto key:build){
            auto c=contours(next->chunks_,key,base->config_.side,*base->registry_,limits.unitEdgesPerChunk);
            if(c.error!=BuildError::None){
                switch(c.error){
                case BuildError::MissingHalo:out.error=PublishError::MissingHalo;break;
                case BuildError::AddressOverflow:out.error=PublishError::Overflow;break;
                case BuildError::EdgeBudget:out.error=PublishError::Budget;break;
                case BuildError::Topology:out.error=PublishError::Topology;break;
                default:out.error=PublishError::Invalid;break;
                }
                return out;
            }
            next->derived_[key]=std::move(c.value);
        }
        size_t runs=0;
        for(const auto& item:next->derived_){
            if(item.second->runs.size()>limits.totalRuns-runs){out.error=PublishError::Budget;return out;}
            runs+=item.second->runs.size();
        }
        next->tx_=tx;next->tick_=tick;
        out.prepared.base_=std::move(base);out.prepared.next_=std::move(next);out.prepared.owner_=owner;
        out.error=PublishError::None;return out;
    }
public:
    // Residency-only candidate. Caller is the sole lifecycle owner and must check
    // durability, external references and active consumers before requesting removal.
    // No implicit air, epoch advance, replacement or regeneration.
    PrepareResult prepareResidency(std::shared_ptr<const Snapshot> base,uint64_t tx,uint64_t tick,
                    const Chunks& loads,const std::vector<Key>& retire,
                    const std::vector<Key>& dropDerived={})const{
        PrepareResult out;
        if(!base||base!=read()){out.error=PublishError::Conflict;return out;}
        if(!tx||tx<=base->tx_||tick<=base->tick_||
           loads.size()>limits_.editedChunks||retire.size()>limits_.editedChunks||
           dropDerived.size()>limits_.editedChunks||!validChunks(base->config_,*base->registry_,loads)){
            out.error=PublishError::Invalid;return out;
        }
        auto next=std::make_shared<Snapshot>(*base);
        std::set<Key> removed,drop;
        for(auto key:dropDerived){
            if(!drop.insert(key).second||!next->derived_.erase(key)){out.error=PublishError::Invalid;return out;}
        }
        for(auto key:retire){
            if(!removed.insert(key).second||!next->chunks_.count(key)){out.error=PublishError::MissingChunk;return out;}
            if(next->derived_.count(key)){out.error=PublishError::Conflict;return out;}
            for(const auto& item:next->derived_)for(const auto& s:item.second->dependencies)
                if(s.key==key){out.error=PublishError::Conflict;return out;}
            next->chunks_.erase(key);
        }
        for(const auto& item:loads){
            if(removed.count(item.first)||!next->chunks_.emplace(item).second){out.error=PublishError::Conflict;return out;}
            if(next->chunks_.size()>limits_.chunks){out.error=PublishError::Budget;return out;}
        }
        next->tx_=tx;next->tick_=tick;
        out.prepared.base_=std::move(base);out.prepared.next_=std::move(next);out.prepared.owner_=this;
        out.error=PublishError::None;return out;
    }
    // Trusted portable worker output, NOT a deserialization boundary. No rerun of
    // contour extraction: exact root and all nine dependency stamps must match.
    PrepareResult prepareDerived(std::shared_ptr<const Snapshot> base,uint64_t tx,uint64_t tick,
                                  Key key,std::shared_ptr<const Contour> value)const{
        PrepareResult out;
        if(!base||base!=read()){out.error=PublishError::Conflict;return out;}
        if(!value||!tx||tx<=base->tx_||tick<=base->tick_||value->owner.key!=key||
           value->unitEdges>limits_.unitEdgesPerChunk||value->runs.size()>value->unitEdges){
            out.error=PublishError::Invalid;return out;
        }
        for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){
            auto k=neighbor(key,x,z);
            if(!k){out.error=PublishError::Overflow;return out;}
            auto i=base->chunks_.find(*k);
            if(i==base->chunks_.end()){out.error=PublishError::MissingHalo;return out;}
            if(!(value->dependencies[size_t((z+1)*3+x+1)]==i->second->stamp())){
                out.error=PublishError::Conflict;return out;
            }
        }
        if(!(value->owner==value->dependencies[4])){out.error=PublishError::Invalid;return out;}
        size_t runs=value->runs.size();
        if(runs>limits_.totalRuns){out.error=PublishError::Budget;return out;}
        for(const auto& item:base->derived_)if(item.first!=key){
            if(item.second->runs.size()>limits_.totalRuns-runs){out.error=PublishError::Budget;return out;}
            runs+=item.second->runs.size();
        }
        auto next=std::make_shared<Snapshot>(*base);
        next->derived_[key]=std::move(value);next->tx_=tx;next->tick_=tick;
        out.prepared.base_=std::move(base);out.prepared.next_=std::move(next);out.prepared.owner_=this;
        out.error=PublishError::None;return out;
    }
    // Call ONLY at the coordinator's tick boundary, before any consumer steps.
    // Atomicity here covers canonical data + derived descriptors, NOT external solver installation.
    PublishError commit(const Prepared& p,uint64_t currentTick)noexcept{
        if(p.owner_!=this||!p.base_||!p.next_)return PublishError::Invalid;
        auto expected=read();
        if(expected==p.next_)return PublishError::AlreadyCommitted;
        if(currentTick!=p.next_->tick_)return PublishError::WrongTick;
        if(expected!=p.base_)return PublishError::Conflict;
#if defined(__cpp_lib_atomic_shared_ptr) && __cpp_lib_atomic_shared_ptr >= 201711L
        return current_.compare_exchange_strong(expected,p.next_)?
            PublishError::None:PublishError::Conflict;
#else
        return std::atomic_compare_exchange_strong(&current_,&expected,p.next_)?
            PublishError::None:PublishError::Conflict;
#endif
    }
};
} // namespace pwg::field
