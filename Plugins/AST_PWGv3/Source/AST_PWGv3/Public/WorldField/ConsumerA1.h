#pragma once
#include "Publication.h"

// A1 portable candidate only. No external solver, UObject or persistent protocol.
namespace pwg::field::a1 {
struct Origin {
    Key chunk;
    uint64_t revision=0;
    int32_t radius=0;
    friend bool operator==(const Origin& a,const Origin& b){
        return a.chunk==b.chunk&&a.revision==b.revision&&a.radius==b.radius;
    }
};
enum class Error {None,Unknown,NotDerived,Invalid,Bounds,Stale,NotReady};
struct Dependency {
    // Exact runtime snapshot identity is deliberately conservative; not a wire ID.
    std::shared_ptr<const Snapshot> root;
    Key owner;
    std::array<Stamp,9> halo{};
    uint64_t job=0;
    std::optional<Origin> origin;
    bool matches(const std::shared_ptr<const Snapshot>& current,uint64_t generation,
                 const Origin& activeOrigin)const{
        if(!root||root!=current||!job||job!=generation||
           (origin&&!(*origin==activeOrigin)))return false;
        auto c=current->derived(owner);
        if(!c||c->dependencies!=halo)return false;
        for(const auto& stamp:halo){
            auto i=current->chunks().find(stamp.key);
            if(i==current->chunks().end()||!(i->second->stamp()==stamp))return false;
        }
        return true;
    }
};
inline Error dependency(const std::shared_ptr<const Snapshot>& root,Key owner,uint64_t job,
                        std::optional<Origin> origin,Dependency& out){
    if(!root||!job||(origin&&(!origin->revision||origin->radius<0)))return Error::Invalid;
    if(!root->chunks().count(owner))return Error::Unknown;
    auto c=root->derived(owner);
    if(!c)return Error::NotDerived;
    Dependency d{root,owner,c->dependencies,job,origin};
    if(!d.matches(root,job,origin.value_or(Origin{})))return Error::Stale;
    out=std::move(d);return Error::None;
}
struct PaletteEntry {MaterialId id;uint16_t family,phase;};
struct RenderPacket {
    Dependency version;
    uint16_t side=0;
    int64_t localX=0,localZ=0; // cell coordinates relative to origin chunk
    std::vector<PaletteEntry> palette; // sorted stable IDs, not persistent indices
    std::vector<uint16_t> channels; // row-major palette indices, including air
};
template<class T> struct Result {Error error=Error::Invalid;std::optional<T> value;};
inline Result<RenderPacket> render(const std::shared_ptr<const Snapshot>& root,Key key,
                                   Origin origin,uint64_t generation,size_t maxCells,size_t maxPalette){
    RenderPacket p;
    auto e=dependency(root,key,generation,origin,p.version);
    if(e!=Error::None)return {e,{}};
    p.side=root->config().side;
    const auto x=relativeAxis(key.x,origin.chunk.x,0,p.side,origin.radius);
    const auto z=relativeAxis(key.z,origin.chunk.z,0,p.side,origin.radius);
    const size_t count=size_t(p.side)*p.side;
    if(!x||!z||count>maxCells||!maxPalette)return {Error::Bounds,{}};
    p.localX=*x;p.localZ=*z;
    const auto& c=*root->chunks().at(key);
    std::map<MaterialId,uint16_t> indices;
    for(uint16_t j=0;j<p.side;++j)for(uint16_t i=0;i<p.side;++i){
        auto id=c.at(i,j);
        if(!indices.count(id)){
            if(indices.size()>=maxPalette)return {Error::Bounds,{}};
            indices.emplace(id,uint16_t{0});
        }
    }
    for(auto& item:indices){
        const auto* m=root->registry().find(item.first);
        if(!m)return {Error::Invalid,{}};
        item.second=uint16_t(p.palette.size());
        p.palette.push_back({m->id,m->family,m->phase});
    }
    p.channels.reserve(count);
    for(uint16_t j=0;j<p.side;++j)for(uint16_t i=0;i<p.side;++i)
        p.channels.push_back(indices.at(c.at(i,j)));
    return {Error::None,std::move(p)};
}
struct Metres {double x=0,z=0;};
struct MetreRun {Metres ghostBefore,a,b,ghostAfter;uint8_t direction=0;};
struct GeometryPacket {
    Dependency version;
    std::vector<MetreRun> runs; // solid-left, no solver-specific reversal
};
inline Result<GeometryPacket> geometry(const std::shared_ptr<const Snapshot>& root,Key key,
                                       Origin origin,uint64_t generation,size_t maxRuns){
    GeometryPacket p;
    auto e=dependency(root,key,generation,origin,p.version);
    if(e!=Error::None)return {e,{}};
    const auto c=root->derived(key);
    const auto& cfg=root->config();
    const auto x=relativeAxis(key.x,origin.chunk.x,0,cfg.side,origin.radius);
    const auto z=relativeAxis(key.z,origin.chunk.z,0,cfg.side,origin.radius);
    if(!x||!z||c->runs.size()>maxRuns)return {Error::Bounds,{}};
    const double scale=double(cfg.cellCmNumerator)/double(cfg.cellCmDenominator)/100.0;
    auto convert=[&](Point v){return Metres{double(*x+v.x)*scale,double(*z+v.z)*scale};};
    p.runs.reserve(c->runs.size());
    for(const auto& run:c->runs)p.runs.push_back({convert(run.ghostBefore),convert(run.a),
        convert(run.b),convert(run.ghostAfter),run.direction});
    return {Error::None,std::move(p)};
}
// Offline coordinator demonstration: all required chunks and consumers must be staged.
// Tokens are test acknowledgements only, not proof of actual solver/traversal/durability.
// No access to staged packets through gameplay until exact root is committed.
class Staged {
    std::shared_ptr<const Snapshot> base_,candidate_;
    Origin origin_;
    uint64_t generation_=0;
    std::vector<RenderPacket> renders_;
    std::vector<GeometryPacket> geometries_;
    bool traversal_=false,durability_=false,physics_=false,published_=false;
public:
    Staged(std::shared_ptr<const Snapshot> base,const Prepared& p,Origin origin,uint64_t generation):
        base_(std::move(base)),candidate_(p.preview()),origin_(origin),generation_(generation){}
    Error prepare(const std::vector<Key>& keys,size_t maxChunks,size_t maxCells,size_t maxPalette,size_t maxRuns){
        if(published_)return Error::Invalid;
        renders_.clear();geometries_.clear();traversal_=durability_=physics_=false;
        if(!candidate_||!base_||keys.empty()||keys.size()>maxChunks)return Error::Bounds;
        // The entire candidate's derived set must be covered, not merely edited owners.
        size_t required=0;
        for(const auto& chunk:candidate_->chunks())if(candidate_->derivedReady(chunk.first))++required;
        if(required!=keys.size())return Error::NotReady;
        std::set<Key> seen;
        size_t cells=0,runs=0;
        std::vector<RenderPacket> rs;std::vector<GeometryPacket> gs;
        for(auto key:keys){
            if(!seen.insert(key).second)return Error::Invalid;
            auto r=render(candidate_,key,origin_,generation_,maxCells-cells,maxPalette);
            if(!r.value)return r.error;
            auto g=geometry(candidate_,key,origin_,generation_,maxRuns-runs);
            if(!g.value)return g.error;
            cells+=r.value->channels.size();runs+=g.value->runs.size();
            rs.push_back(std::move(*r.value));gs.push_back(std::move(*g.value));
        }
        renders_=std::move(rs);geometries_=std::move(gs);return Error::None;
    }
    void acknowledgeForOfflineTest(bool physics,bool traversal,bool durability){
        if(!published_){physics_=physics;traversal_=traversal;durability_=durability;}
    }
    bool ready(const std::shared_ptr<const Snapshot>& current,const Prepared& p,
               uint64_t tick,Origin origin,uint64_t generation)const{
        if(!base_||current!=base_||!candidate_||p.preview()!=candidate_||
           candidate_->tick()!=tick||!(origin==origin_)||generation!=generation_||
           !physics_||!traversal_||!durability_||renders_.empty()||geometries_.size()!=renders_.size())return false;
        for(const auto& r:renders_)if(!r.version.matches(candidate_,generation,origin))return false;
        for(const auto& g:geometries_)if(!g.version.matches(candidate_,generation,origin))return false;
        return true;
    }
    // A single coordinator calls this before any gameplay consumer runs.
    // FieldStore CAS alone does NOT install external consumers atomically.
    Error commitOffline(FieldStore& store,const Prepared& p,uint64_t tick,Origin origin,uint64_t generation){
        if(!ready(store.read(),p,tick,origin,generation))return Error::NotReady;
        if(store.commit(p,tick)!=PublishError::None)return Error::Stale;
        published_=true;return Error::None;
    }
    const std::vector<RenderPacket>* committedRender(const std::shared_ptr<const Snapshot>& current,
                                                     Origin origin,uint64_t generation)const{
        if(!published_||!candidate_||current!=candidate_||!(origin==origin_)||generation!=generation_||
           !physics_||!traversal_||!durability_||renders_.empty())return nullptr;
        return &renders_;
    }
};
} // namespace pwg::field::a1
