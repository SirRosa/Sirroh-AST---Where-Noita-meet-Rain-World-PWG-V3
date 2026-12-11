// GP050 IP1 portable composition; no live writer or durable ACK claim.
#include "WorldField/GP050RemovalRaster.h"
#include "WorldField/GP050/RequestIdentity.h"
#include <cstdio>
#include <cstdlib>
using namespace pwg;
using namespace pwg::field;
using namespace pwg::field::a2;
using namespace pwg::gp050;
static void check(bool b,const char* name){if(!b){std::fprintf(stderr,"FAIL %s\n",name);std::exit(1);}}
static void profile(uint16_t side,uint32_t cm){
    Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=side;cfg.cellCmNumerator=cm;
    auto active=ActiveSet::create(cfg,{{-1,0},{0,0}},512);check(bool(active),"active");
    auto reg=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,1,0,true},{42,1,1,1000,1,1,0,true}});
    Chunks chunks;
    for(auto k:active->resident()){
        std::vector<MaterialId> cells(size_t(side)*side);
        if(active->owns(k))for(uint16_t x=0;x<side;++x)cells[size_t(10)*side+x]=k.x<0?7:42;
        chunks.emplace(k,Chunk::create({k,7,1},side,std::move(cells),*reg));
    }
    auto store=FieldStore::create(cfg,reg,std::move(chunks));check(bool(store),"store");
    const a1::Origin origin{{0,0},1,2};
    auto initial=j1prep::prepareInitial(*store,store->read(),7,origin,1,64*1024*1024,*active);
    check(initial.content&&store->commit(initial.content->prepared,1)==PublishError::None,"fixture initial");
    RequestIdentity<> ids(17,7,"session",8);
    ValidatedIntent a,b;
    a.key={91,"conn-a",2,1,"session",8};a.world=17;a.fieldEpoch=7;a.baseTx=1;a.intentTick=9;a.acceptedTick=10;
    a.target.cell={{0,0},0,10};a.target.offsetXmm=uint16_t(cm*5);a.target.offsetZmm=uint16_t(cm*5);
    b=a;b.key={92,"conn-b",2,1,"session",8};b.target.cell.x=2;
    check(ids.bind(scopeOf(a.key))&&ids.bind(scopeOf(b.key)),"trusted scopes");
    auto aa=ids.admitValidated(a,a.key),bb=ids.admitValidated(b,b.key);
    check(aa.execute&&bb.execute&&aa.outcome.j1.id==1&&bb.outcome.j1.id==2,"ordered admission");
    for(int n=0;n<10;++n)check(!ids.admitValidated(a,a.key).execute,"duplicate not dispatch");
    auto changed=a;++changed.target.offsetXmm;
    check(ids.admitValidated(changed,a.key).outcome.status==RequestStatus::Conflict,"altered payload");
    auto root=store->read();
    auto ra=prepareRemovalRequest(a,root,*active,aa.outcome.j1.id);
    auto rb0=prepareRemovalRequest(b,root,*active,bb.outcome.j1.id);
    check(ra.request&&rb0.request&&ra.sink.size()==2,"two material seam");
    check(ra.request->key==aa.outcome.j1&&ra.request->intentTick==a.acceptedTick,"exact D1-D3-D2 key");
    auto apply=[&](const PreparedRemoval& p,uint64_t job){
        std::vector<j1prep::Removal> cells;for(const auto& c:p.request->cells)cells.push_back({c.address,c.expectedOwner,c.expectedSolid});
        auto old=store->read();auto r=j1prep::prepareRemoval(*store,old,7,old->transaction(),cells,origin,job,64*1024*1024,*active);
        check(r.content&&store->read()==old,"unpublished candidate");
        check(store->commit(r.content->prepared,old->tick()+1)==PublishError::None,"fixture commit");
    };
    apply(ra,2);
    check(prepareRemovalRequest(b,store->read(),*active,bb.outcome.j1.id).code==RasterCode::Stale,"old base refused");
    b.baseTx=store->read()->transaction();
    check(ids.admitValidated(b,b.key).outcome==bb.outcome,"rebase processing metadata does not change request identity");
    auto rb=prepareRemovalRequest(b,store->read(),*active,bb.outcome.j1.id);
    check(rb.request&&rb.request->cells.size()<rb0.request->cells.size(),"overlap reduced after rebase");
    check(rb.request->key==bb.outcome.j1&&rb.request->intentTick==b.acceptedTick,"same ordered key/tick on fresh base");
    apply(rb,3);
    check(store->read()->transaction()==3,"ordered Tx fixture");
    auto empty=a;empty.key.sequence=2;empty.baseTx=3;
    auto ea=ids.admitValidated(empty,empty.key);
    check(ea.execute&&prepareRemovalRequest(empty,store->read(),*active,ea.outcome.j1.id).code==RasterCode::NoChange,"zero-Tx NoChange");
    check(ids.noChange(keyOf(empty.key),ea.outcome.j1)&&ids.admitValidated(empty,empty.key).outcome.status==RequestStatus::NoChange&&store->read()->transaction()==3,"retained NoChange");
    std::printf("PASS IP1 profile %u/%u: D1/D3/D2 key, 10 duplicate refusals, conflict, ordered overlap rebase, fixture Tx3, NoChange\n",unsigned(side),unsigned(cm));
}
int main(){profile(128,10);profile(256,5);}
