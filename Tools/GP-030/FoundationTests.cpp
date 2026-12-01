#include "WorldField/Publication.h"
#include <cstdlib>
#include <iostream>
#include <thread>
#include <tuple>

using namespace pwg::field;
static int checks=0;
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(false)
static std::shared_ptr<const Registry> registry(){
    return Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
}
static Config config(uint16_t side=4){Config c;c.world=1;c.generatorVersion=1;c.generatorHash=8;c.seed=17;c.side=side;return c;}
static Chunks emptyGrid(const Registry& r,int xmin=-1,int xmax=2,int zmin=-1,int zmax=1,uint16_t n=4){
    Chunks chunks;
    for(int z=zmin;z<=zmax;++z)for(int x=xmin;x<=xmax;++x){
        Key k{x,z};chunks[k]=Chunk::create({k,1,1},n,std::vector<MaterialId>(size_t(n)*n),r);
    }
    return chunks;
}
static void set(Chunks& cs,const Registry& r,Key k,uint16_t x,uint16_t z,MaterialId id){
    auto cells=cs.at(k)->copyCells();cells[size_t(z)*cs.at(k)->side()+x]=id;
    cs[k]=Chunk::create(cs.at(k)->stamp(),cs.at(k)->side(),std::move(cells),r);
}
static void addresses(){
    CHECK(!address(0,0,0));CHECK(!address(0,0,3));
    auto a=address(-1,-5,4);CHECK(a&&a->chunk==Key({-1,-2})&&a->x==3&&a->z==3);
    auto low=address(INT64_MIN,INT64_MAX,128);CHECK(low&&low->x==0&&low->z==127);
    CHECK(!offset({{INT64_MAX,0},3,0},1,0,4));
    CHECK(!offset({{INT64_MIN,0},0,0},-1,0,4));
    CHECK(offset({{INT64_MIN,0},0,0},3,0,4)->x==3);
    CHECK(!relativeAxis(INT64_MAX,INT64_MIN,0,4,8));
    CHECK(!relativeAxis(INT64_MIN,INT64_MAX,0,4,8));
    CHECK(relativeAxis(INT64_MIN+2,INT64_MIN,3,4,8)==11);
    CHECK(relativeAxis(-2,1,3,4,8)==-9);
    for(int64_t i=-1025;i<1025;++i){
        auto v=address(i,i,128);CHECK(v);CHECK(v->chunk.x*128+v->x==i);
        auto b=offset(*v,-257,257,128);CHECK(b&&b->chunk.x*128+b->x==i-257&&b->chunk.z*128+b->z==i+257);
    }
}
static void data(){
    auto r=registry();CHECK(r);
    auto reordered=Registry::create({*r->find(42),*r->find(0),*r->find(7)});CHECK(reordered&&r->hash()==reordered->hash());
    CHECK(!Registry::create({*r->find(0),*r->find(0)}));
    CHECK(!Chunk::create({{0,0},1,1},4,std::vector<MaterialId>(16,9),*r));
    auto c=Chunk::create({{0,0},1,1},128,std::vector<MaterialId>(128*128,7),*r);
    CHECK(c&&c->cellBytes()==sizeof(MaterialId));
    auto cells=c->copyCells();cells[0]=0;
    auto mixed=Chunk::create({{0,0},1,2},128,cells,*r);
    CHECK(mixed&&mixed->cellBytes()==128*128*sizeof(MaterialId)&&c->at(0,0)==7);
    Config cfg=config();CHECK(sampleHash(cfg,{-3,3},0,0)==10231610533292889068ULL);Chunks forward,reverse;
    for(int i=-3;i<=3;++i)forward[{i,-i}]=controlBase(cfg,{{i,-i},1,1},*r,7);
    for(int i=3;i>=-3;--i)reverse[{i,-i}]=controlBase(cfg,{{i,-i},1,1},*r,7);
    for(auto& p:forward)CHECK(p.second->contentHash()==reverse.at(p.first)->contentHash());
    auto far=controlBase(cfg,{{INT64_MIN,INT64_MAX},1,1},*r,7);CHECK(far);
}
using Unit=std::tuple<int,int,int>;
static std::set<Unit> expand(const Contour& c,int n){
    std::set<Unit> result;
    for(const auto& r:c.runs){
        Point p=r.a;int guard=0;
        while(!(p==r.b)){
            CHECK(++guard<=n);
            CHECK(result.emplace(int(c.owner.key.x)*n+p.x,int(c.owner.key.z)*n+p.z,r.direction).second);
            p=step(p,r.direction);
        }
    }
    CHECK(result.size()==c.unitEdges);return result;
}
static void geometry(){
    auto r=registry();
    for(unsigned mask=0;mask<16;++mask){
        auto cs=emptyGrid(*r);
        for(unsigned b=0;b<4;++b)if(mask&(1u<<b))set(cs,*r,{0,0},uint16_t(1+b%2),uint16_t(1+b/2),7);
        auto c=contours(cs,{0,0},4,*r);CHECK(c.error==BuildError::None&&c.value);
        expand(*c.value,4);
        int twiceArea=0,count=0;
        for(unsigned b=0;b<4;++b)if(mask&(1u<<b))++count;
        for(const auto& run:c.value->runs)twiceArea+=run.a.x*run.b.z-run.b.x*run.a.z;
        CHECK(twiceArea==2*count);
        if(mask==9||mask==6){ // touching diagonals must turn around each solid, not cross into it
            CHECK(c.value->runs.size()==8);
            for(const auto& run:c.value->runs){
                int dx=run.a.x-run.ghostBefore.x,dz=run.a.z-run.ghostBefore.z;
                int ex=run.b.x-run.a.x,ez=run.b.z-run.a.z;
                CHECK(dx*ez-dz*ex>0);
            }
        }
    }
    auto hole=emptyGrid(*r);
    for(uint16_t z=0;z<4;++z)for(uint16_t x=0;x<4;++x)if(x==0||z==0||x==3||z==3)set(hole,*r,{0,0},x,z,7);
    auto hc=contours(hole,{0,0},4,*r);CHECK(hc.value&&hc.value->runs.size()==8);
    int area=0;for(auto& run:hc.value->runs)area+=run.a.x*run.b.z-run.b.x*run.a.z;CHECK(area==24);
    CHECK(contours(hole,{0,0},4,*r,1).error==BuildError::EdgeBudget);
    hole.erase({-1,-1});CHECK(contours(hole,{0,0},4,*r).error==BuildError::MissingHalo);
    CHECK(contours(hole,{INT64_MAX,0},4,*r).error!=BuildError::None);
    // Compare merged per-chunk output against an independent raster boundary oracle.
    uint32_t rng=123;
    for(int trial=0;trial<100;++trial){
        const int shift=(trial%2)?-1:0;
        auto cs=emptyGrid(*r,-2,2);bool occupancy[4][8]{};
        for(int z=0;z<4;++z)for(int x=0;x<8;++x){
            rng=rng*1664525u+1013904223u;occupancy[z][x]=(rng>>29)<3;
            if(occupancy[z][x])set(cs,*r,{x/4+shift,0},uint16_t(x%4),uint16_t(z),7);
        }
        auto filled=[&](int x,int z){return x>=0&&x<8&&z>=0&&z<4&&occupancy[z][x];};
        std::set<Unit> expected,actual;
        for(int z=0;z<4;++z)for(int x=0;x<8;++x)if(filled(x,z)){
            if(!filled(x,z-1))expected.emplace(x+shift*4,z,0);
            if(!filled(x+1,z))expected.emplace(x+1+shift*4,z,1);
            if(!filled(x,z+1))expected.emplace(x+1+shift*4,z+1,2);
            if(!filled(x-1,z))expected.emplace(x+shift*4,z+1,3);
        }
        for(int k=0;k<2;++k){
            auto c=contours(cs,{k+shift,0},4,*r);CHECK(c.value);
            for(auto e:expand(*c.value,4))CHECK(actual.insert(e).second);
            for(auto& run:c.value->runs){
                CHECK(!(run.ghostBefore==run.a)&&!(run.ghostAfter==run.b));
                // Ghost edges are real exposed edges in the whole raster, including seams.
                auto toUnit=[&](Point a,Point b)->Unit{
                    int dir=b.x>a.x?0:(b.z>a.z?1:(b.x<a.x?2:3));return {(k+shift)*4+a.x,a.z,dir};
                };
                CHECK(expected.count(toUnit(run.ghostBefore,run.a))==1);
                CHECK(expected.count(toUnit(run.b,run.ghostAfter))==1);
            }
        }
        CHECK(actual==expected);
    }
    // Straight surface crossing seam: no fake caps; ghosts continue collinearly.
    auto cs=emptyGrid(*r);for(int x=0;x<8;++x)set(cs,*r,{x/4,0},uint16_t(x%4),1,7);
    auto left=contours(cs,{0,0},4,*r),right=contours(cs,{1,0},4,*r);CHECK(left.value&&right.value);
    for(const auto& run:left.value->runs)if(run.b.x==4&&run.direction==0)CHECK(run.ghostAfter==Point({5,1}));
}
static Edit edit(const Snapshot& s,Key k,uint16_t x,uint16_t z,MaterialId id){
    return {s.chunks().at(k)->stamp(),{{x,z,id}}};
}
static void publication(){
    auto r=registry();auto cs=emptyGrid(*r);auto store=FieldStore::create(config(),r,cs);CHECK(store);
    auto initial=store->read();CHECK(!initial->derivedReady({0,0}));
    auto activate=store->prepare(initial,1,10,{},{{0,0},{1,0}});CHECK(activate.error==PublishError::None);
    CHECK(store->read()==initial&&!initial->derivedReady({0,0}));
    CHECK(store->commit(activate.prepared,9)==PublishError::WrongTick);
    CHECK(store->commit(activate.prepared,10)==PublishError::None);
    CHECK(store->commit(activate.prepared,11)==PublishError::AlreadyCommitted);
    auto old=store->read();CHECK(old->derivedReady({0,0}));
    auto a=store->prepare(old,2,11,{edit(*old,{0,0},3,1,7),edit(*old,{1,0},0,1,7)});
    auto stale=store->prepare(old,3,12,{edit(*old,{0,0},2,1,7)});
    CHECK(a.error==PublishError::None&&stale.error==PublishError::None);
    CHECK(store->commit(a.prepared,11)==PublishError::None);
    CHECK(store->commit(stale.prepared,12)==PublishError::Conflict);
    auto now=store->read();CHECK(now->chunks().at({0,0})->at(3,1)==7&&now->chunks().at({1,0})->at(0,1)==7);
    CHECK(old->chunks().at({0,0})->at(3,1)==0&&old->derived({0,0})->runs.empty());
    // Changing only neighbor rebuilds unchanged owner's derived bundle (feature invalidation).
    auto previous=now->derived({0,0});
    auto handle=now->feature({0,0},0);CHECK(now->resolve(handle));
    CHECK(!now->resolve(now->feature({0,0},10000)));
    auto neighborEdit=store->prepare(now,3,12,{edit(*now,{1,0},0,1,0)});
    CHECK(neighborEdit.error==PublishError::None);
    CHECK(store->commit(neighborEdit.prepared,12)==PublishError::None);
    CHECK(store->read()->derived({0,0})!=previous);
    CHECK(!store->read()->resolve(handle)&&now->resolve(handle));
    CHECK(store->read()->derived({0,0})->owner==previous->owner);
    auto invalid=edit(*store->read(),{0,0},0,0,7);invalid.expected.epoch=2;
    CHECK(store->prepare(store->read(),4,13,{invalid}).error==PublishError::Conflict);
    auto before=store->read();
    auto invalidBatch=store->prepare(before,4,13,{edit(*before,{0,0},1,1,42),edit(*before,{1,0},4,0,7)});
    CHECK(invalidBatch.error==PublishError::Invalid&&store->read()==before);
    auto other=FieldStore::create(config(),r,cs);CHECK(other->commit(a.prepared,11)==PublishError::Invalid);
    auto missing=emptyGrid(*r);missing.erase({-1,-1});
    auto small=FieldStore::create(config(),r,missing);
    CHECK(small->prepare(small->read(),1,1,{},{{0,0}}).error==PublishError::MissingHalo);
    Limits limit;limit.unitEdgesPerChunk=1;auto limited=FieldStore::create(config(),r,cs,limit);
    auto overflow=limited->prepare(limited->read(),1,1,{edit(*limited->read(),{0,0},1,1,7)},{{0,0}});
    CHECK(overflow.error==PublishError::Budget&&limited->read()->transaction()==0);
    // Reader sees one immutable root, never half a two-chunk commit.
    std::atomic<bool> stop{false},bad{false};
    std::thread reader([&]{while(!stop.load()){
        auto s=store->read();
        auto l=s->chunks().at({0,0})->at(0,0),rr=s->chunks().at({1,0})->at(3,3);
        if(l!=rr)bad.store(true);
    }});
    for(uint64_t i=0;i<50;++i){
        auto s=store->read();MaterialId m=(i%2)?0:7;
        auto p=store->prepare(s,4+i,13+i,{edit(*s,{0,0},0,0,m),edit(*s,{1,0},3,3,m)});
        CHECK(p.error==PublishError::None);CHECK(store->commit(p.prepared,13+i)==PublishError::None);
    }
    stop.store(true);reader.join();CHECK(!bad.load());
}
int main(){addresses();data();geometry();publication();std::cout<<"PASS "<<checks<<" checks\n";}
