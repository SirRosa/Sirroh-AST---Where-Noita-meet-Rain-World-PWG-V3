// D4 portable, canonical J1 preparation and owner-bound ordered queue.
#include "WorldField/GP050/IntentQueue.h"
#include <cstdio>
#include <cstdlib>
using namespace pwg;
using namespace pwg::field;
using namespace pwg::field::a2;
using namespace pwg::gp050;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
static void profile(uint16_t side,uint32_t cm){
 Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=side;cfg.cellCmNumerator=cm;
 auto active=ActiveSet::create(cfg,{{-1,0},{0,0}},512);CHECK(active);
 auto reg=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,1,0,true},{42,1,1,1000,1,1,0,true}});
 Chunks chunks;
 for(auto k:active->resident()){
   std::vector<MaterialId> cells(size_t(side)*side);
   if(active->owns(k))for(uint16_t x=0;x<side;++x)cells[size_t(10)*side+x]=k.x<0?7:42;
   chunks.emplace(k,Chunk::create({k,7,1},side,std::move(cells),*reg));
 }
 auto store=FieldStore::create(cfg,reg,std::move(chunks));CHECK(store);
 const a1::Origin origin{{0,0},1,2};
 auto initial=j1prep::prepareInitial(*store,store->read(),7,origin,1,64*1024*1024,*active);
 CHECK(initial.content&&store->commit(initial.content->prepared,1)==PublishError::None);
 RequestIdentity<> ids(17,7,"session",8);
 IntentQueue<4,2,8192> q;
 ValidatedIntent a,b;
 a.key={91,"conn-a",2,1,"session",8};a.world=17;a.fieldEpoch=7;a.baseTx=1;a.intentTick=9;a.acceptedTick=10;
 a.target.cell={{0,0},0,10};a.target.offsetXmm=a.target.offsetZmm=uint16_t(cm*5);
 b=a;b.key={92,"conn-b",2,1,"session",8};b.target.cell.x=2;
 CHECK(ids.bind(scopeOf(a.key))&&ids.bind(scopeOf(b.key)));
 auto aa=ids.admitValidated(a,a.key);CHECK(q.push(a,aa));
 auto ab=a;ab.key.sequence=2;CHECK(q.push(ab,ids.admitValidated(ab,ab.key)));
 auto ac=ab;ac.key.sequence=3;CHECK(!q.room(ac)); // per-principal fairness
 auto bb=ids.admitValidated(b,b.key);CHECK(q.push(b,bb));
 auto bc=b;bc.key.sequence=2;CHECK(q.push(bc,ids.admitValidated(bc,bc.key)));
 CHECK(q.count()==4&&q.bytes()<=8192&&!q.room(ac));
 CHECK(q.front()->request.id==1&&!q.pop(bb.outcome.j1));
 CHECK(q.retry(11)&&q.retry(12)&&q.retry(13)&&!q.retry(14));
 CHECK(q.expired(191)&&!q.expired(190));
 auto ra=q.prepare(store->read(),*active);CHECK(ra.request&&ra.sink.size()==2);
 const auto old=store->read();
 auto rb0=prepareRemovalRequest(b,old,*active,bb.outcome.j1.id);CHECK(rb0.request);
 auto apply=[&](const PreparedRemoval& p,uint64_t job){
    std::vector<j1prep::Removal> cells;for(const auto& c:p.request->cells)cells.push_back({c.address,c.expectedOwner,c.expectedSolid});
    auto root=store->read();auto r=j1prep::prepareRemoval(*store,root,7,root->transaction(),cells,origin,job,64*1024*1024,*active);
    CHECK(r.content&&store->read()==root);
    CHECK(r.content->geometry.size()==active->owners().size());
    CHECK(r.content->render.size()==active->owners().size());
    CHECK(store->commit(r.content->prepared,root->tick()+1)==PublishError::None);
 };
 apply(ra,2);CHECK(q.pop(ra.request->key));
 CHECK(q.front()->request.id==2&&q.prepare(store->read(),*active).code==RasterCode::NoChange);
 CHECK(ids.noChange(q.front()->key,q.front()->request));
 CHECK(q.pop(q.front()->request));
 CHECK(q.front()->request.id==3);
 auto rb=q.prepare(store->read(),*active);CHECK(rb.request&&rb.request->cells.size()<rb0.request->cells.size());
 CHECK(rb.request->baseTransaction==2&&rb.request->intentTick==10);
 for(const auto& c:rb.request->cells)CHECK(c.expectedOwner==store->read()->chunks().at(c.address.chunk)->stamp());
 apply(rb,3);CHECK(q.pop(rb.request->key));
 CHECK(q.front()->request.id==4&&q.prepare(store->read(),*active).code==RasterCode::NoChange);
 CHECK(ids.noChange(q.front()->key,q.front()->request)&&q.pop(q.front()->request));
 CHECK(q.count()==0&&q.bytes()==0&&store->read()->transaction()==3);
 IntentQueue<2,1,1> tiny;CHECK(!tiny.room(a)&&!tiny.push(a,aa));
 std::printf("PASS D4 %u/%u: FIFO, fairness, byte/count caps, 3 retries, expiry, full closure, overlap rebase, Tx3, NoChange\n",unsigned(side),unsigned(cm));
}
int main(){profile(128,10);profile(256,5);}
