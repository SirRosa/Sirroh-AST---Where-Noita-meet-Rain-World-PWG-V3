// H3 canonical field evidence ONLY, no solver/UE mutation. Uses actual
// GP030 FieldStore and preparation, authored same overhead/floor rows as D8.
#include "AnchorLossReview32.h"
#include <iostream>
using namespace d32;using namespace d32::hybrid;
namespace f=pwg::field;namespace jprep=f::a2::j1prep;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
struct Fixture {
    std::unique_ptr<f::FieldStore> store;
    MountWitness old;
    bool init(){
        f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
        auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
        if(!reg)return false;
        auto chunks=jprep::fixture(cfg,*reg,1,2,1,7,42);
        for(auto& [key,chunk]:chunks)if(key.z==0){
            auto cells=chunk->copyCells();
            for(size_t i=0;i<128;++i)cells[60*128+i]=key.x<0?7:42;
            chunk=f::Chunk::create(chunk->stamp(),128,std::move(cells),*reg);
            if(!chunk)return false;
        }
        f::Limits limits;limits.chunks=12;limits.editedChunks=2;limits.totalRuns=128;
        store=f::FieldStore::create(cfg,reg,std::move(chunks),limits);
        if(!store)return false;
        auto initial=jprep::prepareInitial(*store,store->read(),1,{{0,0},1,2},1,64*1024*1024);
        if(!initial.content||store->commit(initial.content->prepared,1)!=f::PublishError::None)return false;
        auto root=store->read();auto contour=root->derived({-1,0});
        auto geometry=f::a1::geometry(root,{-1,0},{{0,0},1,2},1,128);
        if(!contour||!geometry.value||geometry.value->runs.size()!=contour->runs.size())return false;
        size_t found=0;
        for(size_t i=0;i<contour->runs.size();++i){
            if(!supportsPoint(geometry.value->runs[i],{-640,600}))continue;
            ++found;old={root,{contour->owner,contour->dependencies,contour->runs[i]},{{0,0},1,2},{-640,600}};
        }
        return found==1;
    }
    jprep::Result remove(uint16_t x,uint16_t z,bool bothMountCells=false){
        auto root=store->read();
        const auto ls=root->chunks().at({-1,0})->stamp(),rs=root->chunks().at({0,0})->stamp();
        std::vector<jprep::Removal> edits{{{{-1,0},x,z},ls,7}};
        if(bothMountCells)edits.push_back({{{-1,0},uint16_t(x+1),z},ls,7});
        edits.push_back({{{0,0},127,2},rs,42}); // existing two-owner seam contract
        return jprep::prepareRemoval(*store,root,1,root->transaction(),edits,old.origin,2,64*1024*1024);
    }
};
static Descriptor d(){Descriptor x;x.epoch=9;x.first=10;x.group=7;x.generation=3;x.feature=61;x.geometryRevision=1;x.anchor={-640,595};return x;}
int main(){
    using M=MountDisposition;
    Fixture a;
    check("actual canonical initial overhead underside committed",a.init());
    if(!a.store||!a.old.base)return 1;
    auto unrelated=a.remove(0,2);
    check("real two-owner floor removal preparation",bool(unrelated.content));
    if(!unrelated.content)return 1;
    auto& p=*unrelated.content;
    auto result=classifyPreparedMount(a.old,p,2);
    check("halo changes but same physical mount requires rebind not release",result==M::RebindRequired&&!reviewDetachLayout(d(),a.old,p,2));
    check("pure observation leaves field base intact",a.store->read()==a.old.base&&a.store->read()->transaction()==1);
    auto stale=a.old;stale.feature.halo[0].revision++;
    check("wrong old canonical dependency rejected",classifyPreparedMount(stale,p,2)==M::Rejected);
    stale=a.old;stale.surface.x+=2000;
    check("wrong authored surface point rejected",classifyPreparedMount(stale,p,2)==M::Rejected);
    stale=a.old;stale.origin.revision++;
    check("wrong origin rejected",classifyPreparedMount(stale,p,2)==M::Rejected);
    check("wrong preparation job rejected",classifyPreparedMount(a.old,p,3)==M::Rejected);
    auto saved=p.invalidated;p.invalidated.clear();
    check("missing real invalidation rejected",classifyPreparedMount(a.old,p,2)==M::Rejected);
    p.invalidated=std::move(saved);
    Fixture split;
    check("independent canonical split fixture",split.init());if(!split.old.base)return 1;
    auto distant=split.remove(5,60);
    check("changed full run despite retained mount is unsupported by CP86 policy",distant.content&&classifyPreparedMount(split.old,*distant.content,2)==M::ChangedRunUnsupported&&!reviewDetachLayout(d(),split.old,*distant.content,2));
    Fixture endpoint;
    check("independent canonical endpoint fixture",endpoint.init());if(!endpoint.old.base)return 1;
    auto half=endpoint.remove(64,60);
    check("one seam cell removal is ambiguous and never detaches",half.content&&classifyPreparedMount(endpoint.old,*half.content,2)==M::ChangedRunUnsupported&&!reviewDetachLayout(d(),endpoint.old,*half.content,2));
    Fixture lost;
    check("independent canonical anchor-loss fixture",lost.init());if(!lost.old.base)return 1;
    auto removal=lost.remove(63,60,true);
    check("actual mount cells removed in prepared successor",removal.content&&
          removal.content->prepared.preview()->chunks().at({-1,0})->at(63,60)==0&&
          removal.content->prepared.preview()->chunks().at({-1,0})->at(64,60)==0);
    if(!removal.content)return 1;
    auto loss=classifyPreparedMount(lost.old,*removal.content,2);
    check("canonical hole leaves authored mount unsupported",loss==M::MountUnsupported);
    auto layout=reviewDetachLayout(d(),lost.old,*removal.content,2);
    check("pure detach layout keeps exact two bodies and lower hinge",layout&&layout->removedAnchor==Key{9,10}&&
          layout->removedUpper==Key{9,13}&&layout->rod==Key{9,11}&&layout->payload==Key{9,12}&&layout->lower==Key{9,14});
    auto wrongMount=d();wrongMount.anchor.x+=10;
    check("loss of another mount cannot propose this descriptor",!reviewDetachLayout(wrongMount,lost.old,*removal.content,2));
    wrongMount=d();wrongMount.anchor.z-=20;
    check("unreviewed standoff cannot propose detach",!reviewDetachLayout(wrongMount,lost.old,*removal.content,2));
    check("old witness cannot be used with unrelated prepared base",classifyPreparedMount(a.old,*removal.content,2)==M::Rejected);
    check("no field publication while review result pending",lost.store->read()==lost.old.base);
    check("actual field-only CAS commit of canonical hole",lost.store->commit(removal.content->prepared,2)==f::PublishError::None);
    f::Run ignored;
    check("committed new root refuses old exact feature",!jprep::resolveExact(*lost.store->read(),lost.old.feature,ignored));
    check("duplicate field commit rejected",lost.store->commit(removal.content->prepared,2)==f::PublishError::AlreadyCommitted);
    std::cout<<"HYBRID_ANCHOR_LOSS_RESULT "<<total-fail<<"/"<<total<<(fail?" FAIL":" PASS")<<"\n";return fail?1:0;
}
