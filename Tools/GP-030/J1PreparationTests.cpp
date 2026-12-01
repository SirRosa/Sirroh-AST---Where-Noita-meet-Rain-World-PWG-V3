#include "WorldField/JointFixtureA.h"
#include <cstdlib>
#include <iostream>
#include <thread>
using namespace pwg::field;
namespace J=pwg::field::a2::j1prep;
static int checks=0;
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(false)
static constexpr size_t Budget=32*1024*1024;
static const a1::Origin Origin{{0,0},1,2};
static const Key Left{-1,0},Right{0,0};
static auto registry(){return Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});}
static Config cfg(){Config c;c.world=1;c.generatorVersion=1;c.generatorHash=8;c.seed=17;c.side=128;c.cellCmNumerator=10;return c;}
static std::vector<J::Removal> seam(const Snapshot& root){
    std::vector<J::Removal> result;
    for(auto key:J::Owners){
        auto stamp=root.chunks().at(key)->stamp();
        for(uint16_t z=64;z<68;++z)
            for(uint16_t x=key==Left?uint16_t(124):uint16_t(0);x<(key==Left?128:4);++x)
                result.push_back({{key,x,z},stamp,key==Left?MaterialId(7):MaterialId(42)});
    }
    return result;
}
int main(){
    auto r=registry();CHECK(r&&r->materials().size()==3&&r->materials().at(42).solid);
    auto chunks=J::fixture(cfg(),*r,1,64,4,7,42);
    CHECK(chunks.size()==12);
    CHECK(J::fixture(cfg(),*r,1,64,0,7,42).empty());
    CHECK(J::fixture(cfg(),*r,1,64,4,7,7).empty());
    auto store=FieldStore::create(cfg(),r,chunks);CHECK(store);
    auto root=store->read();CHECK(root->transaction()==0&&root->tick()==0);
    CHECK(J::prepareInitial(*store,root,1,Origin,1,1).error==J::Error::Bounds);
    CHECK(J::prepareInitial(*store,root,2,Origin,1,Budget).error==J::Error::Stale);
    CHECK(J::prepareInitial(*store,root,1,{{1,0},1,2},1,Budget).error==J::Error::Invalid);
    auto first=J::prepareInitial(*store,root,1,Origin,1,Budget);
    CHECK(first.error==J::Error::None&&first.content);
    auto& initial=*first.content;
    CHECK(initial.geometry.size()==2&&initial.render.size()==2&&initial.sink.empty());
    CHECK(initial.cells==12*size_t(128)*128&&initial.runs==4&&initial.chargedBytes<Budget);
    CHECK(store->read()==root&&!root->derivedReady(Left));
    // Isolated direct FieldStore oracle only. NOT a joint coordinator/renderer receipt.
    CHECK(store->commit(initial.prepared,1)==PublishError::None);
    auto old=store->read();CHECK(old->transaction()==1&&old->tick()==1);
    auto removals=seam(*old);CHECK(removals.size()==32);
    J::RemovalPlan plan;
    CHECK(J::removalPlan(*old,1,removals,plan)==J::Error::None);
    CHECK(plan.edits.size()==2&&plan.sink.at(7)==16&&plan.sink.at(42)==16);
    auto bad=removals;bad.push_back(bad.back());
    CHECK(J::removalPlan(*old,1,bad,plan)==J::Error::Invalid);
    bad=removals;std::swap(bad[0],bad[1]);
    CHECK(J::removalPlan(*old,1,bad,plan)==J::Error::Invalid);
    bad=removals;bad[0].solid=42;
    CHECK(J::removalPlan(*old,1,bad,plan)==J::Error::Invalid);
    bad=removals;bad[0].solid=0;
    CHECK(J::removalPlan(*old,1,bad,plan)==J::Error::Invalid);
    bad=removals;bad[0].expected.revision++;
    CHECK(J::removalPlan(*old,1,bad,plan)==J::Error::Stale);
    bad=removals;bad[0].address.x=128;
    CHECK(J::removalPlan(*old,1,bad,plan)==J::Error::Invalid);
    bad=removals;bad.resize(16);
    CHECK(J::removalPlan(*old,1,bad,plan)==J::Error::Invalid);
    CHECK(J::prepareRemoval(*store,old,1,0,removals,Origin,2,Budget).error==J::Error::Stale);
    CHECK(J::prepareRemoval(*store,old,1,1,removals,Origin,2,1).error==J::Error::Bounds);
    J::Result work;
    auto captured=store->captureForPreparation(old);CHECK(captured);
    std::thread worker([&](){work=J::prepareRemoval(*captured,1,1,removals,Origin,2,Budget);});
    CHECK(store->read()==old&&old->chunks().at(Left)->at(127,64)==7);
    worker.join();
    CHECK(work.error==J::Error::None&&work.content);
    auto& candidate=*work.content;
    auto preview=candidate.prepared.preview();
    CHECK(preview&&preview!=old&&preview->transaction()==2&&preview->tick()==2);
    CHECK(store->read()==old&&old->chunks().at(Right)->at(0,64)==42);
    CHECK(candidate.sink.at(7)==16&&candidate.sink.at(42)==16);
    CHECK(candidate.runs<=J::MaxRuns&&candidate.runs>initial.runs&&candidate.invalidated.size()==initial.runs);
    CHECK(preview->chunks().at(Left)->stamp().revision==2&&preview->chunks().at(Right)->stamp().revision==2);
    CHECK(preview->chunks().at({-2,0})==old->chunks().at({-2,0}));
    for(const auto& f:candidate.invalidated){
        Run resolved;
        CHECK(J::resolveExact(*old,f,resolved)&&J::sameRun(resolved,f.descriptor));
        CHECK(!J::resolveExact(*preview,f,resolved));
    }
    for(const auto& p:candidate.render){
        CHECK(p.version.matches(preview,2,Origin)&&!p.version.matches(old,2,Origin));
        auto chunk=preview->chunks().at(p.version.owner);
        for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x)
            CHECK(p.palette.at(p.channels.at(size_t(z)*128+x)).id==chunk->at(x,z));
    }
    for(const auto& p:candidate.geometry){
        CHECK(p.version.matches(preview,2,Origin));
        CHECK(p.runs.size()==preview->derived(p.version.owner)->runs.size());
    }
    for(const auto& c:removals)
        CHECK(preview->chunks().at(c.address.chunk)->at(c.address.x,c.address.z)==0&&
              old->chunks().at(c.address.chunk)->at(c.address.x,c.address.z)==c.solid);
    CHECK(preview->chunks().at(Left)->at(0,64)==7&&preview->chunks().at(Right)->at(127,64)==42);
    // Discard and reprepare. No commit on worker. A stale base is not retried.
    auto rejected=J::prepareRemoval(*store,old,1,1,removals,Origin,3,Budget);
    CHECK(rejected.content&&store->read()==old);
    rejected.content.reset();CHECK(store->read()==old);
    CHECK(store->commit(candidate.prepared,2)==PublishError::None);
    CHECK(store->read()==preview);
    CHECK(J::prepareRemoval(*store,old,1,1,removals,Origin,4,Budget).error==J::Error::Stale);
    CHECK(J::prepareRemoval(*store,preview,1,2,removals,Origin,4,Budget).error==J::Error::Stale);
    // Incomplete halo must never become implicit air.
    auto missing=chunks;missing.erase({-2,-1});
    auto ms=FieldStore::create(cfg(),r,missing);CHECK(ms);
    CHECK(J::prepareInitial(*ms,ms->read(),1,Origin,1,Budget).error==J::Error::MissingHalo);
    // >128 combined runs: no truncation, no publication.
    auto many=chunks;std::vector<MaterialId> cells(128*128,0);
    for(uint16_t z=2;z<34;z+=2)for(uint16_t x=2;x<34;x+=2)cells[size_t(z)*128+x]=7;
    many[Left]=Chunk::create({Left,1,1},128,std::move(cells),*r);
    auto crowded=FieldStore::create(cfg(),r,many);CHECK(crowded);
    auto before=crowded->read();
    CHECK(J::prepareInitial(*crowded,before,1,Origin,1,Budget).error==J::Error::Bounds);
    CHECK(crowded->read()==before);
    std::cout<<"PASS "<<checks<<" J1 A preparation checks (isolated oracle; not shared seam)\n";
}
