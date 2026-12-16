#include "WorldField/Plan/G3GeometryFixture.h"
#include "WorldField/Visual/V2RasterDelta.h"
#include <cstdio>
#include <cstdlib>

namespace F=pwg::field;
namespace G=pwg::gp060;
namespace V=F::visual::v2;
static unsigned checks=0,samples=0;
static void check(bool result,const char* label) {
    ++checks; if(!result) { std::fprintf(stderr,"FAIL: %s\n",label); std::exit(1); }
}
int main() {
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}}, {2,21,22,400,{42}}, 1,200,40,0);
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    check(biome&&registry,"fixture inputs");
    const G::GeometryFixtureInput cfg{{{1,2,200,300,42},11,12,13,900},7,42,1,1};
    for(uint16_t side:std::array<uint16_t,2>{128,256}) {
        F::Config f{1,1,1,20261216,1,uint32_t(1280/side),1,side};
        const auto origin=F::Key{0,-2};
        F::Chunks data; std::vector<F::Key> active;
        for(int z=-2;z<=1;++z) for(int x=-2;x<=1;++x) {
            const auto key=*F::neighbor(origin,x,z);
            const auto chunk=G::buildGeometryFixtureChunk(f,*registry,*biome,cfg,key);
            check(bool(chunk),"complete continuous occupancy");
            data.emplace(key,*chunk);
            if(x>=-1&&x<=0&&z>=-1&&z<=0) active.push_back(key);
        }
        auto store=F::FieldStore::create(f,registry,std::move(data));
        check(bool(store),"construct fixture store");
        auto made=store->prepare(store->read(),1,1,{},active);
        check(made.error==F::PublishError::None,"derive all four owners");
        const auto root=made.prepared.preview();
        const int pitch=2560/int(side),cell=pitch/2,radius=(45+cell-1)/cell+2;
        const auto weight=[&](F::Key k,uint16_t x,uint16_t z) {
            const auto s=G::sampleBiome(f,*biome,k,x,z);
            check(bool(s),"reference biome projection"); return s->weightB;
        };
        // Linear signed addresses, not a local tile halo: a separate brute-force
        // witness for chamfer distance on one continuous piece of occupancy.
        const auto idAt=[&](int32_t gx,int32_t gz) {
            const auto g=F::offset({origin,0,0},gx,gz,side);
            if(!g) std::exit(2);
            const auto c=root->chunks().find(g->chunk);
            if(c==root->chunks().end()) std::exit(3);
            return c->second->at(g->x,g->z);
        };
        unsigned solidSamples=0,airSamples=0;
        for(const auto key:active) {
            const auto view=F::a1::render(root,key,{origin,1,2},1,size_t(side)*side,3);
            check(bool(view.value),"render packet");
            const auto actual=V::styledRasterV2(*view.value,root,size_t(side)*side,weight);
            check(bool(actual.value),"candidate raster returned");
            const auto bx=int(key.x-origin.x)*side,bz=int(key.z-origin.z)*side;
            for(int z=0;z<side;++z) for(int x=0;x<side;++x) {
                const bool onX=key.x==origin.x?x<3:x>=side-3;
                const bool onZ=key.z==origin.z?z<3:z>=side-3;
                if(!onX&&!onZ) continue;
                const auto id=idAt(bx+x,bz+z);
                F::a2::Pixel expected{0,0,0,0};
                if(id) {
                    int distance=100;
                    for(int dz=-radius;dz<=radius;++dz) for(int dx=-radius;dx<=radius;++dx) {
                        const int large=std::max(std::abs(dx),std::abs(dz));
                        const int cost=3*large+std::min(std::abs(dx),std::abs(dz));
                        if(cost<distance&&idAt(bx+x+dx,bz+z+dz)==0) distance=cost;
                    }
                    const auto xq=uint16_t(x*pitch+pitch/2),zq=uint16_t(z*pitch+pitch/2);
                    const auto geology=V::sample(key,xq,zq,f.seed^0x7e99d5a58125ULL);
                    check(bool(geology),"geology at global sample");
                    expected=V::shade(id,true,*geology,std::max(0.,(double(distance)/3.-.5)*cell),
                        idAt(bx+x,bz+z+1)==0,idAt(bx+x,bz+z-1)==0,weight(key,xq,zq));
                    ++solidSamples;
                } else ++airSamples;
                const auto observed=(*actual.value)[size_t(side-1-z)*side+x];
                check(expected.r==observed.r&&expected.g==observed.g&&
                    expected.b==observed.b&&expected.a==observed.a,"no artificial edge at tile boundary");
                ++samples;
            }
        }
        check(solidSamples&&airSamples,"both contact and opening observed");
    }
    std::printf("GP-060 V2 seam: %u exact BGRA samples PASS (%u checks; both profiles, continuous fixture reference)\n",samples,checks);
}
