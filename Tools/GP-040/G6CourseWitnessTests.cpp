#include "WorldField/GP050/StepCourse.h"
#include "WorldField/JointFixtureA.h"
#include "WorldField/Plan/G6GeneratedCourse.h"
#include <cstdio>

int main() {
    namespace F=pwg::field;
    F::Config c{601,1,1,847,1,10,1,128};
    const auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    if(!registry) return 1;
    const auto& active=F::a2::ActiveSet::legacy();
    auto chunks=F::a2::j1prep::fixture(c,*registry,1,2,1,7,42,active);
    if(!pwg::gp050::stepcourse::Prepare(c,*registry,chunks)) return 2;
    const auto original=chunks;
    if(!pwg::gp060::addGeneratedCourse(c,*registry,1,active,chunks,2,1,12)) return 3;
    unsigned generated=0;
    for(const auto& [key,chunk]:chunks) {
        const auto prior=original.at(key);
        for(uint16_t z=0;z<128;++z) for(uint16_t x=0;x<128;++x) {
            const auto v=chunk->at(x,z),old=prior->at(x,z);
            if(v==old) continue;
            if(key.z!=0||z<38||z>=109||old||!v) return 4;
            ++generated;
        }
    }
    for(uint16_t i=1;i<=3;++i) {
        const uint16_t left=uint16_t(116*i/4),right=uint16_t(12+116*i/4),
            seamLeft=uint16_t(116+12*i/4),seamRight=uint16_t(12*i/4);
        const auto a=chunks.at({-1,0}),b=chunks.at({0,0});
        if(a->at(left,2)!=7||a->at(seamLeft,2)!=7||b->at(right,2)!=42||
           b->at(seamRight,2)!=42||(i==3?b->at(right,65):a->at(left,65))!=0) return 5;
    }
    size_t runs=0;
    for(auto key:active.owners()) {
        auto contour=F::contours(chunks,key,c.side,*registry);
        if(!contour.value) {std::printf("contours failure=%d\n",int(contour.error)); return 9;}
        runs+=contour.value->runs.size();
    }
    std::printf("contour runs=%zu, budget=%zu\n",runs,active.maxRuns());
    auto store=F::FieldStore::create(c,registry,std::move(chunks),active.fieldLimits());
    if(!store) return 6;
    auto bundle=store->prepare(store->read(),1,1,{},active.owners());
    if(bundle.error!=F::PublishError::None||!bundle.prepared.preview()) {
        std::printf("prepare failure=%d\n",int(bundle.error)); return 7;
    }
    std::printf("GP-060 diagnostic course: %u generated solid cells; initial floor, three air witnesses and collision budget PASS\n",generated);
    return generated?0:8;
}
