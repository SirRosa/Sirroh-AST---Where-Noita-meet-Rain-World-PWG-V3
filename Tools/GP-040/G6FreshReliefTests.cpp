// Exact generated-slice development seed and native standing dimensions.
// This is an offline geometry regression, not evidence of Unreal activation.
#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "Traversal/FieldTraversalView.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include <cstdio>
namespace F=pwg::field;namespace G=pwg::gp060;namespace T=pwg::traversal;
int main() {
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    for(uint16_t side:std::array<uint16_t,2>{128,256}){
        const F::Config f{601,1,G::FreshFixtureGeneratorHash,847,1,uint32_t(1280/side),1,side};
        const auto relief=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360);
        const auto at=relief?G::baseSurface(f,*relief,-1,1760):std::nullopt;
        if(!at)return 1;
        const int16_t offset=int16_t(20-(at->chunkZ*int64_t(G::BiomeSpanQ)+at->zQ));
        const auto bio=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360,offset);
        const G::GeometryFixtureInput input{{{1,2,200,300,42},11,12,13,900,G::CaveSurfaceBoundary{0,0}},7,42,1,1,240,1024};
        const auto active=F::a2::ActiveSet::create(f,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
        if(!bio||!registry||!active)return 2;
        const auto terrain=G::prepareBoundedGeometry(f,registry,*bio,input,*active);
        if(!terrain)return 3;
        // One deliberate mouth is kept; the unrelated vertical route at X=-1
        // does not punch a second shaft through the surface.
        for(int x:{-1,0}){
            const auto below=G::planRegion(f,input.regions,{x,-1});
            const auto above=G::planRegion(f,input.regions,{x,0});
            if(!below||!above||!above->nodes.empty()) return 9;
            int both=0;
            for(size_t a=0;a<below->portals.size();++a)for(size_t b=0;b<above->portals.size();++b)
                if(below->portals[a].edge==above->portals[b].edge){
                    if(below->portalEnabled[a]!=(x==0)||above->portalEnabled[b]!=(x==0))return 10;
                    ++both;
                }
            if(both!=1)return 11;
        }
        const int pitch=1280/int(side);
        for(int x=-1240;x<=400;x+=pitch){
            bool hasRoof=false;
            for(int z=-80;z<=100;z+=pitch){
                const auto a=F::address(x/pitch,z/pitch,side);
                if(!a)return 12;
                const auto m=registry->find(terrain->cells.at(a->chunk)->at(a->x,a->z));
                hasRoof|=m&&m->solid;
            }
            if(!hasRoof)return 13;
        }
        const auto raw=F::FieldStore::create(f,registry,terrain->cells,active->fieldLimits());
        if(!raw)return 4;
        const auto b=raw->prepare(raw->read(),1,1,{},active->owners());
        if(b.error!=F::PublishError::None)return 5;
        const auto root=b.prepared.preview();
        if(!G::freshFixtureAnchors(root))return 6;
        const F::a1::Origin origin{{0,0},1,2};
        const T::View view{{601,1,256,2},1,1,1,true};
        std::vector<T::FieldOwnerBinding> bindings;
        for(const auto key:active->owners()){
            const auto shape=root->derived(key);
            if(!shape)return 7;
            bindings.push_back({key,bindings.size()+1,shape->owner.revision,1,0});
        }
        const T::Vec2 start{-400.,126.};
        const auto geom=T::FieldTraversalView::build(root,view,origin,1,std::move(bindings),
            {{start.x-160.,start.z-240.},{start.x+160.,start.z+160.}},
            [&](const auto& r,const auto& o,const auto& v){
                return r==root&&o.chunk==origin.chunk&&o.revision==origin.revision&&v.receipt==view.receipt&&v.tick==view.tick?
                  T::Availability::Valid:T::Availability::Invalid;
            },[](const F::Material&){return uint64_t(0);},64,16384,1048576);
        const T::CapsuleProfile body{1,30.,86.,0.};
        const auto spawn=geom?G::findStandingSpawn(view,body,*geom,start,140.):std::nullopt;
        const auto sweep=spawn?T::sweepCapsulePath(view,body,{{start,0.},{spawn->capsuleCenter,0.}},*geom).evidence.status:T::Availability::Unavailable;
        std::printf("profile=%u contours=%zu relief=%u offset=%d geometry=%d candidate=%d center=(%.2f,%.2f) sweep=%d\n",
            unsigned(side),terrain->contourRuns,unsigned(bio->surfaceAmplitudeQ()),int(offset),int(bool(geom)),int(bool(spawn)),
            spawn?spawn->capsuleCenter.x:0.,spawn?spawn->capsuleCenter.z:0.,int(sweep));
        if(!spawn||std::abs(spawn->capsuleCenter.x-start.x)>1.||spawn->capsuleCenter.z>start.z||sweep!=T::Availability::Valid)return 8;
    }
}
