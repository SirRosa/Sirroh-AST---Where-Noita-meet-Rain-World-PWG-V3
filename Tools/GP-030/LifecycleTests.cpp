#include "WorldField/LifecycleA2.h"
#include "WorldField/RasterA2.h"
#include <cstdlib>
#include <iostream>
#include <thread>
using namespace pwg::field;
using namespace pwg::field::a2;
static int checks=0;
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(false)
static auto registry(){return Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});}
static Config cfg(uint16_t n=4){Config c;c.world=1;c.generatorVersion=1;c.generatorHash=8;c.seed=17;c.side=n;return c;}
static auto chunk(const Registry& r,Stamp s,MaterialId id=0,uint16_t n=4){
    return Chunk::create(s,n,std::vector<MaterialId>(size_t(n)*n,id),r);
}
static Chunks grid(const Registry& r){
    Chunks c;for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){Key k{x,z};c[k]=chunk(r,{k,1,1},z==0?7:0);}return c;
}
static Receipt receipt(const Snapshot& s,Key k){
    auto c=s.chunks().at(k);return {c->stamp(),c->contentHash(),1}; // modeled durable-owner receipt
}
static uint64_t load(Lifecycle& owner,const Registry& r,Stamp s,uint64_t tick,MaterialId id=0){
    CHECK(owner.request(s)==Code::Ok);auto w=owner.take();CHECK(w&&w->kind==Kind::Load);
    const auto gen=w->generation;w.reset();
    CHECK(owner.complete({gen,BuildError::None,chunk(r,s,id),{}})==Code::Ok);
    CHECK(owner.commit(gen,tick)==Code::Ok);return gen;
}
static uint64_t deriveCommit(Lifecycle& owner,Key k,uint64_t tick){
    CHECK(owner.requestDerived(k)==Code::Ok);auto w=owner.take();CHECK(w);
    const auto id=w->generation;auto result=derive(*w);w.reset();
    CHECK(owner.complete(std::move(result))==Code::Ok);CHECK(owner.commit(id,tick)==Code::Ok);return id;
}
static void lifecycle(){
    auto r=registry();auto cs=grid(*r);Key left{-1,0},right{0,0},halo{-2,-1};
    cs.erase(halo);auto owner=Lifecycle::create(cfg(),r,std::move(cs));CHECK(owner);
    CHECK(owner->state(halo)==State::Absent&&owner->state(left)==State::DataReady);
    CHECK(owner->requestDerived(left)==Code::MissingHalo&&owner->state(left)==State::Error);
    CHECK(!owner->read()->derivedReady(left));
    auto unloaded=owner->read();
    load(*owner,*r,{halo,1,1},1);
    CHECK(owner->state(halo)==State::DataReady&&!unloaded->chunks().count(halo));
    deriveCommit(*owner,left,2);CHECK(owner->state(left)==State::DerivedReady);
    CHECK(owner->markActiveForOfflineTest(left,false)==Code::NotReady);
    CHECK(owner->markActiveForOfflineTest(left,true)==Code::Ok);
    CHECK(owner->pinGameplay(left)==Code::Ok);
    CHECK(owner->deactivateForOfflineTest(left)==Code::Referenced);
    CHECK(owner->beginRetire(halo)==Code::Referenced);
    CHECK(owner->editOffline({{owner->read()->chunks().at(right)->stamp(),{{0,1,0}}}},3)==Code::Referenced);
    CHECK(owner->unpinGameplay(left)==Code::Ok);
    CHECK(owner->deactivateForOfflineTest(left)==Code::Ok);
    CHECK(owner->dropDerived(left,3)==Code::Ok);
    CHECK(owner->beginRetire(halo)==Code::Dirty);
    CHECK(owner->recordDurableReceipt(receipt(*owner->read(),halo))==Code::Ok);
    auto before=owner->read();CHECK(owner->beginRetire(halo)==Code::Ok);
    CHECK(owner->state(halo)==State::Retiring&&owner->requestDerived(left)==Code::Referenced);
    CHECK(owner->editOffline({{before->chunks().at(right)->stamp(),{{0,1,0}}}},4)==Code::Referenced);
    CHECK(owner->cancelRetire(halo)==Code::Ok);
    CHECK(owner->beginRetire(halo)==Code::Ok);
    CHECK(owner->finishRetire(halo,4)==Code::Ok&&owner->state(halo)==State::Persisted);
    CHECK(before->chunks().count(halo)&&!owner->read()->chunks().count(halo));
    CHECK(owner->request({halo,2,1})==Code::Stale);
    CHECK(owner->request({halo,1,2})==Code::Stale);
    CHECK(owner->request({halo,1,1})==Code::Ok);auto w=owner->take();CHECK(w);
    auto gen=w->generation;w.reset();
    CHECK(owner->complete({gen,BuildError::None,chunk(*r,{halo,1,1},42),{}})==Code::Invalid);
    CHECK(owner->state(halo)==State::Error);
    load(*owner,*r,{halo,1,1},5);CHECK(owner->state(halo)==State::DataReady);
    CHECK(owner->recordDurableReceipt(receipt(*owner->read(),right))==Code::Ok);
    auto old=owner->read();auto stamp=old->chunks().at(right)->stamp();
    CHECK(owner->editOffline({{stamp,{{0,1,42}}}},6)==Code::Ok);
    CHECK(owner->beginRetire(right)==Code::Dirty);
    CHECK(owner->recordDurableReceipt(receipt(*old,right))==Code::Stale);
    CHECK(old->chunks().at(right)->at(0,1)==7&&owner->read()->chunks().at(right)->at(0,1)==42);
    CHECK(owner->recordDurableReceipt(receipt(*owner->read(),right))==Code::Ok);
    CHECK(owner->beginRetire(right)==Code::Ok&&owner->finishRetire(right,7)==Code::Ok);
    CHECK(owner->request(stamp)==Code::Stale);
}
static void jobs(){
    auto r=registry();Budget b;b.jobs=2;b.running=1;b.records=14;
    auto owner=Lifecycle::create(cfg(),r,grid(*r),{},b);CHECK(owner);
    Key a{-1,0},c{0,0},newKey{3,3};
    CHECK(owner->requestDerived(a)==Code::Ok);auto w=owner->take();CHECK(w);
    auto id=w->generation;auto in=owner->inputBytes(),out=owner->outputBytes();
    CHECK(owner->cancel(id)==Code::Ok&&owner->running()==1&&owner->pending()==1);
    CHECK(owner->inputBytes()==in&&owner->outputBytes()==out);
    CHECK(owner->requestDerived(a)==Code::Ok&&owner->ticket(a)!=id);
    auto next=owner->ticket(a);CHECK(!owner->take());
    CHECK(owner->request({newKey,1,1})==Code::Backpressure);
    auto late=derive(*w);w.reset();
    CHECK(owner->complete(std::move(late))==Code::Stale&&owner->running()==0);
    CHECK(owner->ticket(a)==next);w=owner->take();CHECK(w&&w->generation==next);
    auto value=derive(*w);w.reset();CHECK(owner->complete(std::move(value))==Code::Ok);
    CHECK(owner->cancel(next)==Code::Ok&&owner->pending()==0&&owner->inputBytes()==0&&owner->outputBytes()==0);
    CHECK(owner->commit(next,1)==Code::Stale);
    CHECK(owner->requestDerived(a,a1::Origin{{0,0},1,2})==Code::Ok);w=owner->take();CHECK(w);
    owner->setOrigin({{1,0},2,2});value=derive(*w);w.reset();
    CHECK(owner->complete(std::move(value))==Code::Stale);
    CHECK(owner->requestDerived(a)==Code::Ok);w=owner->take();CHECK(w);
    owner->setOrigin({{2,0},3,2});id=w->generation;value=derive(*w);w.reset();
    CHECK(owner->complete(std::move(value))==Code::Ok);
    CHECK(owner->commit(id,1)==Code::Ok); // origin-independent contour survives rebase
    CHECK(owner->requestDerived(c)==Code::Ok);w=owner->take();CHECK(w);
    auto root=owner->read();
    CHECK(owner->editOffline({{root->chunks().at(a)->stamp(),{{1,1,42}}}},2)==Code::Ok);
    value=derive(*w);w.reset();CHECK(owner->complete(std::move(value))==Code::Stale);
    CHECK(owner->state(c)==State::DataReady);
    // Retiring a halo during a running derive: staged result must not publish.
    Key edge{1,1};
    CHECK(owner->requestDerived(c)==Code::Ok);w=owner->take();CHECK(w);id=w->generation;
    CHECK(owner->recordDurableReceipt(receipt(*owner->read(),edge))==Code::Ok);
    CHECK(owner->beginRetire(edge)==Code::Ok);
    value=derive(*w);w.reset();CHECK(owner->complete(std::move(value))==Code::Ok);
    CHECK(owner->commit(id,3)==Code::Referenced);
    CHECK(owner->finishRetire(edge,3)==Code::Ok);
    CHECK(owner->requestDerived(c)==Code::MissingHalo);
}
static void budgets(){
    auto r=registry();Budget b;b.roots=2;b.records=2;
    auto owner=Lifecycle::create(cfg(),r,{}, {},b);CHECK(owner);
    auto retained=owner->read();
    load(*owner,*r,{{0,0},1,1},1);
    CHECK(owner->request({{1,0},1,1})==Code::Ok);auto w=owner->take();CHECK(w);
    auto gen=w->generation;w.reset();CHECK(owner->complete({gen,BuildError::None,chunk(*r,{{1,0},1,1}),{}})==Code::Ok);
    CHECK(owner->commit(gen,2)==Code::Backpressure&&!owner->read()->chunks().count({1,0}));
    retained.reset();CHECK(owner->commit(gen,2)==Code::Ok);
    CHECK(owner->request({{2,0},1,1})==Code::Backpressure);
    Budget tiny;tiny.outputBytes=1;auto small=Lifecycle::create(cfg(),r,{}, {},tiny);CHECK(small);
    CHECK(small->request({{0,0},1,1})==Code::Backpressure&&small->pending()==0);
    tiny.outputBytes=1024;tiny.inputBytes=1;small=Lifecycle::create(cfg(),r,{}, {},tiny);CHECK(small);
    CHECK(small->request({{0,0},1,1})==Code::Backpressure);
    Budget bytes;bytes.rootBytes=4096;
    auto capped=Lifecycle::create(cfg(128),r,{}, {},bytes);CHECK(capped);
    Stamp big{{0,0},1,1};
    CHECK(capped->request(big)==Code::Ok);w=capped->take();CHECK(w);gen=w->generation;w.reset();
    CHECK(capped->complete({gen,BuildError::None,chunk(*r,big,0,128),{}})==Code::Ok);
    CHECK(capped->commit(gen,1)==Code::Backpressure&&capped->read()->chunks().empty());
    CHECK(capped->cancel(gen)==Code::Ok&&capped->outputBytes()==0);
    // Exclusive worker result handoff; reservations remain charged if an alias exists.
    auto aliases=Lifecycle::create(cfg(),r,{});CHECK(aliases);
    Stamp key{{0,0},1,1};
    CHECK(aliases->request(key)==Code::Ok);w=aliases->take();CHECK(w);gen=w->generation;w.reset();
    auto payload=chunk(*r,key,7);auto copy=payload;
    CHECK(aliases->complete({gen,BuildError::None,std::move(payload),{}})==Code::Busy);
    CHECK(aliases->running()==1&&aliases->outputBytes()>0);
    CHECK(aliases->complete({gen,BuildError::None,std::move(copy),{}})==Code::Ok);
    CHECK(aliases->commit(gen,1)==Code::Ok);
    // Loader must not smuggle a large reserved capacity through a small logical payload.
    auto capacity=Lifecycle::create(cfg(),r,{});CHECK(capacity);
    CHECK(capacity->request(key)==Code::Ok);w=capacity->take();CHECK(w);gen=w->generation;w.reset();
    std::vector<MaterialId> oversized;oversized.reserve(65536);oversized.resize(16);oversized[0]=7;
    auto dense=Chunk::create(key,4,std::move(oversized),*r);CHECK(dense&&dense->cellBytes()==32);
    CHECK(dense->allocatedCellBytes()>=65536*sizeof(MaterialId));
    CHECK(capacity->complete({gen,BuildError::None,std::move(dense),{}})==Code::Invalid);
    CHECK(capacity->read()->chunks().empty()&&capacity->outputBytes()==0);
    // Old running load after cancel/re-request: generation cannot resurrect data.
    auto empty=Lifecycle::create(cfg(),r,{});CHECK(empty);Stamp s{{0,0},1,1};
    CHECK(empty->request(s)==Code::Ok);w=empty->take();CHECK(w);gen=w->generation;
    CHECK(empty->cancel(gen)==Code::Ok);load(*empty,*r,s,1,7);
    w.reset();CHECK(empty->complete({gen,BuildError::None,chunk(*r,s,42),{}})==Code::Stale);
    CHECK(empty->read()->chunks().at(s.key)->at(0,0)==7);
}
static void rasterFixture(){
    auto r=registry();auto cs=grid(*r);
    auto make=[&](Key k,uint16_t x,MaterialId id){
        auto cells=std::vector<MaterialId>(16);cells[4+x]=id;
        cs[k]=Chunk::create({k,1,1},4,std::move(cells),*r);
    };
    make({-1,0},3,7);make({0,0},0,42);
    auto owner=Lifecycle::create(cfg(),r,std::move(cs));CHECK(owner);
    deriveCommit(*owner,{-1,0},1);deriveCommit(*owner,{0,0},2);
    auto root=owner->read();a1::Origin origin{{0,0},1,2};
    auto left=a1::render(root,{-1,0},origin,1,16,3),right=a1::render(root,{0,0},origin,1,16,3);
    CHECK(left.value&&right.value&&left.value->localX==-4&&right.value->localX==0);
    std::vector<Tint> palette{{42,{43,91,137,255}},{7,{48,58,66,255}}};
    auto a=raster(*left.value,palette,16),b=raster(*right.value,palette,16);
    CHECK(a.value&&b.value&&a.value->at(11).r==66&&b.value->at(8).r==137);
    CHECK(a.value->at(0).a==0&&b.value->at(0).a==0);
    CHECK(raster(*left.value,palette,15).error==a1::Error::Bounds);
    CHECK(raster(*left.value,{{42,{1,2,3,255}}},16).error==a1::Error::Invalid);
}
static void actualWorker(){
    auto r=registry();auto owner=Lifecycle::create(cfg(128),r,{});CHECK(owner);
    // Populate through the actual request/commit lifecycle.
    for(int z=-1;z<=1;++z)for(int x=-1;x<=1;++x){
        Stamp stamp{{x,z},1,1};
        CHECK(owner->request(stamp)==Code::Ok);auto work=owner->take();CHECK(work);
        const auto id=work->generation;work.reset();
        CHECK(owner->complete({id,BuildError::None,chunk(*r,stamp,7,128),{}})==Code::Ok);
        CHECK(owner->commit(id,owner->read()->tick()+1)==Code::Ok);
    }
    CHECK(owner->requestDerived({0,0})==Code::Ok);auto work=owner->take();CHECK(work);
    const auto id=work->generation;WorkerResult result;
    std::atomic<bool> go{false},started{false};
    std::thread worker([w=std::move(*work),&go,&started,&result]{
        started.store(true);
        while(!go.load())std::this_thread::yield();
        result=derive(w);
    });
    work.reset();
    while(!started.load())std::this_thread::yield();
    CHECK(owner->cancel(id)==Code::Ok&&owner->running()==1&&owner->outputBytes()>0);
    CHECK(owner->requestDerived({0,0})==Code::Ok);
    go.store(true);worker.join();
    CHECK(owner->complete(std::move(result))==Code::Stale&&owner->running()==0);
    CHECK(!owner->read()->derivedReady({0,0}));
    auto next=owner->take();CHECK(next);const auto gen=next->generation;
    result=derive(*next);next.reset();
    CHECK(owner->complete(std::move(result))==Code::Ok&&owner->commit(gen,10)==Code::Ok);
    CHECK(owner->read()->derivedReady({0,0}));
}
int main(){lifecycle();jobs();budgets();rasterFixture();actualWorker();std::cout<<"PASS "<<checks<<" lifecycle checks\n";}
