// GP-050 D2 portable fixture. Uses actual D1/J1/Material Field types.
#include "WorldField/GP050RemovalRaster.h"
#include <iostream>
#include <cstdlib>
#include <string>
using namespace pwg;
using namespace pwg::field;
using namespace pwg::gp050;
using namespace pwg::field::a2;
static int checks=0;
static void check(bool ok,const char* name) {
    if(!ok){std::cerr<<"FAIL "<<name<<"\n";std::exit(1);}
    ++checks;
}
struct Cell {int x,z;MaterialId id;};
static std::unique_ptr<FieldStore> makeStore(const Config& cfg,const ActiveSet& active,
        const std::vector<Cell>& input,uint64_t epoch=7) {
    auto reg=Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,1000,1,1,0,true},{11,1,1,1000,1,1,0,true},
        {42,1,1,1000,1,1,0,true},{9,2,2,1000,0,0,0,false}});
    Chunks chunks;
    for(auto key:active.resident()){
        std::vector<MaterialId> data(size_t(cfg.side)*cfg.side);
        for(auto c:input){
            auto a=address(c.x,c.z,cfg.side);
            if(a&&a->chunk==key)data[size_t(a->z)*cfg.side+a->x]=c.id;
        }
        chunks.emplace(key,Chunk::create({key,epoch,key.x<0?3ULL:5ULL},
                    cfg.side,std::move(data),*reg));
    }
    return FieldStore::create(cfg,reg,std::move(chunks));
}
static ValidatedIntent intent(const Config& cfg) {
    ValidatedIntent i;
    i.key={91,"conn",2,4,"session",8};
    i.world=cfg.world;i.fieldEpoch=7;i.baseTx=0;i.intentTick=9;i.acceptedTick=10;
    i.target.cell={{0,0},0,10};
    i.target.offsetXmm=cfg.side==128?0:25;
    i.target.offsetZmm=cfg.side==128?50:25;
    i.tool=SandboxRemovalV1;
    return i;
}
static void empty(const PreparedRemoval& r,RasterCode code,const char* name) {
    check(r.code==code&&!r.request&&r.sink.empty(),name);
}
static void profile(uint16_t side,uint32_t cm) {
    Config cfg;cfg.world=1;cfg.generatorVersion=1;cfg.side=side;cfg.cellCmNumerator=cm;
    auto active=ActiveSet::create(cfg,{{-1,0},{0,0}},512);
    check(bool(active),"active profile");
    const int left=side==128?-3:-5,right=side==128?2:5;
    const std::vector<Cell> expected{
        {left,10,42},{-1,10,7},{-2,11,11},
        {1,9,7},{0,10,42},{right,10,11}};
    auto cells=expected;
    cells.insert(cells.end(),{{left-1,10,7},{right+1,10,42},{right,11,42},{0,11,9}});
    auto store=makeStore(cfg,*active,cells);
    check(bool(store),"canonical field store");
    auto root=store->read();
    auto i=intent(cfg);
    const auto r=prepareRemovalRequest(i,root,*active,77);
    check(r.code==RasterCode::Ready&&r.request.has_value(),"Ready");
    const auto& req=*r.request;
    check(req.key==j1::RequestKey{1,7,8,77}&&req.authorityPlayer==91&&
          req.intentTick==10&&req.baseTransaction==0,"D1/J1 metadata");
    check(req.cells.size()==expected.size(),"exact size");
    for(size_t n=0;n<expected.size();++n){
        const auto a=*address(expected[n].x,expected[n].z,side);
        const auto& got=req.cells[n];
        check(got.address.chunk==a.chunk&&got.address.x==a.x&&got.address.z==a.z&&
              got.expectedSolid==expected[n].id&&
              got.expectedOwner==root->chunks().at(a.chunk)->stamp(),"exact address/material/stamp");
        if(n)check(j1prep::addressLess(req.cells[n-1].address,got.address),"strict order/no duplicates");
    }
    check(r.sink.size()==3,"three stable materials");
    check(r.sink[0].id==7&&r.sink[0].removed==2&&
          r.sink[1].id==11&&r.sink[1].removed==2&&
          r.sink[2].id==42&&r.sink[2].removed==2,"exact sorted sink");
    const auto repeat=prepareRemovalRequest(i,root,*active,77);
    check(repeat.request&&repeat.request->cells.size()==req.cells.size(),"deterministic repeat");
    for(size_t n=0;n<req.cells.size();++n){
        auto a=repeat.request->cells[n],b=req.cells[n];
        check(!j1prep::addressLess(a.address,b.address)&&!j1prep::addressLess(b.address,a.address)&&
              a.expectedOwner==b.expectedOwner&&a.expectedSolid==b.expectedSolid,"repeat exact");
    }
    auto air=makeStore(cfg,*active,{{0,10,9}});
    empty(prepareRemovalRequest(i,air->read(),*active,78),RasterCode::NoChange,"air/non-solid NoChange");
    auto bad=i;bad.tool.maxCells=1;
    empty(prepareRemovalRequest(bad,root,*active,79),RasterCode::Bounds,"shape limit no partial");
    empty(prepareRemovalRequest(bad,air->read(),*active,79),RasterCode::Bounds,"empty shape still bounded");
    bad=i;bad.tool.radiusMm=UINT32_MAX;bad.tool.rangeMm=UINT32_MAX;
    empty(prepareRemovalRequest(bad,root,*active,80),RasterCode::Bounds,"huge radius rejected before square");
    bad=i;bad.target.cell.x=side-1;
    empty(prepareRemovalRequest(bad,root,*active,81),RasterCode::Bounds,"active edge no clipping");
    bad=i;bad.target.cell.chunk.x=INT64_MIN;
    empty(prepareRemovalRequest(bad,root,*active,82),RasterCode::Bounds,"negative extreme no wrap");
    bad=i;bad.target.offsetXmm=uint16_t(cm*10);
    empty(prepareRemovalRequest(bad,root,*active,83),RasterCode::Invalid,"invalid offset");
    bad=i;bad.tool.maxCells=side==128?22:81; // manually counted inclusive disk centres
    check(prepareRemovalRequest(bad,root,*active,87).code==RasterCode::Ready,"exact shape limit accepted");
    --bad.tool.maxCells;
    empty(prepareRemovalRequest(bad,root,*active,87),RasterCode::Bounds,"shape limit minus one rejected");
    // Omit a halo from the immutable fixture: fail closed, never assume air.
    auto missing=root->chunks();
    missing.erase(missing.begin());
    auto missingStore=FieldStore::create(cfg,Registry::create({{0,0,0,0,0,0,0,false},
        {7,1,1,1000,1,1,0,true},{11,1,1,1000,1,1,0,true},
        {42,1,1,1000,1,1,0,true},{9,2,2,1000,0,0,0,false}}),std::move(missing));
    check(bool(missingStore),"incomplete root fixture");
    empty(prepareRemovalRequest(i,missingStore->read(),*active,88),RasterCode::MissingHalo,"missing halo no partial");
    // Valid far coordinates at both integer extremes: translate only chunk keys.
    // The global cell coordinate would overflow int64, but chunk-local offset must not.
    for(const int64_t shift:{INT64_MIN+4,INT64_MAX-4}){
        auto farActive=ActiveSet::create(cfg,{{shift-1,0},{shift,0}},512);
        check(bool(farActive),"extreme active owners");
        auto registry=Registry::create({{0,0,0,0,0,0,0,false},
            {7,1,1,1000,1,1,0,true},{11,1,1,1000,1,1,0,true},
            {42,1,1,1000,1,1,0,true},{9,2,2,1000,0,0,0,false}});
        Chunks translated;
        for(const auto& [key,chunk]:root->chunks()){
            const Key next{key.x+shift,key.z};
            translated.emplace(next,Chunk::create({next,7,chunk->stamp().revision},side,
                chunk->copyCells(),*registry));
        }
        auto farStore=FieldStore::create(cfg,registry,std::move(translated));
        check(bool(farStore),"extreme canonical store");
        bad=i;bad.target.cell.chunk.x=shift;
        const auto far=prepareRemovalRequest(bad,farStore->read(),*farActive,89);
        check(far.code==RasterCode::Ready&&far.request&&far.request->cells.size()==expected.size(),"extreme seam exact count");
        for(size_t n=0;n<expected.size();++n){
            auto a=*address(expected[n].x,expected[n].z,side);
            a.chunk.x+=shift;
            const auto& c=far.request->cells[n];
            check(c.address.chunk==a.chunk&&c.address.x==a.x&&c.address.z==a.z&&
                  c.expectedOwner.key==a.chunk&&c.expectedSolid==expected[n].id,"extreme seam exact address");
        }
        check(far.sink.size()==3&&far.sink[0].removed==2&&far.sink[1].removed==2&&
              far.sink[2].removed==2&&farStore->read()->transaction()==0,"extreme sink/immutable");
    }
    bad=i;bad.baseTx=1;
    empty(prepareRemovalRequest(bad,root,*active,84),RasterCode::Stale,"stale base");
    bad=i;bad.fieldEpoch=8;
    empty(prepareRemovalRequest(bad,root,*active,85),RasterCode::Stale,"stale epoch");
    check(store->read()==root&&root->transaction()==0&&air->read()->transaction()==0,"no Tx or field mutation");
    for(auto c:cells){auto a=*address(c.x,c.z,side);
        check(root->chunks().at(a.chunk)->at(a.x,a.z)==c.id,"all materials unchanged");}
    // Real J1 preparation against an activated immutable fixture root (no UE,
    // no writer replacement). This also checks the existing exact sink oracle.
    const a1::Origin origin{{0,0},1,2};
    const auto initial=j1prep::prepareInitial(*store,root,7,origin,1,64*1024*1024,*active);
    check(initial.error==j1prep::Error::None&&initial.content.has_value(),"J1 initial fixture prepare");
    check(store->commit(initial.content->prepared,1)==PublishError::None,"isolated fixture activation");
    const auto live=store->read();
    i.baseTx=live->transaction();
    const auto ready=prepareRemovalRequest(i,live,*active,86);
    check(ready.code==RasterCode::Ready&&ready.request&&ready.request->baseTransaction==1,"live root raster");
    std::vector<j1prep::Removal> removals;
    for(const auto& c:ready.request->cells)removals.push_back({c.address,c.expectedOwner,c.expectedSolid});
    const auto candidate=j1prep::prepareRemoval(*store,live,7,1,removals,origin,2,64*1024*1024,*active);
    check(candidate.error==j1prep::Error::None&&candidate.content.has_value(),"existing J1 prepare accepts request");
    check(candidate.content->sink==std::map<MaterialId,uint64_t>{{MaterialId(7),2ULL},{MaterialId(11),2ULL},{MaterialId(42),2ULL}},"J1 exact sink matches D2");
    const auto preview=candidate.content->prepared.preview();
    check(preview&&preview->transaction()==2&&store->read()==live&&live->transaction()==1,"only unbound preview Tx2");
    for(const auto& c:cells){
        const auto a=*address(c.x,c.z,side);
        const bool remove=std::any_of(expected.begin(),expected.end(),
            [&](const Cell& e){return e.x==c.x&&e.z==c.z;});
        check(preview->chunks().at(a.chunk)->at(a.x,a.z)==(remove?0:c.id),"exact solid to air preview");
        check(live->chunks().at(a.chunk)->at(a.x,a.z)==c.id,"J1 preparation leaves live root unchanged");
    }
    // J1 already owns topology/run admission: a single rectangle has four
    // runs; a circular hole adds runs and must be denied at this test cap.
    auto tight=ActiveSet::create(cfg,{{-1,0},{0,0}},4);
    check(bool(tight),"tight active fixture");
    std::vector<Cell> block;
    for(int z=20;z<=40;++z)for(int x=20;x<=40;++x)block.push_back({x,z,7});
    auto tightStore=makeStore(cfg,*tight,block);
    check(bool(tightStore),"tight canonical store");
    const auto initTight=j1prep::prepareInitial(*tightStore,tightStore->read(),7,
        origin,1,64*1024*1024,*tight);
    check(initTight.error==j1prep::Error::None&&initTight.content&&
          initTight.content->runs==4,"initial four runs");
    check(tightStore->commit(initTight.content->prepared,1)==PublishError::None,"tight fixture activation");
    const auto tightRoot=tightStore->read();
    i.target.cell={{0,0},30,30};
    i.target.offsetXmm=i.target.offsetZmm=uint16_t(cm*5);
    i.baseTx=tightRoot->transaction();
    const auto hole=prepareRemovalRequest(i,tightRoot,*tight,90);
    check(hole.code==RasterCode::Ready&&hole.request,"hole D2 shape accepted");
    removals.clear();
    for(const auto& c:hole.request->cells)removals.push_back({c.address,c.expectedOwner,c.expectedSolid});
    const auto denied=j1prep::prepareRemoval(*tightStore,tightRoot,7,1,
        removals,origin,2,64*1024*1024,*tight);
    check(denied.error==j1prep::Error::Bounds&&!denied.content,"J1 run limit atomically denied");
    check(tightStore->read()==tightRoot&&tightRoot->transaction()==1&&
        tightRoot->chunks().at({0,0})->at(30,30)==7,"run denial leaves original solid/head");
    std::cout<<"PASS profile "<<side<<"/"<<cm<<": seam, inclusive boundary, mixed sink, NoChange, limits, stale, immutable root, J1 run cap\n";
}
int main(){
    profile(128,10);profile(256,5);
    std::cout<<"PASS checks="<<checks<<"\n";
}
