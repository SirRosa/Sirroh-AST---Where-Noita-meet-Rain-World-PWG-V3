#include "WorldField/Plan/G3BoundedCandidate.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include <cstdio>

int main() {
    namespace F=pwg::field; namespace G=pwg::gp060;
    const auto biome=G::BiomeConfig::create({1,11,12,100,{7}}, {2,21,22,400,{42}}, 1,200,40,320);
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2000,1,0,0,true},{42,2,1,2200,1,0,0,true}});
    if(!biome||!registry) return 1;
    const G::GeometryFixtureInput input{{{1,2,200,300,42},11,12,13,900},7,42,1,1,240,1024};
    for(uint16_t side:std::array<uint16_t,2>{128,256}) {
        const F::Config f{1,1,G::FreshFixtureGeneratorHash,847,1,uint32_t(1280/side),1,side};
        const std::vector<F::Key> owners{{-1,-1},{-1,0},{0,-1},{0,0}};
        const auto normal=F::a2::ActiveSet::create(f,owners,512);
        const auto impossible=F::a2::ActiveSet::create(f,owners,1);
        if(!normal||!impossible) return 2;
        const auto a=G::prepareBoundedGeometry(f,registry,*biome,input,*normal);
        const auto b=G::prepareBoundedGeometry(f,registry,*biome,input,*normal);
        if(!a||!b||a->cells.size()!=normal->resident().size()||a->contourRuns>512||
           a->chamberRadiusQ!=b->chamberRadiusQ||a->skirtQ!=b->skirtQ) return 3;
        for(const auto& [key,chunk]:a->cells)
            if(chunk->contentHash()!=b->cells.at(key)->contentHash()) return 4;
        if(G::prepareBoundedGeometry(f,registry,*biome,input,*impossible)) return 5;
        auto raw=F::FieldStore::create(f,registry,a->cells,normal->fieldLimits());
        if(!raw) return 6;
        auto built=raw->prepare(raw->read(),1,1,{},normal->owners());
        const auto candidate=built.prepared.preview();
        const auto anchors=G::freshFixtureAnchors(candidate);
        if(!anchors) return 7;
        for(size_t i=0;i<anchors->size();++i)
            if((*anchors)[i].solid!=(i<12)) return 8;
        if(G::freshFixtureAnchors(raw->read())) return 9;
        std::printf("GP-060 new viewport controls: 12 solid and 3 open per profile, prepared contours required\n");
        std::printf("GP-060 fresh candidate: profile=%u chunks=%zu runs=%zu skirtQ=%u chamberQ=%u\n",
            unsigned(side),a->cells.size(),a->contourRuns,unsigned(a->skirtQ),unsigned(a->chamberRadiusQ));
    }
}
