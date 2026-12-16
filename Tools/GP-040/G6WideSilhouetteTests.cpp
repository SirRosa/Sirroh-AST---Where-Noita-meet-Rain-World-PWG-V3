#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "Traversal/FieldTraversalView.h"
#include <cstdio>
#include <fstream>
#include <cstdlib>

namespace F=pwg::field;namespace G=pwg::gp060;
int main(int argc,char** argv){
    const uint64_t seed=argc>=2?std::strtoull(argv[1],nullptr,10):847;
    const auto variant=G::wide::choose(seed);
    const F::Config f{601,1,G::wide::GeneratorHash,seed,1,10,1,128};
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
         {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,200,40,360,-157);
    const auto active=F::a2::ActiveSet::create(f,{{-2,0},{-1,0},{0,0},{1,0}},512);
    if(!biome||!registry||!active||!active->accepts({{0,0},1,4}))return 1;
    const G::GeometryFixtureInput input{{{1,2,200,300,42},11,12,13,900},7,42,1,1,96,0,false,true};
    const auto candidate=G::prepareBoundedGeometry(f,registry,*biome,input,*active);
    if(!candidate)return 2;
    constexpr int n=512,m=128;
    const auto mat=[&](int x,int z){return candidate->cells.at({x/128-2,0})->at(uint16_t(x%128),uint16_t(z));};
    const auto fill=[&](int sx,int sz,auto target){
        std::vector<uint8_t> visited(n*m);
        std::vector<int> work;
        const auto queue=[&](int x,int z){
            if(x<0||x>=n||z<0||z>=m||visited[z*n+x]||!target(x,z))return;
            visited[z*n+x]=1;work.push_back(z*n+x);
        };
        queue(sx,sz);
        for(size_t i=0;i<work.size();++i){const int x=work[i]%n,z=work[i]/n;
            queue(x-1,z);queue(x+1,z);queue(x,z-1);queue(x,z+1);}
        return std::pair{work.size(),std::move(visited)};
    };
    const auto [rock,d]=fill(0,0,[&](int x,int z){return mat(x,z)!=0;});
    size_t cells=0;uint64_t fingerprint=14695981039346656037ULL;
    for(int z=0;z<m;++z)for(int x=0;x<n;++x){
        const bool solid=mat(x,z)!=0;
        if(solid)++cells;
        fingerprint^=solid?1:0;fingerprint*=1099511628211ULL;
    }
    std::printf("seed=%llu shape=%016llx\n",(unsigned long long)seed,(unsigned long long)fingerprint);
    const auto [gallery,seen]=fill((1020+2560)/10,23,[&](int x,int z){
        return mat(x,z)==0&&20*z+10<G::wide::skyline(20*x-5120+10,variant);
    });
    const auto upper=(2060+2560)/10+46*n;
    std::printf("width=5120 cm; solid=%zu/%zu; owners=%zu halo=%zu contour=%zu detail=%u; gallery=%zu upper_joined=%u\n",
       rock,cells,active->owners().size(),active->resident().size(),candidate->contourRuns,unsigned(candidate->skirtQ),gallery,unsigned(seen[upper]));
    if(argc==3){
        std::ofstream out(argv[2],std::ios::binary);
        if(!out)return 3;
        out<<"P6\n"<<n<<" "<<m<<"\n255\n";
        for(int z=m-1;z>=0;--z)for(int x=0;x<n;++x){
            const auto v=mat(x,z)?65:235;
            for(int c=0;c<3;++c)out.put(char(v));
        }
    }
    if(rock!=cells){
        unsigned shown=0;
        for(int z=0;z<m&&shown<12;++z) for(int x=0;x<n&&shown<12;++x)
            if(mat(x,z)&&!d[z*n+x]){std::printf("detached x=%d z=%d\n",x*10-2555,z*10+5);++shown;}
        return 4;
    }
    if(!gallery||!seen[upper])return 4;
    const auto raw=F::FieldStore::create(f,registry,candidate->cells,active->fieldLimits());
    if(!raw)return 5;
    const auto prepared=raw->prepare(raw->read(),1,1,{},active->owners());
    if(prepared.error!=F::PublishError::None)return 6;
    const auto root=prepared.prepared.preview();
    const auto controls=G::freshFixtureAnchors(root);
    if(!controls)return 7;
    namespace T=pwg::traversal;
    const T::View view{{601,1,256,2},1,1,1,true};
    const F::a1::Origin origin{{0,0},1,4};
    std::vector<T::FieldOwnerBinding> bindings;
    for(const auto key:active->owners()){
        const auto shape=root->derived(key);
        if(!shape)return 8;
        bindings.push_back({key,bindings.size()+1,shape->owner.revision,1,0});
    }
    const auto geom=T::FieldTraversalView::build(root,view,origin,1,std::move(bindings),
        {{-2250.,0.},{2250.,1000.}},
        [&](const auto& r,const auto& o,const auto& v){
            return r==root&&o.chunk==origin.chunk&&o.revision==origin.revision&&v.receipt==view.receipt&&v.tick==view.tick?
              T::Availability::Valid:T::Availability::Invalid;
        },[](const F::Material&){return uint64_t(0);},64,16384,1048576);
    if(!geom)return 9;
    const T::CapsuleProfile body{1,30.,86.,0.};
    const T::Vec2 start{-400.,126.};
    const auto spawn=G::findStandingSpawn(view,body,*geom,start,140.);
    if(!spawn||std::abs(spawn->capsuleCenter.x-start.x)>1.||spawn->capsuleCenter.z>start.z||
        T::sweepCapsulePath(view,body,{{start,0.},{spawn->capsuleCenter,0.}},*geom).evidence.status!=T::Availability::Valid)return 10;
    std::vector<T::PathPoint> climb;
    for(int x=1510;x<=2220;x+=10)climb.push_back({{double(x),G::wide::upperAscent(2*x)*.5+114.},0});
    const auto up=T::sweepCapsulePath(view,body,climb,*geom,128,65536).evidence.status;
    std::reverse(climb.begin(),climb.end());
    const auto down=T::sweepCapsulePath(view,body,climb,*geom,128,65536).evidence.status;
    std::printf("upper access: +%.1f cm, up=%d down=%d\n",
       .5*(G::wide::upperAscent(4440)-G::wide::upperAscent(3020)),int(up),int(down));
    if(up!=T::Availability::Valid||down!=T::Availability::Valid){
        for(size_t i=1;i<climb.size();++i){
            const auto one=T::sweepCapsulePath(view,body,{climb[i-1],climb[i]},*geom,2,2048).evidence.status;
            if(one!=T::Availability::Valid)std::printf("pinch x=%.1f z=%.1f to x=%.1f z=%.1f status=%d\n",
               climb[i-1].center.x,climb[i-1].center.z,climb[i].center.x,climb[i].center.z,int(one));
        }
        return 11;
    }
    std::printf("15 real candidate controls; floor=%.2f spawn=(%.2f,%.2f)\n",spawn->floor.a.z,spawn->capsuleCenter.x,spawn->capsuleCenter.z);
}
