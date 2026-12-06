#pragma once
#include "LifecycleA2.h"

// A-owned portable preparation for the isolated J1 fixture. No shared seam
// declarations, commit permission, UE objects, physics or active publication.
// The real joint owner supplies its existing Lifecycle-owned FieldStore.
namespace pwg::field::a2::j1prep {
inline constexpr uint16_t Side=128;
inline constexpr size_t ResidentChunks=12, MaxRuns=128;
inline constexpr size_t MaxResidentCells=512*1024;
inline constexpr std::array<Key,2> Owners{{{-1,0},{0,0}}};
enum class Error { None, Invalid, Stale, MissingHalo, Bounds, Topology };
struct Removal {
    Address address;
    Stamp expected;
    MaterialId solid=0;
};
struct RemovalPlan {
    std::vector<Edit> edits;
    std::map<MaterialId,uint64_t> sink; // exact count, sorted by stable ID
};
struct InvalidatedRun {
    Stamp owner;
    std::array<Stamp,9> halo;
    Run descriptor;
};
struct Content {
    Prepared prepared;
    std::shared_ptr<const Snapshot> base;
    std::vector<a1::GeometryPacket> geometry;
    std::vector<a1::RenderPacket> render;
    std::vector<InvalidatedRun> invalidated;
    std::map<MaterialId,uint64_t> sink;
    size_t cells=0,runs=0,chargedBytes=0;
};
struct Result {
    Error error=Error::Invalid;
    std::optional<Content> content;
};
inline bool ownerKey(Key k) noexcept{return k==Owners[0]||k==Owners[1];}
inline bool sameRun(const Run& a,const Run& b) noexcept{
    return a.ghostBefore==b.ghostBefore&&a.a==b.a&&a.b==b.b&&
           a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
}
// A stable descriptor is meaningful only with the full exact dependency bundle.
inline bool resolveExact(const Snapshot& root,const InvalidatedRun& feature,Run& out) noexcept{
    auto c=root.derived(feature.owner.key);
    if(!c||!(c->owner==feature.owner)||c->dependencies!=feature.halo)return false;
    for(const auto& stamp:feature.halo){
        auto i=root.chunks().find(stamp.key);
        if(i==root.chunks().end()||!(i->second->stamp()==stamp))return false;
    }
    for(const auto& run:c->runs)if(sameRun(run,feature.descriptor)){out=run;return true;}
    return false;
}
inline bool validConfig(const Config& cfg) noexcept{
    return cfg.valid()&&cfg.side==Side&&
           uint64_t(cfg.cellCmNumerator)==10ULL*cfg.cellCmDenominator;
}
inline bool validOrigin(const a1::Origin& origin) noexcept{
    return origin.chunk==Key{0,0}&&origin.revision!=0&&origin.radius==2;
}
inline Error validateRoot(const Snapshot& root,uint64_t epoch) noexcept{
    if(!epoch||!validConfig(root.config())||root.chunks().size()>ResidentChunks)return Error::Invalid;
    for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
        Key k{x,z};
        auto i=root.chunks().find(k);
        if(i==root.chunks().end())return Error::MissingHalo;
        if(!i->second||i->second->stamp().epoch!=epoch||
           i->second->side()!=Side||i->second->stamp().key!=k||
           (!ownerKey(k)&&root.derivedReady(k)))return Error::Stale;
    }
    return Error::None;
}
// Pure fixture generator. floor dimensions are parameters, not measured AST
// capsule values or production tuning. All halo chunks contain explicit data.
inline Chunks fixture(const Config& cfg,const Registry& registry,uint64_t epoch,
                      uint16_t floorBottom,uint16_t floorThickness,
                      MaterialId leftSolid,MaterialId rightSolid){
    const auto* l=registry.find(leftSolid);
    const auto* r=registry.find(rightSolid);
    if(!validConfig(cfg)||!epoch||!l||!r||!l->solid||!r->solid||leftSolid==rightSolid||
       !floorBottom||!floorThickness||uint32_t(floorBottom)+floorThickness>=Side)return {};
    Chunks result;
    for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
        Key k{x,z};
        std::vector<MaterialId> cells(size_t(Side)*Side,0);
        if(z==0){
            for(uint16_t j=floorBottom;j<uint32_t(floorBottom)+floorThickness;++j)
                for(uint16_t i=0;i<Side;++i)
                    cells[size_t(j)*Side+i]=x<0?leftSolid:rightSolid;
        }
        auto chunk=Chunk::create({k,epoch,1},Side,std::move(cells),registry);
        if(!chunk)return {};
        result.emplace(k,std::move(chunk));
    }
    return result;
}
inline bool addressLess(const Address& a,const Address& b) noexcept{
    if(a.chunk!=b.chunk)return a.chunk<b.chunk;
    return a.z<b.z||(a.z==b.z&&a.x<b.x);
}
// Authority identity/RequestId validation belongs to the joint owner. This
// pure step validates the bounded exact payload against the captured base.
inline Error removalPlan(const Snapshot& root,uint64_t epoch,
                         const std::vector<Removal>& cells,RemovalPlan& out){
    const auto valid=validateRoot(root,epoch);
    if(valid!=Error::None)return valid;
    if(cells.empty()||cells.size()>Owners.size()*size_t(Side)*Side)return Error::Bounds;
    if(!root.derivedReady(Owners[0])||!root.derivedReady(Owners[1]))return Error::Invalid;
    RemovalPlan plan;
    for(size_t n=0;n<cells.size();++n){
        const auto& c=cells[n];
        if(!ownerKey(c.address.chunk)||c.address.x>=Side||c.address.z>=Side||
           c.address.chunk!=c.expected.key||!c.solid||
           (n&&!addressLess(cells[n-1].address,c.address)))return Error::Invalid;
        const auto& old=*root.chunks().at(c.address.chunk);
        if(!(old.stamp()==c.expected))return Error::Stale;
        const auto* m=root.registry().find(c.solid);
        if(!m||!m->solid||old.at(c.address.x,c.address.z)!=c.solid)return Error::Invalid;
        if(plan.edits.empty()||plan.edits.back().expected.key!=c.address.chunk)
            plan.edits.push_back({c.expected,{}});
        plan.edits.back().cells.push_back({c.address.x,c.address.z,0});
        ++plan.sink[c.solid];
    }
    if(plan.edits.empty()||plan.edits.size()>Owners.size())return Error::Invalid; // bounded fixture owners; a local mount loss need not touch the other owner
    out=std::move(plan);return Error::None;
}
inline Error publishError(PublishError e) noexcept{
    switch(e){
    case PublishError::None:return Error::None;
    case PublishError::Conflict:case PublishError::WrongTick:return Error::Stale;
    case PublishError::MissingHalo:case PublishError::MissingChunk:return Error::MissingHalo;
    case PublishError::Budget:case PublishError::Overflow:return Error::Bounds;
    case PublishError::Topology:return Error::Topology;
    default:return Error::Invalid;
    }
}
inline bool charge(size_t& total,size_t value,size_t budget) noexcept{
    if(total>budget||value>budget-total)return false;
    total+=value;return true;
}
inline Result collect(PrepareResult&& p,std::shared_ptr<const Snapshot> base,
                      uint64_t epoch,a1::Origin origin,uint64_t job,
                      std::map<MaterialId,uint64_t> sink,size_t maxBytes){
    if(p.error!=PublishError::None)return {publishError(p.error),{}};
    const auto candidate=p.prepared.preview();
    if(!base||!candidate||!job||!validOrigin(origin)||!maxBytes)return {Error::Invalid,{}};
    auto valid=validateRoot(*candidate,epoch);
    if(valid!=Error::None)return {valid,{}};
    Content c;
    c.base=std::move(base);c.prepared=std::move(p.prepared);c.sink=std::move(sink);
    c.cells=candidate->chunks().size()*size_t(Side)*Side;
    if(c.cells>MaxResidentCells||!charge(c.chargedBytes,sizeof(Content),maxBytes)||
       !charge(c.chargedBytes,rootCharge(*c.base),maxBytes)||
       !charge(c.chargedBytes,rootCharge(*candidate),maxBytes))return {Error::Bounds,{}};
    c.geometry.reserve(Owners.size());c.render.reserve(Owners.size());
    if(!charge(c.chargedBytes,c.geometry.capacity()*sizeof(a1::GeometryPacket),maxBytes)||
       !charge(c.chargedBytes,c.render.capacity()*sizeof(a1::RenderPacket),maxBytes)||
       !charge(c.chargedBytes,c.sink.size()*128,maxBytes))return {Error::Bounds,{}};
    for(auto key:Owners){
        auto g=a1::geometry(candidate,key,origin,job,MaxRuns-c.runs);
        auto r=a1::render(candidate,key,origin,job,size_t(Side)*Side,65536);
        if(!g.value||!r.value)return {g.error==a1::Error::Bounds||r.error==a1::Error::Bounds?
            Error::Bounds:Error::Invalid,{}};
        if(!g.value->version.matches(candidate,job,origin)||
           !r.value->version.matches(candidate,job,origin))return {Error::Stale,{}};
        c.runs+=g.value->runs.size();
        if(!charge(c.chargedBytes,g.value->runs.capacity()*sizeof(a1::MetreRun),maxBytes)||
           !charge(c.chargedBytes,r.value->palette.capacity()*sizeof(a1::PaletteEntry),maxBytes)||
           !charge(c.chargedBytes,r.value->channels.capacity()*sizeof(uint16_t),maxBytes))
            return {Error::Bounds,{}};
        c.geometry.push_back(std::move(*g.value));c.render.push_back(std::move(*r.value));
        auto old=c.base->derived(key);
        if(!old)continue;
        if(old->runs.size()>MaxRuns)return {Error::Bounds,{}};
        for(const auto& run:old->runs){
            InvalidatedRun f{old->owner,old->dependencies,run};
            Run resolved;
            if(!resolveExact(*candidate,f,resolved)){
                if(c.invalidated.size()>=MaxRuns)return {Error::Bounds,{}};
                c.invalidated.push_back(f);
            }
        }
    }
    if(!charge(c.chargedBytes,c.invalidated.capacity()*sizeof(InvalidatedRun),maxBytes))
        return {Error::Bounds,{}};
    return {Error::None,std::move(c)};
}
inline Result prepareInitial(const FieldStore::Capture& captured,
                             uint64_t epoch,a1::Origin origin,uint64_t job,size_t maxBytes){
    auto base=captured.root();
    if(!base||base->transaction()||base->tick())return {Error::Stale,{}};
    const auto valid=validateRoot(*base,epoch);
    if(valid!=Error::None)return {valid,{}};
    if(!validOrigin(origin)||!job||!maxBytes||base->derivedReady(Owners[0])||
       base->derivedReady(Owners[1]))return {Error::Invalid,{}};
    auto p=captured.prepare(1,1,{},std::vector<Key>(Owners.begin(),Owners.end()));
    return collect(std::move(p),std::move(base),epoch,origin,job,{},maxBytes);
}
inline Result prepareRemoval(const FieldStore::Capture& captured,
                             uint64_t epoch,uint64_t baseTransaction,const std::vector<Removal>& cells,
                             a1::Origin origin,uint64_t job,size_t maxBytes){
    auto base=captured.root();
    if(!base||base->transaction()!=baseTransaction||
       base->transaction()==UINT64_MAX||base->tick()==UINT64_MAX)return {Error::Stale,{}};
    if(!validOrigin(origin)||!job||!maxBytes)return {Error::Invalid,{}};
    RemovalPlan plan;
    const auto error=removalPlan(*base,epoch,cells,plan);
    if(error!=Error::None)return {error,{}};
    // Provisional tick only. StepDomain owner later binds the actual N+1.
    auto p=captured.prepare(baseTransaction+1,base->tick()+1,plan.edits);
    return collect(std::move(p),std::move(base),epoch,origin,job,std::move(plan.sink),maxBytes);
}
// Isolated oracle convenience wrappers. Runtime dispatch captures on the owner
// thread before worker execution, rather than passing a FieldStore reference.
inline Result prepareInitial(const FieldStore& store,std::shared_ptr<const Snapshot> base,
                             uint64_t epoch,a1::Origin origin,uint64_t job,size_t maxBytes){
    auto captured=store.captureForPreparation(base);
    if(!captured)return {Error::Stale,{}};
    return prepareInitial(*captured,epoch,origin,job,maxBytes);
}
inline Result prepareRemoval(const FieldStore& store,std::shared_ptr<const Snapshot> base,
                             uint64_t epoch,uint64_t baseTransaction,const std::vector<Removal>& cells,
                             a1::Origin origin,uint64_t job,size_t maxBytes){
    auto captured=store.captureForPreparation(base);
    if(!captured)return {Error::Stale,{}};
    return prepareRemoval(*captured,epoch,baseTransaction,cells,origin,job,maxBytes);
}
} // namespace pwg::field::a2::j1prep
