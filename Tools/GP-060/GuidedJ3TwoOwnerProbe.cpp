#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Visual/D1DecorationSupport.h"
#include "WorldField/Visual/PreparedStyleA.h"
#include "WorldField/J3FieldWireA.h"
#include <iostream>
namespace G=pwg::gp060;namespace F=pwg::field;using C=F::a2::J3FieldCodec;namespace W=F::a2::j3wire;
namespace P=F::a2::j1prep;namespace D=F::visual::d1;namespace S=F::visual::showcase;namespace J=pwg::j1;
// Test adapter around real authority preparation and the existing J3 codec.
// No gameplay publication, networking, authentication, or alternate owner.
J::BoundLease witness(const P::Content& p,const W::Identity& id){
    auto v=std::make_shared<J::ContentView>();
    const auto root=p.prepared.preview();
    const auto tx=root->transaction();
    v->id={{id.config.world,id.fieldEpoch,id.domainEpoch,tx-1},p.base->transaction(),tx,tx,tx,id.origin,{}};
    v->base=p.base;v->unboundPreview=root;v->geometry=p.geometry;v->render=p.render;
    v->totalCells=p.cells;v->totalRuns=p.runs;v->chargedBytes=p.chargedBytes;
    for(const auto k:id.active.owners()){
        const auto c=root->derived(k);if(!c)return {};v->owners.push_back({k,c->owner,c->dependencies});
    }
    for(const auto& [id,count]:p.sink)v->sink.push_back({id,count});
    for(const auto& x:p.invalidated)v->invalidated.push_back({x.owner.epoch,x.owner.key,x.halo,x.descriptor.a,x.descriptor.direction,id.origin.revision});
    std::sort(v->invalidated.begin(),v->invalidated.end(),P::featureLess);
    v->id.digest=P::canonicalDigest(*v);
    return std::make_shared<const J::BoundView>(J::BoundView{{v->id,root->tick()-1,root->tick(),int64_t(root->tick())},v,root});
}
bool equal(const S::Anchor& a,const S::Anchor& b){
 return a.kind==b.kind&&a.cell.chunk==b.cell.chunk&&a.cell.x==b.cell.x&&a.cell.z==b.cell.z&&
   a.x==b.x&&a.z==b.z&&a.width==b.width&&a.height==b.height&&a.salt==b.salt;
}
int main(){
 F::Config cfg{601,2,G::GuidedWorldHash,3367,1,10,1,128};
 auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto normal=F::a2::ActiveSet::create(cfg,{{-1,0},{0,-1},{0,0}},512);
 if(!normal)return 1;
 auto source=G::prepareGuidedTerrainSource(cfg,registry,*normal,1,1,nullptr,false,true);
 if(!source||source->window.fingerprint!=0xbad74e9eb43756efULL||source->terrain.contourRuns!=2512)return 2;
 const auto* active=&source->active;
 W::Identity id{source->config,registry,1,1,{{0,0},1,3},*active,false};
 if(!id.valid())return 3;
 auto field=F::FieldStore::create(source->config,registry,source->terrain.cells,active->fieldLimits());
 if(!field)return 4;
 constexpr size_t memory=32*1024*1024;
 auto p=P::prepareInitial(*field,field->read(),1,id.origin,1,memory,*active);
 if(!p.content)return 5;
 auto b=witness(*p.content,id);auto bytes=C::encode(b,W::Kind::Snapshot,*active);
 if(!bytes||field->commit(p.content->prepared,1)!=F::PublishError::None)return 6;
 auto root=field->read();
 const auto initial=C::decode(*bytes,id,{},true);
 if(initial.status!=W::Status::Ok||!initial.value)return 7;
 const auto independent=initial.value->bound()->finalRoot;
 if(independent==root||W::rootHash(*independent)!=W::rootHash(*root))return 8;
 auto clientDecor=D::BaselineDecorations::capture(*independent,true);
 auto initialDecor=clientDecor?clientDecor->project(*independent):std::nullopt;
 if(!initialDecor||initialDecor->size()!=111)return 9;
 std::vector<P::Removal> cut;
 const auto append=[&](const F::Address& at){
    if(!active->owns(at.chunk))return false;
    const auto it=root->chunks().find(at.chunk);
    if(it==root->chunks().end()||it->second->at(at.x,at.z)!=7)return false;
    cut.push_back({at,it->second->stamp(),7});return true;
 };
 for(int row=1;row>=0;--row)for(int col=-4;col<=4;++col){
    const auto at=F::a2::addressFromLocalCm(source->config,id.origin,-105.+col*10.,40.-(row+.5)*10.);
    if(!at||!append(*at))return 10;
 }
 const auto hanging=std::find_if(initialDecor->begin(),initialDecor->end(),[](const auto& a){
    return a.kind==S::Kind::Root&&a.x==-2395.&&a.z==-1420.;
 });
 if(hanging==initialDecor->end()||!append(hanging->cell)||hanging->cell.chunk==cut.front().address.chunk)return 11;
 std::sort(cut.begin(),cut.end(),[](const auto& a,const auto& b){return P::addressLess(a.address,b.address);});
 auto p2=P::prepareRemoval(*field,root,1,1,cut,id.origin,2,memory,*active);
 if(!p2.content){std::cout<<"prepare error="<<int(p2.error)<<"\n";return 12;}
 auto b2=witness(*p2.content,id); const auto delta=C::encode(b2,W::Kind::Delta,*active);
 if(!delta||field->commit(p2.content->prepared,2)!=F::PublishError::None)return 13;
 const auto projection=C::projectDelta(*delta,*active);
 if(!projection||projection->size()>=delta->size())return 14;
 const auto full=C::decode(*delta,id,independent,false);
 const auto compact=C::decode(*projection,id,independent,false,true);
 if(full.status!=W::Status::Ok||compact.status!=W::Status::Ok||!full.value||!compact.value)return 15;
 const auto client=compact.value->bound()->finalRoot;
 if(W::rootHash(*client)!=W::rootHash(*field->read())||
    W::rootHash(*client)!=W::rootHash(*full.value->bound()->finalRoot)||
    compact.value->bound()->source->invalidated!=full.value->bound()->source->invalidated||
    compact.value->packetHash()!=full.value->packetHash())return 16;
 auto wrong=*projection;wrong.back()^=1;
 if(C::decode(wrong,id,independent,false,true).status==W::Status::Ok||
    C::decode(*projection,id,{},false,true).status!=W::Status::NeedSnapshot||
    C::decode(*bytes,id,client,true).status!=W::Status::Stale||
    C::decode(*projection,id,client,false,true).status!=W::Status::Stale)return 17;
 const auto repl=clientDecor->project(*client);
 auto hostDecor=D::BaselineDecorations::capture(*root,true);
 const auto master=hostDecor?hostDecor->project(*field->read()):std::nullopt;
 if(!repl||!master||repl->size()!=101||repl->size()!=master->size()||
    !std::equal(repl->begin(),repl->end(),master->begin(),equal))return 18;
 const auto oldB=D::DecorationBatches::partition(*initialDecor),newB=D::DecorationBatches::partition(*repl);
 if(!oldB||!newB||newB->dirtyAgainst(&*oldB)!=3)return 19;
 std::cout<<"field=3367 independent_client=1 distinct_chunks=2 tx=2 exact_host_client_root=1 exact_decor_match=1 remaining_anchors="
          <<repl->size()<<" dirty_grass_and_roots=1 snapshot_bytes="<<bytes->size()<<" delta_bytes="<<delta->size()
          <<" projected_delta_bytes="<<projection->size()<<" stale_rejected=1 corrupt_rejected=1 missing_base_needs_snapshot=1\n";
 return 0;
}
