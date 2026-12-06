// Explicit pilot authoring, not a production POI or general terrain policy.
// Reuses canonical preparation and H-owned shape query/stage; no new solver,
// native clock, transport, or persistent field owner.
#pragma once
#include "J3AttachedAgreement32.h"
#include "WorldField/J1FieldOwner.h"
#include "../GP020HybridPendulum/StageFootprint32.h"
namespace d32::terrain::j3 {
struct AttachedFixtureSpec {
    uint16_t floorBottom=2,floorThickness=1,overhead=60;
    float mountX=-640,standoff=5;
    uint64_t group=7,generation=3,semanticFeature=61;
    bool valid()const noexcept{
        return floorBottom>0&&floorThickness>0&&uint32_t(floorBottom)+floorThickness+35<overhead&&overhead<127&&
               std::isfinite(mountX)&&mountX>-1180&&mountX<-100&&std::isfinite(standoff)&&standoff>=3&&standoff<=10&&
               group&&generation&&semanticFeature;
    }
};
inline f::Chunks authoredAttachedChunks(const f::Config& cfg,const f::Registry& reg,uint64_t epoch,
                                        const AttachedFixtureSpec& spec){
    f::Chunks chunks;
    if(!spec.valid()||!epoch||cfg.side!=128||uint64_t(cfg.cellCmNumerator)!=10ULL*cfg.cellCmDenominator||
       !reg.find(0)||!reg.find(7)||!reg.find(42)||!reg.find(7)->solid||!reg.find(42)->solid)return {};
    for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
        f::Key key{x,z};std::vector<f::MaterialId> cells(128*128);
        if(z==0){
            for(uint16_t row=spec.floorBottom;row<spec.floorBottom+spec.floorThickness;++row)
                for(int i=0;i<128;++i)cells[row*128+i]=x<0?7:42;
            for(int i=0;i<128;++i)cells[spec.overhead*128+i]=x<0?7:42;
        }
        auto ch=f::Chunk::create({key,epoch,1},128,std::move(cells),reg);
        if(!ch)return {};chunks.emplace(key,std::move(ch));
    }
    return chunks;
}
// Local client preparation only. A transient FieldStore with no gameplay
// owner or publication; no solver, renderer, CAS, or retained store.
inline j::ContentLease previewAttachedFixture(const f::Config& cfg,std::shared_ptr<const f::Registry> reg,
        uint64_t fieldEpoch,uint64_t domainEpoch,const AttachedFixtureSpec& spec){
    if(!reg||!domainEpoch)return {};
    auto chunks=authoredAttachedChunks(cfg,*reg,fieldEpoch,spec);
    if(chunks.size()!=12)return {};
    f::Limits limits;limits.chunks=12;limits.editedChunks=2;limits.totalRuns=128;
    auto store=f::FieldStore::create(cfg,reg,std::move(chunks),limits);
    if(!store)return {};
    auto captured=store->captureForPreparation(store->read());
    if(!captured)return {};
    return f::a2::J1FieldOwner::previewInitial(*captured,fieldEpoch,domainEpoch,{{0,0},1,2});
}
struct AuthoredAttachedFixture {
    hybrid::Descriptor descriptor;
    AttachedAdmission unbound;
};
inline std::optional<AuthoredAttachedFixture> authoredAttachedFixture(const j::ContentLease& content,
        const AttachedFixtureSpec& spec,const Roster& roster){
    try{
        if(!spec.valid()||!content||!content->unboundPreview||!terrain::digest::validateContent(*content)||
           content->id.origin.chunk!=f::Key{0,0}||content->id.origin.revision!=1||
           content->id.request.id||content->id.baseTx||content->id.nextTx!=1||
           roster[0].capsule!=Key{content->id.request.domainEpoch,1}||
           roster[1].capsule!=Key{content->id.request.domainEpoch,2})return {};
        const auto& id=content->id;auto root=content->unboundPreview;
        std::optional<j::FeatureKey> feature;
        XZ surface{spec.mountX,float(spec.overhead*10)};
        for(const auto& gp:content->geometry){
            auto contour=root->derived(gp.version.owner);
            if(!contour||gp.runs.size()!=contour->runs.size())return {};
            for(size_t i=0;i<gp.runs.size();++i){
                const auto& r=gp.runs[i];
                const float ax=float(r.a.x*100),bx=float(r.b.x*100),az=float(r.a.z*100),bz=float(r.b.z*100);
                if(r.direction==0&&std::abs(az-surface.z)<.001f&&std::abs(bz-surface.z)<.001f&&
                   surface.x>ax+100&&surface.x<bx-100){
                    if(feature)return {};
                    feature=j::FeatureKey{id.request.fieldEpoch,gp.version.owner,contour->dependencies,
                        contour->runs[i].a,contour->runs[i].direction,id.origin.revision};
                }
            }
        }
        if(!feature)return {};
        hybrid::Descriptor d;d.epoch=id.request.domainEpoch;d.first=10;d.group=spec.group;
        d.generation=spec.generation;d.feature=spec.semanticFeature;d.geometryRevision=id.geometryRevision;
        d.anchor={surface.x,surface.z-spec.standoff};
        auto layout=hybrid::describe(d);auto footprints=hybrid::attachedFootprints(d);
        if(!layout||!footprints)return {};
        size_t visited=0;
        for(const auto& b:*footprints){
            int64_t x0=int64_t(std::floor(b.bounds.lo.x/10)),x1=int64_t(std::floor(b.bounds.hi.x/10)),
                    z0=int64_t(std::floor(b.bounds.lo.z/10)),z1=int64_t(std::floor(b.bounds.hi.z/10));
            for(auto z=z0;z<=z1;++z)for(auto x=x0;x<=x1;++x){
                if(++visited>65536)return {};
                auto sx=f::split(x,128),sz=f::split(z,128);f::Key key{sx.first,sz.first};
                auto c=root->chunks().find(key);
                if(c==root->chunks().end()||!root->derivedReady(key))return {};
                auto material=root->registry().find(c->second->at(sx.second,sz.second));
                if(!material)return {};
                if(material->solid){
                    auto depth=hybrid::solidCellPenetrationCm(b,{{float(x*10),float(z*10)},{float((x+1)*10),float((z+1)*10)}});
                    if(!depth||*depth>.01f)return {};
                }
            }
        }
        auto group=layout->group;group.id=d.group;group.kind=topology::Assembly::HybridPendulum;
        AttachedAdmission a{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.origin.revision,
            {d.generation,{}},*feature,surface,group,layout->bodies,layout->joints,d.feature};
        if(!deriveInitialAttached(a,content,roster))return {};
        return AuthoredAttachedFixture{d,a};
    }catch(...){return {};}
}
// Authority only, actual staging world before Session construction.
// All validation before H stage; any failure during stage requires owner
// to discard whole unstepped staging world (never a live mutation).
inline bool stageAuthoredAttached(World& world,const AuthoredAttachedFixture& a,const Roster& roster){
    if(!world.healthy()||world.tick()!=0||world.highWater()!=2)return false;
    auto footprints=hybrid::attachedFootprints(a.descriptor);
    if(!footprints)return false;
    for(const auto& p:roster){
        if(!world.bindingValid(p.capsule))return false;
        const auto pose=world.pose(p.capsule);
        if(!topology::motion(pose))return false;
        for(const auto& b:*footprints)
            if(b.bounds.lo.x<pose.p.x+p.radius&&b.bounds.hi.x>pose.p.x-p.radius&&
               b.bounds.lo.z<pose.p.z+p.half&&b.bounds.hi.z>pose.p.z-p.half)return false;
    }
    return hybrid::stage(world,a.descriptor,a.unbound.domainEpoch);
}
}
