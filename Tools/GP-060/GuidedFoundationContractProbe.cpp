#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Persistence/F5Journal.h"
#include "Traversal/BoundFieldTraversal.h"
#include <iostream>
namespace G=pwg::gp060;namespace F=pwg::field;namespace Q=F::a2::f5;namespace W=F::a2::j3wire;
namespace P=F::a2::j1prep;namespace J=pwg::j1;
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
int main(){
 // The old fixed fixture config is the host/client input; only the
 // terrain source chooses a generator identity and bounded cell set.
 F::Config baseline{601,1,0x4a314632,3367,1,10,1,128};
 auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto normal=F::a2::scaledfixture::SelectFixture(baseline,128);
 if(!registry||!normal)return 1;
 auto host=G::prepareGuidedTerrainSource(baseline,registry,*normal,1,1);
 auto client=G::prepareGuidedTerrainSource(baseline,registry,*normal,1,1);
 if(!host||!client||host->window.fingerprint!=0xbad74e9eb43756efULL||
    host->terrain.contourRuns!=341||host->active.owners()!=client->active.owners()||
    host->window.fingerprint!=client->window.fingerprint||host->active.maxRuns()!=normal->maxRuns())return 2;
 const auto* active=&host->active;
 W::Identity id{host->config,registry,1,1,{{0,0},1,2},*active,true};
 if(!id.valid())return 3;
 auto field=F::FieldStore::create(host->config,registry,host->terrain.cells,active->fieldLimits());
 auto fresh=F::FieldStore::create(client->config,registry,client->terrain.cells,client->active.fieldLimits());
 if(!field||!fresh||W::rootHash(*field->read())!=W::rootHash(*fresh->read()))return 4;
 constexpr size_t memory=32*1024*1024;
 auto p=P::prepareInitial(*field,field->read(),1,id.origin,1,memory,*active);
 if(!p.content)return 5;
 auto b=witness(*p.content,id);auto bytes=Q::encode(b,id);
 if(!bytes||field->commit(p.content->prepared,1)!=F::PublishError::None)return 6;
 namespace T=pwg::traversal;
 const auto resolveGrip=[&](const J::BoundLease& lease){
   T::View v{{id.config.world,id.domainEpoch,256,2},lease->finalRoot->tick(),1,lease->id.content.job,true};
   const auto frame=T::BoundFieldTraversal::build(v,lease,lease,v.tick,
      {{1.,-1279.},{1279.,1279.}},[](const F::Material& m){return m.solid?uint64_t(m.traversal):0;});
   std::vector<std::pair<int,int>> below;
   if(!frame)return below;
   const auto& manifest=lease->source->owners;
   for(const auto& owner:manifest){
     if(owner.key!=F::Key{0,-1})continue;
     const auto terrain=lease->finalRoot->derived(owner.key);if(!terrain)continue;
     for(const auto& run:terrain->runs){
       if(run.direction!=2)continue;
       for(uint64_t u:{uint64_t(0),T::ParameterOne}){
         const T::TerrainTargetDescriptor ref{lease->id,{id.fieldEpoch,owner.key,owner.halo,run.a,run.direction,id.origin.revision},run,u};
         for(int side:{-1,1})if(frame->convexGripCorner(ref,side)==T::LedgeStatus::Ready){
           const auto ev=frame->resolve(ref);
           if(ev.anchor.z< -200.)below.push_back({int(ev.anchor.x),int(ev.anchor.z)});
         }
       }
     }
   }
   std::sort(below.begin(),below.end()); below.erase(std::unique(below.begin(),below.end()),below.end());
   return below;
 };
 const auto originalGripCorners=resolveGrip(b);
 if(originalGripCorners.empty())return 16;
 auto root=field->read();
 const auto maybe=F::address(-40,0,host->config.side);
 if(!maybe)return 7;
 const auto a=*maybe;
 const auto chunk=root->chunks().at(a.chunk);
 if(!chunk->at(a.x,a.z))return 8;
 auto p2=P::prepareRemoval(*field,root,1,1,{{a,chunk->stamp(),chunk->at(a.x,a.z)}},id.origin,2,memory,*active);
 if(!p2.content)return 9;
 auto b2=witness(*p2.content,id);
 if(!b2)return 15;
 // Fixture-only owner metadata; normal live tool admission remains
 // solely in the existing authenticated gameplay runtime.
 struct Tool {uint32_t id,revision,rangeMm,radiusMm,cooldownTicks,maxCells,cost;};
 struct Target {F::Address cell;uint16_t offsetXmm,offsetZmm;};
 struct Intent {Target target;Tool tool;};
 const Intent intent{{a,50,50},{1,1,1000,49,1,1,1}};
 const Q::RequestMetadata meta{{{1,pwg::gp050::ExactIdentity("gp060-probe-peer"),1,pwg::gp050::ExactIdentity("gp060-probe-session"),1},1},
     b2->id.content.request,pwg::gp050::canonicalPayload(intent),1,1};
 const auto priorRecord=W::hash(*bytes);
 auto delta=Q::encode(b2,id,meta,priorRecord);
 const auto commit=field->commit(p2.content->prepared,2);
 if(!delta||commit!=F::PublishError::None){
    std::cout<<"product_initial_encoded=1 candidate_delta_encoded="<<bool(delta)<<" live_field_commit="<<int(commit)<<" prepare_runs="<<p2.content->runs<<'\n';
    return 10;
 }
 auto initial=Q::decode(*bytes,id,fresh->read());if(!initial)return 11;
 if(resolveGrip(initial->bound)!=originalGripCorners)return 17;
 auto restored=Q::decode(*delta,id,initial->bound->finalRoot,priorRecord);
 if(!restored||W::rootHash(*restored->bound->finalRoot)!=W::rootHash(*field->read()))return 12;
 if(restored->bound->finalRoot->chunks().at(a.chunk)->at(a.x,a.z)!=0||
    initial->bound->finalRoot->chunks().at(a.chunk)->at(a.x,a.z)==0)return 13;
 auto wrong=id;wrong.config.seed=847;
 auto damaged=*delta;damaged.back()^=1;
 if(Q::decode(*delta,wrong,initial->bound->finalRoot,priorRecord)||Q::decode(damaged,id,initial->bound->finalRoot,priorRecord))return 14;
 std::cout<<"field="<<std::hex<<host->window.fingerprint<<std::dec<<" tx="<<restored->bound->finalRoot->transaction()
    <<" compared_geom_grip_corners="<<originalGripCorners.size()<<" initial_bytes="<<bytes->size()<<" delta_bytes="<<delta->size()<<" root_match=1 preserved_delta=1 wrong_seed_rejected=1 corrupt_delta_rejected=1\n";
 return 0;
}
