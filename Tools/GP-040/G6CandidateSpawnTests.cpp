#include "WorldField/Plan/G3GeometryFixture.h"
#include "Traversal/FieldTraversalView.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include <cstdio>
#include <cstdlib>

namespace F=pwg::field;
namespace G=pwg::gp060;
namespace T=pwg::traversal;
static unsigned checks=0;
static void check(bool result,const char* label) {
    ++checks; if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
int main() {
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}}, {2,21,22,400,{42}}, 1,200,40,0);
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    check(biome&&registry,"fixture materials");
    const G::GeometryFixtureInput cfg{{{1,2,200,300,42},11,12,13,900},7,42,1,1};
    for(uint16_t side:std::array<uint16_t,2>{128,256}) {
        const F::Config f{1,1,1,20261216,1,uint32_t(1280/side),1,side};
        const auto edge=G::canonicalEdge({-1,-2},{0,-2});
        check(bool(edge),"canonical region edge");
        const auto port=G::planPortal(f,cfg.regions.portals,*edge,0);
        check(bool(port),"portal configured");
        F::Chunks data; std::vector<F::Key> active;
        std::vector<T::FieldOwnerBinding> bindings;
        for(int z=-2;z<=2;++z) for(int x=-2;x<=1;++x) {
            const auto key=*F::neighbor(port->center.chunk,x,z);
            const auto chunk=G::buildGeometryFixtureChunk(f,*registry,*biome,cfg,key);
            check(bool(chunk),"complete halo data");
            data.emplace(key,*chunk);
            if(x>=-1&&x<=0&&z>=-1&&z<=1) {
                active.push_back(key);
                bindings.push_back({key,bindings.size()+1,1,1,0});
            }
        }
        auto store=F::FieldStore::create(f,registry,std::move(data));
        check(bool(store),"use existing field snapshot owner in a local fixture");
        auto prepared=store->prepare(store->read(),1,1,{},active);
        check(prepared.error==F::PublishError::None,"derive real terrain contours");
        const auto root=prepared.prepared.preview();
        const T::View view{{1,1,1,1},1,1,1,true};
        const F::a1::Origin origin{port->center.chunk,1,2};
        const auto fixedPreview=[&](const auto& candidate,const auto& o,const auto& v) {
            return candidate==root&&o.chunk==origin.chunk&&o.revision==origin.revision&&
                v.receipt==view.receipt&&v.tick==view.tick?T::Availability::Valid:T::Availability::Invalid;
        };
        // Standing capsule dimensions observed in native admission on the exact diagnostic course (128/10).
        // Applies the captured shape to both offline density profiles, not a gameplay claim for 256/5.
        const auto geom=T::FieldTraversalView::build(root,view,origin,1,std::move(bindings),
            {{-200,-200},{200,1500}},fixedPreview,[](const F::Material&){return uint64_t(0);},
            64,16384,1048576);
        check(bool(geom),"read exact contours and occupancy through existing adapter");
        const auto height=double(port->center.zQ)*0.5;
        const std::vector<T::PathPoint> path{{{-80,height},0},{{80,height},0}};
        check(T::sweepCapsulePath(view,{1,30,86,0},path,*geom).evidence.status==T::Availability::Valid,
            "captured standing capsule passes shared tunnel without a seam wall");
        check(T::sweepCapsulePath(view,{1,22,170,0},path,*geom).evidence.status==T::Availability::Removed,
            "oversize capsule hits actual tunnel boundary");
        const auto spawn=G::findStandingSpawn(view,{1,30,86,0},*geom,{0,height},150);
        check(spawn&&spawn->floor.a.x>spawn->floor.b.x&&
            spawn->capsuleCenter.z>spawn->floor.a.z+86.,"standing spawn on actual generated floor");
        check(!G::findStandingSpawn(view,{1,22,170,0},*geom,{0,height},150),
            "oversize avatar cannot use that standing spot");
        auto stale=view; ++stale.receipt;
        check(!G::findStandingSpawn(stale,{1,30,86,0},*geom,{0,height},150),
            "stale field is never accepted for spawn");
        check(T::sweepCapsulePath(stale,{1,30,86,0},path,*geom).evidence.status==T::Availability::Unavailable,
            "different terrain receipt fails closed");
    }
    std::printf("GP-060 G4: %u checks PASS (real terrain contours; captured standing dimensions; offline)\n",checks);
}
