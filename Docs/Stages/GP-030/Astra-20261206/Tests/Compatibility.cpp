#include "WorldField/J3ReplicaOwnerA.h"
#include <iostream>
#include <cstdlib>
#include <fstream>
using namespace pwg::field;
namespace J=pwg::j1;namespace A=pwg::field::a2;namespace W=A::j3wire;namespace P=A::j1prep;
using Codec=A::J3FieldCodec;using R=A::J1RenderOwner;
static int checks=0;
#define CHECK(x) do { ++checks; if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} } while(false)
// Independent authority-side field oracle: actual portable FieldStore,
// canonical J1 preparation and digest, no forged D-owned coordinator permit.
static J::BoundLease authority(FieldStore& store,const W::Identity& id,uint64_t request,uint64_t tick,
                               uint64_t job,uint16_t from,uint16_t count){
    auto old=store.read();std::map<MaterialId,uint64_t> sink;std::vector<Edit> edits;
    if(request){
        std::vector<P::Removal> cells;
        for(auto key:P::Owners){
            const auto& c=*old->chunks().at(key);
            for(uint16_t z=64;z<68;++z)for(uint16_t x=from;x<uint32_t(from)+count;++x)
                cells.push_back({{key,x,z},c.stamp(),c.at(x,z)});
        }
        P::RemovalPlan plan;
        CHECK(P::removalPlan(*old,id.fieldEpoch,cells,plan)==P::Error::None);
        edits=std::move(plan.edits);sink=std::move(plan.sink);
    }
    auto tx=old->transaction()+1;
    auto p=store.prepare(old,tx,tick,edits,request?std::vector<Key>{}:std::vector<Key>(P::Owners.begin(),P::Owners.end()));
    auto collected=P::collect(std::move(p),old,id.fieldEpoch,id.origin,job,std::move(sink),32*1024*1024);
    CHECK(collected.content);
    auto& c=*collected.content;auto v=std::make_shared<J::ContentView>();
    v->id.request={id.config.world,id.fieldEpoch,id.domainEpoch,request};
    v->id.baseTx=old->transaction();v->id.nextTx=tx;v->id.job=job;v->id.geometryRevision=tx;v->id.origin=id.origin;
    v->base=old;v->unboundPreview=c.prepared.preview();
    v->render=std::move(c.render);v->geometry=std::move(c.geometry);
    v->totalCells=c.cells;v->totalRuns=c.runs;v->chargedBytes=c.chargedBytes;
    for(auto key:P::Owners){auto d=v->unboundPreview->derived(key);v->owners.push_back({key,d->owner,d->dependencies});}
    for(const auto& item:c.sink)v->sink.push_back({item.first,item.second});
    for(const auto& f:c.invalidated)v->invalidated.push_back({f.owner.epoch,f.owner.key,f.halo,f.descriptor.a,f.descriptor.direction,id.origin.revision});
    std::sort(v->invalidated.begin(),v->invalidated.end(),P::featureLess);
    v->id.digest=P::canonicalDigest(*v);
    CHECK(store.commit(c.prepared,tick)==PublishError::None);
    return std::make_shared<J::BoundView>(J::BoundView{{v->id,tick-1,tick,int64_t(100+tick)},v,store.read()});
}
struct Batch final:R::Batch{};
struct Backend final:R::Backend{
    int built=0,presented=0,retired=0;bool fail=false;
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    R::Build buildHidden(const J::ContentLease&)override{++built;return {J::Code::Ok,std::make_unique<Batch>()};}
    J::Code pollUpload(R::Batch&)override{return fail?J::Code::Invalid:J::Code::Ok;}
    J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& frame)override{++presented;frame=1;return J::Code::Ok;}
    J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
    J::Code beginRetire(R::Batch&)override{++retired;return J::Code::Ok;}
    J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
int main(){
    W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.seed=8;
    id.config.cellCmNumerator=10;id.fieldEpoch=1;id.domainEpoch=9;id.origin={{0,0},1,2};
    id.registry=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    auto chunks=P::fixture(id.config,*id.registry,1,64,4,7,42);
    Limits lim;lim.chunks=12;lim.editedChunks=2;lim.totalRuns=128;
    auto server=FieldStore::create(id.config,id.registry,std::move(chunks),lim);CHECK(server);
    auto b1=authority(*server,id,0,1,1,0,0);
    auto b2=authority(*server,id,1,11,3,8,2);
    auto b3=authority(*server,id,2,21,5,12,2);
    auto snap=Codec::encode(b1,W::Kind::Snapshot);auto delta=Codec::encode(b2,W::Kind::Delta);
    auto snap2=Codec::encode(b2,W::Kind::Snapshot);auto snap3=Codec::encode(b3,W::Kind::Snapshot);
    auto delta3=Codec::encode(b3,W::Kind::Delta);
    CHECK(snap&&delta&&snap2&&snap3&&delta3);
    std::ofstream file(OUTPUT_BYTES,std::ios::binary);
    for(auto packet:{&*snap,&*delta,&*snap2,&*snap3,&*delta3})
        file.write(reinterpret_cast<const char*>(packet->data()),static_cast<std::streamsize>(packet->size()));
    file.close();

    CHECK(!Codec::encode(b1,W::Kind::Delta));
    CHECK(snap->size()<W::MaxMessage&&delta->size()<snap->size()&&snap3->size()<W::MaxMessage);
    auto first=Codec::decode(*snap,id,{},true);CHECK(first.status==W::Status::Ok&&first.value);
    const auto root1=first.value->bound()->finalRoot;
    CHECK(root1!=b1->finalRoot&&root1->tick()==1&&root1->transaction()==1);
    CHECK(first.value->bound()->id==b1->id&&first.value->bound()->source->unboundPreview!=root1);
    CHECK(first.value->bound()->source->base->transaction()==0&&!first.value->expectedLocal());
    CHECK(Codec::decode(*snap,id,{},false).status==W::Status::NeedSnapshot);
    auto second=Codec::decode(*delta,id,root1,false);
    CHECK(second.status==W::Status::Ok&&second.value&&second.value->expectedLocal()==root1);
    const auto root2=second.value->bound()->finalRoot;
    CHECK(second.value->bound()->source->base==root1&&second.value->bound()->id==b2->id);
    CHECK(root2->tick()==11&&second.value->bound()->source->unboundPreview->tick()==2);
    CHECK(second.value->bound()->source->sink.size()==2&&second.value->bound()->source->sink[0].removed==8&&second.value->bound()->source->sink[1].removed==8);
    CHECK(!second.value->bound()->source->invalidated.empty());
    CHECK(root1->chunks().at({-1,0})->at(8,64)==7&&root2->chunks().at({-1,0})->at(8,64)==0);
    CHECK(root2->derived({0,0})->dependencies==second.value->bound()->source->owners[1].halo);
    CHECK(Codec::decode(*delta,id,{},true).status==W::Status::NeedSnapshot);
    CHECK(Codec::decode(*delta3,id,root1,true).status==W::Status::NeedSnapshot);
    CHECK(Codec::decode(*delta,id,root2,true).status==W::Status::Stale);
    auto late=Codec::decode(*snap3,id,{},true);CHECK(late.status==W::Status::Ok&&late.value);
    CHECK(late.value->bound()->source->base->transaction()==2&&late.value->bound()->source->base->tick()==11);
    CHECK(late.value->bound()->id==b3->id&&late.value->bound()->finalRoot->tick()==21);
    CHECK(W::rootHash(*late.value->bound()->source->base)==W::rootHash(*root2));
    auto resync=Codec::decode(*snap3,id,root1,true);CHECK(resync.status==W::Status::Ok&&resync.value);
    CHECK(resync.value->expectedLocal()==root1&&resync.value->bound()->source->base!=root1);
    auto consecutiveSnap=Codec::decode(*snap2,id,root1,true);
    CHECK(consecutiveSnap.status==W::Status::Ok&&consecutiveSnap.value->bound()->source->base==root1);
    CHECK(Codec::decode(*snap3,id,root1,false).status==W::Status::NeedSnapshot);
    auto wrong=id;wrong.domainEpoch++;CHECK(Codec::decode(*snap,wrong,{},true).status==W::Status::Invalid);
    wrong=id;wrong.fieldEpoch++;CHECK(Codec::decode(*snap,wrong,{},true).status==W::Status::Invalid);
    wrong=id;wrong.origin.revision++;CHECK(Codec::decode(*snap,wrong,{},true).status==W::Status::Invalid);
    wrong=id;wrong.config.seed++;CHECK(Codec::decode(*snap,wrong,{},true).status==W::Status::Invalid);
    wrong=id;wrong.registry=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,999,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    CHECK(Codec::decode(*snap,wrong,{},true).status==W::Status::Invalid);
    auto bad=*delta;bad[4]=2;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Version);
    bad=*delta;bad[7]=1;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;bad[100]^=1;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;bad[196]^=1;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Conflict);
    bad=*delta;bad[228]=255;bad[229]=255;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;bad[232]=2;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;bad[235]=255;bad[236]=255;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;std::copy_n(bad.begin()+232,5,bad.begin()+237);CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;bad[bad.size()-1]^=1;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;bad[312]^=1;CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid); // owner/halo metadata
    bad=*delta;bad.push_back(0);CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    bad=*delta;bad.pop_back();CHECK(Codec::decode(bad,id,root1,false).status==W::Status::Invalid);
    CHECK(Codec::decode(std::span<const uint8_t>(snap->data(),200),id,{},true).status==W::Status::Invalid);
    bad=*snap;bad[228]=11;CHECK(Codec::decode(bad,id,{},true).status==W::Status::Invalid);
    bad=*snap;bad[229]^=1;CHECK(Codec::decode(bad,id,{},true).status==W::Status::Invalid);
    bad=*snap;bad[263]=255;bad[264]=255;CHECK(Codec::decode(bad,id,{},true).status==W::Status::Invalid);
    bad.assign(W::MaxMessage+1,0);CHECK(Codec::decode(bad,id,{},true).status==W::Status::Backpressure);
    // Actual independently reconstructed late-join candidate, no fake permit.
    auto replica=A::J3ReplicaOwner::create(late.value,true);CHECK(replica&&replica->healthy());
    CHECK(!replica->committedRoot()&&!replica->activeBound()&&!replica->duplicate(*snap3));
    CHECK(replica->stage(late.value)==J::Code::Ok&&replica->stagedBound()==late.value->bound());
    CHECK(replica->expectedLocal()==late.value->bound()->source->base&&!replica->committedRoot());
    CHECK(replica->stage(late.value)==J::Code::Pending&&replica->stage(first.value)==J::Code::Busy);
    CHECK(replica->inspect(*snap3)==J::Code::Pending);
    bad=*snap3;bad.back()^=1;CHECK(replica->inspect(bad)==J::Code::Conflict);
    CHECK(replica->inspect(*snap)==J::Code::Busy);
    CHECK(replica->inspect(std::span<const uint8_t>(snap3->data(),200))==J::Code::Invalid);
    auto backend=std::make_unique<Backend>();auto* observed=backend.get();R render(std::move(backend));
    CHECK(render.stage(late.value->bound()->source).code==J::Code::Stale);
    CHECK(render.stageReplica(late.value,root1).code==J::Code::Stale);
    auto rt=render.stageReplica(late.value,replica->expectedLocal());CHECK(rt.code==J::Code::Ok&&rt.token);
    CHECK(render.pollReady(*rt.token)==J::Code::Ok&&observed->built==1&&observed->presented==0);
    CHECK(render.observeCommitted().code==J::Code::NotReady);
    render.discard(*rt.token);replica->discard();
    CHECK(render.pollRetirement()==J::Code::Ok&&observed->retired==1&&observed->presented==0);
    CHECK(!replica->stagedBound()&&!replica->committedRoot());
    for(int i=0;i<16;++i){CHECK(replica->stage(late.value)==J::Code::Ok);replica->discard();}
    CHECK(replica->stage(late.value)==J::Code::Ok);
    rt=render.stageReplica(late.value,replica->expectedLocal());CHECK(rt.token);
    observed->fail=true;CHECK(render.pollReady(*rt.token)==J::Code::Invalid);
    replica->discard();CHECK(render.pollRetirement()==J::Code::Ok&&!replica->committedRoot());
    A::Budget budget;budget.rootBytes=A::rootCharge(*late.value->bound()->source->base);
    auto constrained=A::J3ReplicaOwner::create(late.value,true,budget);CHECK(constrained);
    CHECK(constrained->stage(late.value)==J::Code::Backpressure&&!constrained->committedRoot());
    CHECK(!A::J3ReplicaOwner::create(second.value,true));
    std::cout<<"J3_FIELD_WIRE_BYTES snapshot="<<snap->size()<<" delta="<<delta->size()<<" resync="<<snap3->size()<<"\n";
    std::cout<<"PASS "<<checks<<" J3 A wire and replica preparation checks; D5 permit/CAS and actual transport require combined tests\n";
}
