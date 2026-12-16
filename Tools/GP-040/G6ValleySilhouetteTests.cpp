// Exact generated-slice development seed and native standing dimensions.
// This is an offline geometry regression, not evidence of Unreal activation.
#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "Traversal/FieldTraversalView.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include <cstdio>
#include <fstream>
namespace F=pwg::field;namespace G=pwg::gp060;namespace T=pwg::traversal;
int main(int argc,char** argv) {
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    for(uint16_t side:std::array<uint16_t,2>{128,256}){
        const F::Config f{601,1,G::FreshFixtureGeneratorHash,847,1,uint32_t(1280/side),1,side};
        const auto relief=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360);
        const auto at=relief?G::baseSurface(f,*relief,-1,1760):std::nullopt;
        if(!at)return 1;
        const int16_t offset=int16_t(20-(at->chunkZ*int64_t(G::BiomeSpanQ)+at->zQ));
        const auto bio=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360,offset);
        const G::GeometryFixtureInput input{{{1,2,200,300,42},11,12,13,900,G::CaveSurfaceBoundary{0,0}},7,42,1,1,96,0,true};
        const auto active=F::a2::ActiveSet::create(f,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
        if(!bio||!registry||!active)return 2;
        const auto terrain=G::prepareBoundedGeometry(f,registry,*bio,input,*active);
        if(!terrain)return 3;
        const int n=2*side;
        const auto id=[&](int x,int z){return terrain->cells.at({x/side-1,z/side-1})->at(uint16_t(x%side),uint16_t(z%side));};
        std::vector<uint8_t> visited(size_t(n)*n);
        std::vector<int> stack{0};size_t solids=0;
        if(!id(0,0))return 9;
        visited[0]=1;
        while(!stack.empty()){
            const int index=stack.back();stack.pop_back();++solids;
            const int x=index%n,z=index/n;
            for(const auto& neighbor:std::array<std::pair<int,int>,4>{{{-1,0},{1,0},{0,-1},{0,1}}}){
                const int u=x+neighbor.first,v=z+neighbor.second,i=v*n+u;
                if(u<0||u>=n||v<0||v>=n||visited[i]||!id(u,v))continue;
                visited[i]=1;stack.push_back(i);
            }
        }
        size_t sum=0;
        for(int z=0;z<n;++z)for(int x=0;x<n;++x)if(id(x,z))++sum;
        std::printf("connected profile=%u main=%zu/%zu detached=%zu detail_q=%u\n",unsigned(side),solids,sum,sum-solids,unsigned(terrain->skirtQ));
        if(sum!=solids)return 10;
        if(argc==3){
            std::ofstream out(argv[side==128?1:2],std::ios::binary);
            if(!out)return 11;
            out<<"P6\n"<<n<<" "<<n<<"\n255\n";
            for(int z=n-1;z>=0;--z)for(int x=0;x<n;++x){
                const uint8_t c=id(x,z)?65:235;
                for(int channel=0;channel<3;++channel)out.put(char(c));
            }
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
        std::vector<T::PathPoint> descent;
        for(int x=-210;x<=1050;x+=10)descent.push_back({{double(x),G::valley::approach(2*x)*.5+98.},0});
        const auto down=T::sweepCapsulePath(view,body,descent,*geom,160,65536).evidence.status;
        std::reverse(descent.begin(),descent.end());
        const auto up=T::sweepCapsulePath(view,body,descent,*geom,160,65536).evidence.status;
        std::printf("approach profile=%u drop=%.1f cm down=%d up=%d\n",unsigned(side),
            G::valley::approach(-420)*.5-G::valley::approach(2100)*.5,int(down),int(up));
        if(down!=T::Availability::Valid||up!=T::Availability::Valid)return 12;
    }
}
