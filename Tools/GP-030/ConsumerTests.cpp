#include "WorldField/ConsumerA1.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
using namespace pwg::field;
using namespace pwg::field::a1;
static int checks=0;
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(false)
int main(){
    auto registry=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.generatorHash=8;cfg.seed=17;
    cfg.side=4;cfg.cellCmNumerator=5;cfg.cellCmDenominator=2;
    Chunks chunks;
    for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
        Key k{x,z};std::vector<MaterialId> cells(16);
        if(z==0&&x==-1)cells[7]=7;
        if(z==0&&x==0)cells[4]=42;
        chunks[k]=Chunk::create({k,1,1},4,std::move(cells),*registry);
    }
    auto store=FieldStore::create(cfg,registry,chunks);CHECK(store);
    auto initial=store->read();Origin o{{0,0},1,2};
    CHECK(render(initial,{-1,0},o,1,16,3).error==Error::NotDerived);
    CHECK(render(initial,{3,0},o,1,16,3).error==Error::Unknown);
    auto p=store->prepare(initial,1,10,{},{{-1,0},{0,0}});CHECK(p.error==PublishError::None);
    auto preview=p.prepared.preview();
    Staged stage(initial,p.prepared,o,1);
    CHECK(stage.prepare({{-1,0}},2,32,3,32)==Error::NotReady);
    CHECK(stage.prepare({{-1,0},{0,0}},2,31,3,32)==Error::Bounds);
    CHECK(stage.prepare({{-1,0},{0,0}},2,32,3,32)==Error::None);
    CHECK(!stage.committedRender(store->read(),o,1));
    CHECK(stage.commitOffline(*store,p.prepared,10,o,1)==Error::NotReady);
    CHECK(store->read()==initial);
    stage.acknowledgeForOfflineTest(true,true,false);
    CHECK(!stage.ready(initial,p.prepared,10,o,1));
    stage.acknowledgeForOfflineTest(true,true,true);
    CHECK(!stage.ready(initial,p.prepared,9,o,1));
    CHECK(!stage.ready(initial,p.prepared,10,o,2));
    CHECK(!stage.ready(initial,p.prepared,10,Origin{{0,0},2,2},1));
    CHECK(stage.commitOffline(*store,p.prepared,10,o,1)==Error::None);
    auto current=store->read();CHECK(current==preview);
    auto packets=stage.committedRender(current,o,1);CHECK(packets&&packets->size()==2);
    const auto& left=packets->at(0);const auto& right=packets->at(1);
    CHECK(left.localX==-4&&right.localX==0&&left.localZ==0&&right.localZ==0);
    CHECK(left.palette.size()==2&&left.palette[1].id==7&&left.palette[1].family==1);
    CHECK(right.palette.size()==2&&right.palette[1].id==42&&right.palette[1].family==2);
    for(const auto& packet:*packets)for(uint16_t z=0;z<4;++z)for(uint16_t x=0;x<4;++x)
        CHECK(packet.palette.at(packet.channels.at(size_t(z)*4+x)).id==current->chunks().at(packet.version.owner)->at(x,z));
    CHECK(render(current,{-1,0},o,1,15,3).error==Error::Bounds);
    CHECK(render(current,{-1,0},o,1,16,1).error==Error::Bounds);
    CHECK(render(current,{-1,0},Origin{{0,0},1,0},1,16,3).error==Error::Bounds);
    CHECK(geometry(current,{-1,0},o,1,0).error==Error::Bounds);
    auto g=geometry(current,{-1,0},o,1,32);CHECK(g.value);
    const auto contour=current->derived({-1,0});CHECK(g.value->runs.size()==contour->runs.size());
    auto equal=[](Metres m,Point v){return std::abs(m.x-double(v.x-4)*0.025)<1e-12&&std::abs(m.z-double(v.z)*0.025)<1e-12;};
    for(size_t i=0;i<contour->runs.size();++i){
        const auto& run=contour->runs[i];const auto& m=g.value->runs[i];
        CHECK(equal(m.ghostBefore,run.ghostBefore)&&equal(m.a,run.a)&&equal(m.b,run.b)&&equal(m.ghostAfter,run.ghostAfter)&&m.direction==run.direction);
    }
    Dependency independent;CHECK(dependency(current,{-1,0},1,{},independent)==Error::None);
    Origin rebased{{-1,0},2,2};
    CHECK(independent.matches(current,1,rebased)&&!g.value->version.matches(current,1,rebased));
    CHECK(!independent.matches(current,2,o));
    auto rebase=geometry(current,{-1,0},rebased,1,32);CHECK(rebase.value);
    CHECK(std::abs(rebase.value->runs[0].a.x-g.value->runs[0].a.x-0.1)<1e-12);
    auto feature=current->feature({-1,0},0);CHECK(current->resolve(feature));
    Edit edit{current->chunks().at({0,0})->stamp(),{{0,1,0}}};
    auto next=store->prepare(current,2,11,{edit});CHECK(next.error==PublishError::None);
    Staged reject(current,next.prepared,o,2);
    CHECK(reject.prepare({{-1,0},{0,0}},2,32,3,32)==Error::None);
    reject.acknowledgeForOfflineTest(false,true,true);
    CHECK(reject.commitOffline(*store,next.prepared,11,o,2)==Error::NotReady&&store->read()==current);
    auto competing=store->prepare(current,3,11,{edit});CHECK(competing.error==PublishError::None);
    Staged winner(current,competing.prepared,o,3);
    CHECK(winner.prepare({{-1,0},{0,0}},2,32,3,32)==Error::None);
    winner.acknowledgeForOfflineTest(true,true,true);
    CHECK(winner.commitOffline(*store,competing.prepared,11,o,3)==Error::None);
    auto after=store->read();
    reject.acknowledgeForOfflineTest(true,true,true);
    CHECK(reject.commitOffline(*store,next.prepared,11,o,2)==Error::NotReady);
    CHECK(!reject.committedRender(after,o,2)&&!stage.committedRender(after,o,1));
    CHECK(!left.version.matches(after,1,o)&&!independent.matches(after,1,o));
    CHECK(after->derived({-1,0})->owner==contour->owner);
    CHECK(!after->resolve(feature)&&current->resolve(feature));
    // A direct FieldStore CAS does not grant staged consumer publication.
    auto bypass=store->prepare(after,4,12,{},{{-1,0},{0,0}});CHECK(bypass.error==PublishError::None);
    Staged external(after,bypass.prepared,o,4);
    CHECK(external.prepare({{-1,0},{0,0}},2,32,3,32)==Error::None);
    external.acknowledgeForOfflineTest(true,true,true);
    CHECK(store->commit(bypass.prepared,12)==PublishError::None);
    CHECK(!external.committedRender(store->read(),o,4));
    CHECK(stage.prepare({{-1,0},{0,0}},2,32,3,32)==Error::Invalid);
    auto missing=chunks;missing.erase({-2,-1});
    auto ms=FieldStore::create(cfg,registry,missing);CHECK(ms);
    CHECK(ms->prepare(ms->read(),1,1,{},{{-1,0}}).error==PublishError::MissingHalo);
    std::cout<<"PASS "<<checks<<" consumer checks\n";
}
