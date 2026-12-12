#pragma once
#include "WorldField/J1FieldOwner.h"
#include <bit>
#include <span>

// Authenticated-server transport payload, not a transport/authenticator.
// V1 fixed fixture retained byte-for-byte; V2 explicitly selected ActiveSet.
// Canonical LE bytes, explicit previous transition proof; no transport widening.
// Detached immutable snapshots are never a second FieldStore.
namespace pwg::gp050::catchup {class Stage;}
namespace pwg::field::a2 {
namespace j3wire {
enum class Kind:uint8_t {Snapshot=1,Delta=2};
enum class Status {Ok,Invalid,Version,NeedSnapshot,Stale,Conflict,Backpressure};
inline constexpr size_t MaxMessage=1024*1024,MaxPart=16*1024,MaxParts=64;
inline constexpr size_t MaxRemovals=2*size_t(j1prep::Side)*j1prep::Side;
inline constexpr uint16_t Version=1;
inline size_t messageLimit(const ActiveSet& active)noexcept{return active.isLegacy()?MaxMessage:4*MaxMessage;}
inline uint16_t version(const ActiveSet& active)noexcept{return active.isLegacy()?Version:2;}
struct Identity {
    Config config;
    std::shared_ptr<const Registry> registry;
    uint64_t fieldEpoch=0,domainEpoch=0;
    j1::Origin origin;
    ActiveSet active=ActiveSet::legacy();
    // Independently selected F5 product registry policy. Never inferred from
    // field bytes. Existing NP/field fixture callers default to false.
    bool generalizedMaterials=false;
    static constexpr size_t MaxProductMaterials=256;
    bool valid()const noexcept{
        if(!active.accepts(config)||
           (active.isLegacy()&&(config.cellCmNumerator!=10||config.cellCmDenominator!=1))||
           !registry||!fieldEpoch||!domainEpoch||!active.accepts(origin)||!registry->find(0))return false;
        if(!generalizedMaterials)return registry->materials().size()==3&&
            registry->find(7)&&registry->find(42)&&registry->find(7)->solid&&registry->find(42)->solid;
        if(registry->materials().size()<2||registry->materials().size()>MaxProductMaterials+1)return false;
        for(const auto& [id,m]:registry->materials())if(id&&!m.solid)return false;
        return true;
    }
};
struct Writer {
    std::vector<uint8_t> bytes;
    void u(uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)bytes.push_back(uint8_t(v>>(i*8u)));}
    void key(Key k){u(uint64_t(k.x),8);u(uint64_t(k.z),8);}
    void stamp(const Stamp& s){key(s.key);u(s.epoch,8);u(s.revision,8);}
    void digest(const j1::Digest& d){bytes.insert(bytes.end(),d.begin(),d.end());}
};
struct Reader {
    std::span<const uint8_t> bytes;size_t pos=0;bool ok=true;
    uint64_t u(unsigned n)noexcept{
        if(!ok||n>8||n>bytes.size()-pos){ok=false;return 0;}
        uint64_t v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(bytes[pos++])<<(8u*i);return v;
    }
    Key key()noexcept{auto x=u(8);auto z=u(8);return {std::bit_cast<int64_t>(x),std::bit_cast<int64_t>(z)};}
    Stamp stamp()noexcept{Stamp s;s.key=key();s.epoch=u(8);s.revision=u(8);return s;}
    j1::Digest digest()noexcept{j1::Digest d{};for(auto& b:d)b=uint8_t(u(1));return d;}
};
inline j1::Digest hash(std::span<const uint8_t> bytes)noexcept{j1prep::Sha256 h;for(auto b:bytes)h.byte(b);return h.finish();}
inline j1::Digest identityHash(const Config& c,const Registry& reg)noexcept{
    j1prep::Sha256 h;h.ascii("PWG-J3-FIELD-IDENTITY-V1");
    h.u64(c.world);h.u64(c.generatorVersion);h.u64(c.generatorHash);h.u64(c.seed);
    h.u32(c.schema);h.u32(c.cellCmNumerator);h.u32(c.cellCmDenominator);h.u16(c.side);
    h.u64(reg.materials().size());
    for(const auto& item:reg.materials()){
        const auto& m=item.second;h.u16(m.id);h.u16(m.family);h.u16(m.phase);h.u32(m.density);
        h.u32(m.resistance);h.u32(m.traversal);h.u32(m.reaction);h.byte(uint8_t(m.solid));
    }
    return h.finish();
}
inline j1::Digest rootHash(const Snapshot& root)noexcept{
    j1prep::Sha256 h;h.ascii("PWG-J3-PRIOR-ROOT-V1");
    for(auto b:identityHash(root.config(),root.registry()))h.byte(b);
    h.u64(root.transaction());h.u64(root.tick());h.u64(root.chunks().size());
    for(const auto& [key,ch]:root.chunks()){
        (void)key;j1prep::encodeStamp(h,ch->stamp());h.u16(ch->side());
        for(uint16_t z=0;z<ch->side();++z)for(uint16_t x=0;x<ch->side();++x)h.u16(ch->at(x,z));
    }
    return h.finish();
}
inline bool validPrior(const Snapshot& s,const Identity& i)noexcept{
    if(j1prep::validateRoot(s,i.fieldEpoch,i.active)!=j1prep::Error::None||
       identityHash(s.config(),s.registry())!=identityHash(i.config,*i.registry)||
       (!s.transaction()&&s.tick())||(s.transaction()&&s.tick()<s.transaction()))return false;
    size_t runs=0;
    for(const auto& [key,ch]:s.chunks()){
        if(!ch->stamp().revision||(!s.transaction()&&ch->stamp().revision!=1))return false;
        if(!i.active.owns(key)&&ch->stamp().revision!=1)return false;
        auto d=s.derived(key);
        if(bool(d)!=(s.transaction()!=0&&i.active.owns(key)))return false;
        if(d){
            if(d->owner!=ch->stamp()||d->runs.size()>i.active.maxRuns()-runs)return false;
            runs+=d->runs.size();
            for(const auto& st:d->dependencies){auto f=s.chunks().find(st.key);if(f==s.chunks().end()||f->second->stamp()!=st)return false;}
        }
    }
    return true;
}
inline void activation(Writer& w,const j1::ActivationId& a){
    const auto& c=a.content;for(auto v:{c.request.world,c.request.fieldEpoch,c.request.domainEpoch,c.request.id,
        c.baseTx,c.nextTx,c.job,c.geometryRevision})w.u(v,8);
    w.key(c.origin.chunk);w.u(c.origin.revision,8);w.u(uint32_t(c.origin.radius),4);
    w.digest(c.digest);w.u(a.completedDomainTick,8);w.u(a.activationTick,8);w.u(uint64_t(a.nativeOutputFrame),8);
}
inline j1::ActivationId activation(Reader& r)noexcept{
    j1::ActivationId a;auto& c=a.content;c.request={r.u(8),r.u(8),r.u(8),r.u(8)};
    c.baseTx=r.u(8);c.nextTx=r.u(8);c.job=r.u(8);c.geometryRevision=r.u(8);
    c.origin.chunk=r.key();c.origin.revision=r.u(8);c.origin.radius=std::bit_cast<int32_t>(uint32_t(r.u(4)));
    c.digest=r.digest();a.completedDomainTick=r.u(8);a.activationTick=r.u(8);a.nativeOutputFrame=std::bit_cast<int64_t>(r.u(8));return a;
}
inline bool validId(const j1::ActivationId& a,const Identity& i,uint64_t priorTick)noexcept{
    const auto& c=a.content;
    return c.request.world==i.config.world&&c.request.fieldEpoch==i.fieldEpoch&&c.request.domainEpoch==i.domainEpoch&&
        c.origin==i.origin&&c.baseTx!=UINT64_MAX&&c.nextTx==c.baseTx+1&&c.job&&c.geometryRevision&&
        a.completedDomainTick!=UINT64_MAX&&a.activationTick==a.completedDomainTick+1&&a.nativeOutputFrame>=0&&
        priorTick<=a.completedDomainTick&&a.activationTick>priorTick&&
        (c.baseTx?(c.request.id!=0&&priorTick>=c.baseTx):(c.request.id==0&&priorTick==0&&a.activationTick==1));
}
inline void metadata(Writer& w,const j1::ContentView& c){
    w.u(c.owners.size(),1);
    for(const auto& m:c.owners){w.stamp(m.owner);for(const auto& s:m.halo)w.stamp(s);}
    w.u(c.totalCells,4);w.u(c.totalRuns,2);w.u(c.sink.size(),2);
    for(const auto& s:c.sink){w.u(s.id,2);w.u(s.removed,8);}
    w.u(c.invalidated.size(),2);
    for(const auto& f:c.invalidated){
        w.u(f.fieldEpoch,8);w.key(f.owner);for(const auto& s:f.halo)w.stamp(s);
        w.u(uint32_t(f.start.x),4);w.u(uint32_t(f.start.z),4);w.u(f.direction,1);w.u(f.originRevision,8);
    }
}
} // namespace j3wire

class J3FieldCodec {
    using Kind=j3wire::Kind;using Status=j3wire::Status;using Identity=j3wire::Identity;
    using Writer=j3wire::Writer;using Reader=j3wire::Reader;
    static constexpr size_t WorkBytes=32*1024*1024;
    static Limits limits(const ActiveSet& active){return active.fieldLimits();}
    static j1::Root prior(Reader& r,const Identity& i,uint64_t tx,uint64_t tick){
        const auto& active=i.active;const auto side=active.side();
        if(r.u(1)!=active.resident().size())return {};
        auto s=std::make_shared<Snapshot>();s->config_=i.config;s->registry_=i.registry;s->tx_=tx;s->tick_=tick;
        // Exact canonical order x then z. No missing chunks synthesized.
        for(auto key:active.resident()){
            auto st=r.stamp();if(!r.ok||st.key!=key||st.epoch!=i.fieldEpoch||!st.revision||r.u(2)!=side)return {};
            if(r.bytes.size()-r.pos<2*size_t(side)*side)return {};
            std::vector<MaterialId> cells;cells.reserve(size_t(side)*side);
            for(size_t n=0;n<size_t(side)*side;++n){auto m=uint16_t(r.u(2));if(!i.registry->find(m))return {};cells.push_back(m);}
            auto ch=Chunk::create(st,side,std::move(cells),*i.registry);if(!ch)return {};
            s->chunks_.emplace(st.key,std::move(ch));
        }
        if(tx){
            size_t runs=0;
            for(auto key:active.owners()){
                auto c=contours(s->chunks_,key,side,*i.registry,limits(active).unitEdgesPerChunk);
                if(c.error!=BuildError::None||!c.value||c.value->runs.size()>active.maxRuns()-runs)return {};
                runs+=c.value->runs.size();s->derived_.emplace(key,std::move(c.value));
            }
        }
        return j3wire::validPrior(*s,i)?s:j1::Root{};
    }
    static bool onlyRemoval(const Snapshot& old,const Snapshot& next,const ActiveSet& active)noexcept{
        const auto side=active.side();
        if(old.chunks().size()!=active.resident().size()||next.chunks().size()!=active.resident().size())return false;
        for(const auto& [k,c]:old.chunks()){
            auto n=next.chunks().find(k);
            if(n==next.chunks().end()||!n->second||n->second->stamp().epoch!=c->stamp().epoch||
               n->second->stamp().revision<c->stamp().revision)return false;
            bool changed=false;
            for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x){
                auto a=c->at(x,z),b=n->second->at(x,z);
                if(a==b)continue;
                changed=true;
                auto m=old.registry().find(a);
                if(!active.owns(k)||!m||!m->solid||b!=0)return false;
            }
            if(changed!=(n->second->stamp().revision>c->stamp().revision))return false;
        }
        return true;
    }
public:
    class Verified final {
        friend class J3FieldCodec;
        uint16_t version_;Kind kind_;j1::BoundLease bound_;j1::Root expected_;j1::Digest packet_;
        Verified(uint16_t version,Kind k,j1::BoundLease b,j1::Root old,j1::Digest packet):
            version_(version),kind_(k),bound_(std::move(b)),expected_(std::move(old)),packet_(packet){}
    public:
        uint16_t wireVersion()const noexcept{return version_;}
        Kind kind()const noexcept{return kind_;}
        const j1::BoundLease& bound()const noexcept{return bound_;}
        const j1::Root& expectedLocal()const noexcept{return expected_;}
        const j1::Digest& packetHash()const noexcept{return packet_;}
    };
    using Lease=std::shared_ptr<const Verified>;
    struct Decoded {Status status=Status::Invalid;Lease value;};
    // Server passes its actual committed BoundLease, including immediately
    // prior immutable root. No re-encoding from only the current occupancy.
    static std::optional<std::vector<uint8_t>> encode(const j1::BoundLease& b,Kind kind,const ActiveSet& active=ActiveSet::legacy(),bool generalizedMaterials=false){
        const auto side=active.side();
        try{
            if(!b||!b->source||!b->source->base||!b->source->unboundPreview||!b->finalRoot||
               (kind!=Kind::Snapshot&&kind!=Kind::Delta))return {};
            const auto& c=*b->source;const auto& old=*c.base;const auto& next=*b->finalRoot;
            Identity i{old.config(),old.registry_,b->id.content.request.fieldEpoch,b->id.content.request.domainEpoch,b->id.content.origin,active,generalizedMaterials};
            if(!i.valid()||!j3wire::validPrior(old,i)||!j3wire::validPrior(next,i)||
               !j3wire::validId(b->id,i,old.tick())||!(c.id==b->id.content)||
               old.transaction()!=c.id.baseTx||next.transaction()!=c.id.nextTx||next.tick()!=b->id.activationTick||
               !J1FieldOwner::equivalent(*c.unboundPreview,next)||c.owners.size()!=active.owners().size()||
               c.totalRuns>active.maxRuns()||c.totalCells!=active.cells()||c.sink.size()>(generalizedMaterials?Identity::MaxProductMaterials:2)||c.invalidated.size()>active.maxRuns()||
               j1prep::canonicalDigest(c)!=c.id.digest||!onlyRemoval(old,next,active)||
               (kind==Kind::Delta&&!old.transaction()))return {};
            Writer w;w.bytes.reserve(kind==Kind::Snapshot?512*1024:4096);
            w.u(0x33465750u,4);w.u(j3wire::version(active),2);w.u(uint8_t(kind),1);w.u(0,1);
            j3wire::activation(w,b->id);w.digest(j3wire::identityHash(i.config,*i.registry));
            w.u(old.tick(),8);w.digest(j3wire::rootHash(old));
            if(kind==Kind::Snapshot){
                w.u(active.resident().size(),1);
                for(const auto& [key,ch]:old.chunks()){
                    (void)key;w.stamp(ch->stamp());w.u(ch->side(),2);
                    for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x)w.u(ch->at(x,z),2);
                }
            }
            size_t countAt=w.bytes.size();w.u(0,4);size_t count=0;
            for(size_t n=0;n<active.owners().size();++n){
                auto key=active.owners()[n];const auto& a=*old.chunks().at(key);const auto& d=*next.chunks().at(key);
                size_t removed=0;
                for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x)if(a.at(x,z)!=d.at(x,z)){
                    ++removed;++count;w.u(n,1);w.u(size_t(z)*side+x,2);w.u(a.at(x,z),2);
                }
                if(old.transaction()){
                    if(removed){
                        if(a.stamp().revision==UINT64_MAX||d.stamp().revision!=a.stamp().revision+1)return {};
                    }else if(d.stamp()!=a.stamp())return {};
                }else if(removed||d.stamp()!=a.stamp())return {};
            }
            if(count>j3wire::MaxRemovals||(!old.transaction()&&count))return {};
            for(unsigned n=0;n<4;++n)w.bytes[countAt+n]=uint8_t(count>>(8u*n));
            j3wire::metadata(w,c);
            if(w.bytes.size()>j3wire::messageLimit(active))return {};
            return std::move(w.bytes);
        }catch(...){return {};}
    }
private:
    // Only the independently verified J1 catch-up Stage may promote its
    // final opaque lease to a fresh-install snapshot. The exact immutable
    // BoundLease is retained; no reconstructed or unverified root admitted.
    friend class pwg::gp050::catchup::Stage;
    static Lease forCatchupInitial(const Lease& v,const Identity& identity){
        try{
            if(!v||!identity.valid()||!identity.generalizedMaterials||identity.active.isLegacy()||
               v->wireVersion()!=j3wire::version(identity.active)||!v->bound()||
               !v->bound()->source||!v->bound()->finalRoot||
               v->bound()->id.content.request.domainEpoch!=identity.domainEpoch||
               !j3wire::validPrior(*v->bound()->finalRoot,identity))return {};
            if(v->kind()==Kind::Snapshot&&!v->expectedLocal())return v;
            if(v->kind()!=Kind::Delta||!v->expectedLocal()||
               v->expectedLocal()!=v->bound()->source->base)return {};
            // Canonical snapshot hash, not the last delta packet hash:
            // future duplicate/conflict detection uses the existing codec.
            auto bytes=encode(v->bound(),Kind::Snapshot,identity.active,true);
            if(!bytes)return {};
            return Lease(new Verified(v->wireVersion(),Kind::Snapshot,v->bound(),{},j3wire::hash(*bytes)));
        }catch(...){return {};}
    }
public:
    // NP10 successor-only transport projection. The unchanged canonical
    // delta contains a deterministic metadata suffix which decode already
    // independently re-derives with the authority worker. Keep the exact
    // request/header/removal prefix and SHA256 of the entire canonical
    // message. The receiver MUST reproduce and hash that whole message.
    // No alternative authoritative content or relaxed material/revision
    // check; snapshots and ordinary canonical decode remain unchanged.
    static std::optional<std::vector<uint8_t>> projectDelta(std::span<const uint8_t> bytes,const ActiveSet& active){
        try{
            if(active.isLegacy()||bytes.size()<228||bytes.size()>j3wire::messageLimit(active))return {};
            Reader r{bytes};
            if(r.u(4)!=0x33465750u||r.u(2)!=j3wire::version(active)||
               r.u(1)!=uint8_t(Kind::Delta)||r.u(1))return {};
            const auto id=j3wire::activation(r);
            if(!id.content.baseTx||id.content.nextTx!=id.content.baseTx+1)return {};
            (void)r.digest();(void)r.u(8);(void)r.digest();
            const auto n=r.u(4);
            if(!r.ok||!n||n>j3wire::MaxRemovals||n>(bytes.size()-r.pos)/5)return {};
            const size_t end=r.pos+size_t(n)*5;
            if(bytes.size()-end<=j1::Digest{}.size())return {};
            std::vector<uint8_t> out(bytes.begin(),bytes.begin()+end);
            const auto hash=j3wire::hash(bytes);out.insert(out.end(),hash.begin(),hash.end());
            return out;
        }catch(...){return {};}
    }
    // Worker-safe: no mutable store or UObject. Only authenticated server
    // messages; trusted identity supplied independently by D5 handshake.
    // allowSnapshot is an explicit admission/resync decision, not a packet bit.
    static Decoded decode(std::span<const uint8_t> bytes,const Identity& i,j1::Root local,bool allowSnapshot,bool projectedDelta=false){
        const auto& active=i.active;const auto side=active.side();
        try{
            if(bytes.size()>j3wire::messageLimit(active))return {Status::Backpressure,{}};
            if(!i.valid()||bytes.size()<220)return {};
            Reader r{bytes};
            if(r.u(4)!=0x33465750u)return {};
            if(r.u(2)!=j3wire::version(active))return {Status::Version,{}};
            auto kind=Kind(uint8_t(r.u(1)));
            if((kind!=Kind::Snapshot&&kind!=Kind::Delta)||r.u(1)||
               (projectedDelta&&(kind!=Kind::Delta||active.isLegacy()||allowSnapshot)))return {};
            auto id=j3wire::activation(r);
            auto config=r.digest();auto tick=r.u(8);auto baseHash=r.digest();
            if(!r.ok||config!=j3wire::identityHash(i.config,*i.registry)||!j3wire::validId(id,i,tick))return {};
            const auto& c=id.content;
            if(local&&!j3wire::validPrior(*local,i))return {Status::Conflict,{}};
            if(local&&c.nextTx<=local->transaction())return {Status::Stale,{}};
            if(local&&id.activationTick<=local->tick())return {Status::Stale,{}};
            if(kind==Kind::Snapshot&&!allowSnapshot)return {Status::NeedSnapshot,{}};
            j1::Root base;
            if(kind==Kind::Snapshot){
                base=prior(r,i,c.baseTx,tick);
                if(!base||j3wire::rootHash(*base)!=baseHash)return {};
                if(local&&local->transaction()==c.baseTx){
                    if(j3wire::rootHash(*local)!=baseHash)return {Status::Conflict,{}};
                    base=local; // exact local root, not merely equal reconstructed data
                }else if(local&&(local->transaction()>c.baseTx||local->tick()>tick||!onlyRemoval(*local,*base,active)))
                    return {Status::Conflict,{}};
            }else{
                if(!local||!c.baseTx||local->transaction()!=c.baseTx)return {Status::NeedSnapshot,{}};
                if(local->tick()!=tick||j3wire::rootHash(*local)!=baseHash)return {Status::Conflict,{}};
                base=local;
            }
            auto n=r.u(4);
            if(!r.ok||n>j3wire::MaxRemovals||n>(r.bytes.size()-r.pos)/5||
               (c.baseTx?!n:n!=0))return {};
            j1::Request req;req.key=c.request;req.baseTransaction=c.baseTx;
            req.cells.reserve(size_t(n));
            for(size_t k=0;k<n;++k){
                auto owner=r.u(1),index=r.u(2);auto material=uint16_t(r.u(2));
                if(!r.ok||owner>=active.owners().size()||index>=size_t(side)*side)return {};
                auto key=active.owners()[size_t(owner)];
                req.cells.push_back({{key,uint16_t(index%side),uint16_t(index/side)},base->chunks().at(key)->stamp(),material});
            }
            // Projection has exactly one fixed-size digest after the
            // complete removal list. Reject truncation/extra bytes before work.
            const auto prefix=r.pos;
            if(projectedDelta&&(!r.ok||bytes.size()-prefix!=j1::Digest{}.size()))return {};
            // Detached capture uses opaque identity only; Prepared is never
            // committed into a temporary store. Reuse actual authority worker.
            FieldStore::Capture cap(base,limits(active),base.get());
            j1::FixtureLimits budget{active.owners().size(),active.resident().size(),active.maxRuns(),active.cells(),1};
            auto prepared=J1FieldOwner::work(cap,req,c.origin,c.job,c.geometryRevision,WorkBytes,budget,active);
            if(prepared.code!=j1::Code::Ok||!prepared.content||
               !(prepared.content->id==c))return {};
            auto root=std::make_shared<Snapshot>(*prepared.content->unboundPreview);root->tick_=id.activationTick;
            auto bound=std::make_shared<j1::BoundView>(j1::BoundView{id,prepared.content,root});
            // Independent canonical re-encode validates every transmitted
            // manifest/halo, sink, invalidation, order/count and trailing byte.
            // No metadata arrays allocated from untrusted count fields.
            auto canonical=encode(bound,kind,active,i.generalizedMaterials);
            if(!canonical)return {};
            const auto canonicalHash=j3wire::hash(*canonical);
            if(projectedDelta){
                if(canonical->size()<=bytes.size()||prefix>canonical->size()||
                   !std::equal(bytes.begin(),bytes.begin()+prefix,canonical->begin())||
                   !std::equal(bytes.begin()+prefix,bytes.end(),canonicalHash.begin()))return {};
            }else if(canonical->size()!=bytes.size()||!std::equal(bytes.begin(),bytes.end(),canonical->begin()))return {};
            return {Status::Ok,Lease(new Verified(j3wire::version(active),kind,std::move(bound),std::move(local),canonicalHash))};
        }catch(const std::bad_alloc&){return {Status::Backpressure,{}};}
        catch(...){return {};}
    }
};
} // namespace pwg::field::a2
