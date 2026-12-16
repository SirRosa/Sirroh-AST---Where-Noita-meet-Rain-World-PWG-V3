#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Visual/D1DecorationSupport.h"
#include "WorldField/Persistence/F5Journal.h"
#include <iostream>
namespace G=pwg::gp060;namespace F=pwg::field;namespace Q=F::a2::f5;namespace W=F::a2::j3wire;
namespace P=F::a2::j1prep;namespace D=F::visual::d1;namespace S=F::visual::showcase;namespace J=pwg::j1;
// Portable test adapter around the existing preparation and canonical F5
// envelope. This does not submit a native operation or grant admission.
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
 auto source=G::prepareGuidedTerrainSource(cfg,registry,*normal,1,1,nullptr,false,true,true);
 if(!source||source->window.fingerprint!=0x345976f846c66809ULL||source->terrain.contourRuns!=2529)return 2;
 const auto* active=&source->active;
 const auto* data=&source->terrain;
 cfg=source->config;
 W::Identity id{cfg,registry,1,1,{{0,0},1,3},*active,false};
 if(!id.valid()){std::cout<<"existing F5 identity refuses 12-owner generated developer field; no bypass\n";return 3;}
 auto field=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());
 auto fresh=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());
 if(!field||!fresh)return 4;
 constexpr size_t memory=32*1024*1024;
 auto p=P::prepareInitial(*field,field->read(),1,id.origin,1,memory,*active);
 if(!p.content)return 5;
 auto b=witness(*p.content,id);auto bytes=Q::encode(b,id);
 if(!bytes||field->commit(p.content->prepared,1)!=F::PublishError::None)return 6;
 auto root=field->read();auto model=D::BaselineDecorations::capture(*root,true);
 auto before=model?model->project(*root):std::nullopt;if(!before)return 7;
 const auto gone=std::find_if(before->begin(),before->end(),[](const auto& a){return a.kind==S::Kind::Root;});
 if(gone==before->end())return 8;const auto a=gone->cell;
 const auto chunk=root->chunks().at(a.chunk);
 auto p2=P::prepareRemoval(*field,root,1,1,{{a,chunk->stamp(),chunk->at(a.x,a.z)}},id.origin,2,memory,*active);
 if(!p2.content)return 9;
 auto b2=witness(*p2.content,id);auto delta=Q::encode(b2,id);
 if(!delta||field->commit(p2.content->prepared,2)!=F::PublishError::None)return 10;
 auto initial=Q::decode(*bytes,id,fresh->read());if(!initial)return 11;
 auto restored=Q::decode(*delta,id,initial->bound->finalRoot);
 if(!restored||W::rootHash(*restored->bound->finalRoot)!=W::rootHash(*field->read()))return 12;
 const auto here=model->project(*field->read());
 const auto freshDecor=D::BaselineDecorations::capture(*initial->bound->finalRoot,true);
 const auto there=freshDecor?freshDecor->project(*restored->bound->finalRoot):std::nullopt;
 if(!here||!there||here->size()>=before->size()||here->size()!=there->size()||
    !std::equal(here->begin(),here->end(),there->begin(),equal)||
    std::any_of(there->begin(),there->end(),[&](const auto& x){return equal(x,*gone);}))return 13;
 auto wrong=id;wrong.config.seed=847;
 auto damaged=*delta;damaged.back()^=1;
 if(Q::decode(*delta,wrong,initial->bound->finalRoot)||Q::decode(damaged,id,initial->bound->finalRoot))return 14;
 std::cout<<"field="<<std::hex<<source->window.fingerprint<<std::dec<<" tx="<<restored->bound->finalRoot->transaction()
    <<" initial_bytes="<<bytes->size()<<" delta_bytes="<<delta->size()<<" root_match=1 decor_match=1 removed_root=1 wrong_seed_rejected=1 corrupt_delta_rejected=1\n";
 return 0;
}
