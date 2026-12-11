// D4: exact production run cap, never increase it to obtain a pass.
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
 auto reg=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,1,0,true}});
 Chunks chunks;
 for(auto k:active->resident()){
   std::vector<MaterialId> cells(size_t(side)*side);
   if(k==Key{0,0}){
     const int edge=side==128?29:35;
     for(int z=20;z<edge;++z)for(int x=20;x<edge;++x)cells[size_t(z)*side+x]=7;
     for(int n=0;n<127;++n)cells[size_t(20+3*(n/16))*side+(50+3*(n%16))]=7;
   }
   chunks.emplace(k,Chunk::create({k,7,1},side,std::move(cells),*reg));
 }
 auto store=FieldStore::create(cfg,reg,std::move(chunks));CHECK(store);
 const a1::Origin origin{{0,0},1,2};
 auto initial=j1prep::prepareInitial(*store,store->read(),7,origin,1,64*1024*1024,*active);
 CHECK(initial.content&&initial.content->runs==512);
 CHECK(store->commit(initial.content->prepared,1)==PublishError::None);
 auto root=store->read();
 RequestIdentity<> ids(17,7,"session",8);IntentQueue<> q;
 ValidatedIntent i;i.key={91,"conn-a",2,1,"session",8};i.world=17;i.fieldEpoch=7;i.baseTx=1;i.acceptedTick=10;
 i.target.cell={{0,0},uint16_t(side==128?24:27),uint16_t(side==128?24:27)};
 i.target.offsetXmm=i.target.offsetZmm=uint16_t(cm*5);
 CHECK(ids.bind(scopeOf(i.key)));auto a=ids.admitValidated(i,i.key);CHECK(q.push(i,a));
 auto prep=q.prepare(root,*active);CHECK(prep.request&&prep.code==RasterCode::Ready);
 std::vector<j1prep::Removal> cells;for(const auto& c:prep.request->cells)cells.push_back({c.address,c.expectedOwner,c.expectedSolid});
 auto denied=j1prep::prepareRemoval(*store,root,7,1,cells,origin,2,64*1024*1024,*active);
 CHECK(denied.error==j1prep::Error::Bounds&&!denied.content&&store->read()==root&&root->transaction()==1);
 CHECK(root->chunks().at({0,0})->at(i.target.cell.x,i.target.cell.z)==7);
 auto incomplete=root->chunks();incomplete.erase(incomplete.begin());
 auto missing=FieldStore::create(cfg,reg,std::move(incomplete));CHECK(missing);
 CHECK(q.prepare(missing->read(),*active).code==RasterCode::MissingHalo);
 CHECK(ids.reject(q.front()->key,q.front()->request)&&q.pop(q.front()->request)&&q.count()==0);
 std::printf("PASS D4 %u/%u: 512 runs initial, >512 denied atomically, missing halo denied, Tx1 intact\n",unsigned(side),unsigned(cm));
}
int main(){profile(128,10);profile(256,5);}
