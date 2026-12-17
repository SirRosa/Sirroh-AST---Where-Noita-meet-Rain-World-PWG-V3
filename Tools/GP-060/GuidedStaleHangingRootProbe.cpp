#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Visual/D1DecorationSupport.h"
#include "WorldField/Visual/PreparedStyleA.h"
#include "WorldField/Persistence/F5Journal.h"
#include <iostream>
namespace G=pwg::gp060;namespace F=pwg::field;namespace W=F::a2::j3wire;
namespace P=F::a2::j1prep;namespace D=F::visual::d1;namespace S=F::visual::showcase;
// Exercise the real FieldStore and decoration projection without Unreal or player saves.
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
 auto field=F::FieldStore::create(source->config,registry,source->terrain.cells,active->fieldLimits());
 if(!field)return 3;
 constexpr size_t memory=32*1024*1024;
 auto p=P::prepareInitial(*field,field->read(),1,id.origin,1,memory,*active);
 if(!p.content||field->commit(p.content->prepared,1)!=F::PublishError::None)return 4;
 auto old=field->read();auto model=D::BaselineDecorations::capture(*old,true);
 auto initial=model?model->project(*old):std::nullopt;
 if(!initial||initial->size()!=111)return 5;
 const auto a=std::find_if(initial->begin(),initial->end(),[&](const auto& a){
    return a.kind==S::Kind::Root&&active->owns(a.cell.chunk)&&
      std::count_if(initial->begin(),initial->end(),[&](const auto& b){
          return a.cell.chunk==b.cell.chunk&&a.cell.x==b.cell.x&&a.cell.z==b.cell.z;
      })==1;
 });
 if(a==initial->end())return 6;
 auto chunk=old->chunks().find(a->cell.chunk);
 if(chunk==old->chunks().end()||chunk->second->at(a->cell.x,a->cell.z)!=7)return 7;
 std::vector<P::Removal> cut{{a->cell,chunk->second->stamp(),7}};
 auto winner=P::prepareRemoval(*field,old,1,1,cut,id.origin,2,memory,*active);
 const auto other=std::find_if(initial->begin(),initial->end(),[&](const auto& b){
    return b.kind==S::Kind::Grass&&active->owns(b.cell.chunk)&&!equal(*a,b);
 });
 if(other==initial->end())return 13;
 const auto alt=old->chunks().find(other->cell.chunk);
 if(alt==old->chunks().end()||alt->second->at(other->cell.x,other->cell.z)!=7)return 14;
 const std::vector<P::Removal> laterCut{{other->cell,alt->second->stamp(),7}};
 // Prepare both before publishing either. If this different stale branch
 // replaced the committed terrain, the hanging root's support would return.
 auto delayed=P::prepareRemoval(*field,old,1,1,laterCut,id.origin,2,memory,*active);
 if(!delayed.content||!winner.content||W::rootHash(*delayed.content->prepared.preview())==
    W::rootHash(*winner.content->prepared.preview()))return 15;
 if(!winner.content||!delayed.content||field->commit(winner.content->prepared,2)!=F::PublishError::None)return 8;
 const auto current=field->read();const auto liveHash=W::rootHash(*current);
 if(field->commit(delayed.content->prepared,2)==F::PublishError::None||
    W::rootHash(*field->read())!=liveHash||field->read()->transaction()!=2)return 9;
 auto remaining=model->project(*field->read());
 if(!remaining||remaining->size()+1!=initial->size()||
    std::any_of(remaining->begin(),remaining->end(),[&](const auto& b){return equal(*a,b);}))return 10;
 auto expected=*initial;expected.erase(expected.begin()+std::distance(initial->begin(),a));
 if(!std::equal(expected.begin(),expected.end(),remaining->begin(),equal))return 11;
 auto from=D::DecorationBatches::partition(*initial),to=D::DecorationBatches::partition(*remaining);
 if(!from||!to||to->dirtyAgainst(&*from)!=2)return 12;
 std::cout<<"distinct_stale_transaction_rejected=1 retained_tx=2 removed_hanging_root=1 unchanged_other_anchors="<<remaining->size()
          <<" dirty_root_only=1 anchor_x="<<a->x<<" anchor_z="<<a->z<<"\n";
 return 0;
}
