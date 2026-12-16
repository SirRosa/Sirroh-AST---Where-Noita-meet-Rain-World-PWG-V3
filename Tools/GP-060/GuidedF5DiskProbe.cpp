#include "WorldField/Plan/G6GuidedWindow.h"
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
int main(int argc,char** argv){
 if(argc!=4)return 20;
 const std::string kind=argv[3];
 const bool product=kind=="product";if(!product&&kind!="legacy")return 20;
 const std::string mode=argv[1],tag=argv[2];
 if((mode!="write"&&mode!="read")||tag.empty()||tag.size()>40||
    tag.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")!=std::string::npos)return 21;
 const auto parent=Q::fs::path(L"D:/PWG/Saved").lexically_normal();
 const auto saved=parent/("GP060-F5-Disk-"+tag);
 const auto physical=[](const Q::fs::path& path){
    if(!path.is_absolute()||path.lexically_normal()!=path||GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)return false;
    const auto flags=GetFileAttributesW(path.c_str());
    if(flags==INVALID_FILE_ATTRIBUTES){auto e=GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
    return !(flags&FILE_ATTRIBUTE_REPARSE_POINT);
 };
 if(!Q::P::SafePhysical(saved,physical))return 22;
 F::Config cfg{601,2,G::GuidedWorldHash,11,1,10,1,128};
 auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto biome=G::BiomeConfig::create({1,11,12,100,{7}},{2,21,22,400,{42}},1,180,90,540,0,true);
 auto active=F::a2::ActiveSet::create(cfg,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
 auto shape=G::buildGuidedWindow128(cfg,*registry,*biome,1,1);if(!shape)return 1;
 int lift=0,reason=0;
 auto data=G::admitGuided128(cfg,registry,*shape,*active,1,1,lift,&reason);if(!data)return 2;
 W::Identity id{cfg,registry,1,1,{{0,0},1,2},*active,product};
 if(!id.valid())return 3;
 auto field=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());
 auto fresh=F::FieldStore::create(cfg,registry,data->cells,active->fieldLimits());
 if(!field||!fresh)return 4;
 constexpr size_t memory=32*1024*1024;
 auto p=P::prepareInitial(*field,field->read(),1,id.origin,1,memory,*active);
 if(!p.content)return 5;
 auto b=witness(*p.content,id);auto bytes=Q::encode(b,id);
 if(!bytes||field->commit(p.content->prepared,1)!=F::PublishError::None)return 6;
 auto root=field->read();auto model=D::BaselineDecorations::capture(*root);
 auto before=model?model->project(*root):std::nullopt;if(!before)return 7;
 const auto gone=std::find_if(before->begin(),before->end(),[](const auto& a){return a.kind==S::Kind::Root;});
 if(gone==before->end())return 8;const auto a=gone->cell;
 const auto chunk=root->chunks().at(a.chunk);
 auto p2=P::prepareRemoval(*field,root,1,1,{{a,chunk->stamp(),chunk->at(a.x,a.z)}},id.origin,2,memory,*active);
 if(!p2.content)return 9;
 auto b2=witness(*p2.content,id);
 std::optional<Q::RequestMetadata> meta;
 if(product){
   // Fixture-only owner metadata from a canonical serialized tool intent.
   struct Tool {uint32_t id,revision,rangeMm,radiusMm,cooldownTicks,maxCells,cost;};
   struct Target {F::Address cell;uint16_t offsetXmm,offsetZmm;};
   struct Intent {Target target;Tool tool;};
   const Intent testIntent{{a,50,50},{1,1,1000,49,1,1,1}};
   meta=Q::RequestMetadata{{{1,pwg::gp050::ExactIdentity("gp060-probe-peer"),1,pwg::gp050::ExactIdentity("gp060-probe-session"),1},1},
       b2->id.content.request,pwg::gp050::canonicalPayload(testIntent),1,1};
 }
 const auto priorRecord=product?W::hash(*bytes):J::Digest{};
 auto delta=Q::encode(b2,id,meta,priorRecord);
 if(!delta||field->commit(p2.content->prepared,2)!=F::PublishError::None)return 10;
 if(mode=="write"){
   std::error_code ec;
   if(!Q::fs::create_directory(saved,ec)||ec)return 23; // no reuse or overwrite
   Q::Journal writer(saved,physical,id,fresh->read(),true);
   if(writer.recover(Q::P::Access::Client).status!=Q::Status::Denied)return 24;
   Q::Receipt initialAck,cutAck;
   const auto a1=writer.append(Q::P::Access::ServerInternal,b->source->base,b,initialAck);
   const auto a2=writer.append(Q::P::Access::ServerInternal,root,b2,cutAck,Q::Fault::None,{},meta);
   if(a1!=Q::Status::Ok||a2!=Q::Status::Ok||cutAck.root!=W::rootHash(*field->read())){
     std::cout<<"writer_status "<<int(a1)<<"/"<<int(a2)<<"\n";return 25;
   }
   std::cout<<"disk_write_tx="<<cutAck.tx<<" root_match=1 client_denied=1\n";return 0;
 }
 Q::Journal reader(saved,physical,id,fresh->read(),true);
 const auto disk=reader.recover(Q::P::Access::ServerInternal);
 if(disk.status!=Q::Status::Ok||!disk.root||disk.root->transaction()!=2||
    W::rootHash(*disk.root)!=W::rootHash(*field->read())||
    (product&&(disk.requests.size()!=1||!disk.find(meta->key)||disk.find(meta->key)->metadata!=*meta))){
   std::cout<<"reader_status "<<int(disk.status)<<"\n";return 26;
 }
 auto initial=Q::decode(*bytes,id,fresh->read());if(!initial)return 11;
 auto restored=Q::decode(*delta,id,initial->bound->finalRoot,priorRecord);
 if(!restored||W::rootHash(*restored->bound->finalRoot)!=W::rootHash(*field->read()))return 12;
 const auto here=model->project(*field->read());
 const auto freshDecor=D::BaselineDecorations::capture(*initial->bound->finalRoot);
 const auto there=freshDecor?freshDecor->project(*disk.root):std::nullopt;
 if(!here||!there||here->size()>=before->size()||here->size()!=there->size()||
    !std::equal(here->begin(),here->end(),there->begin(),equal)||
    std::any_of(there->begin(),there->end(),[&](const auto& x){return equal(x,*gone);}))return 13;
 auto wrong=id;wrong.config.seed=847;
 auto damaged=*delta;damaged.back()^=1;
 if(Q::decode(*delta,wrong,initial->bound->finalRoot,priorRecord)||Q::decode(damaged,id,initial->bound->finalRoot,priorRecord))return 14;
 std::cout<<"field="<<std::hex<<shape->fingerprint<<std::dec<<" separate_process_disk_read_tx="<<disk.root->transaction()
    <<" initial_bytes="<<bytes->size()<<" delta_bytes="<<delta->size()<<" root_match=1 decor_match=1 removed_root=1 wrong_seed_rejected=1 corrupt_delta_rejected=1\n";
 return 0;
}
