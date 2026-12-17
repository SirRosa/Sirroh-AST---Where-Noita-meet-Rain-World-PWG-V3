#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6FreshWitness.h"
#include "WorldField/Visual/D1DecorationSupport.h"
#include "WorldField/Visual/PreparedStyleA.h"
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
 if(argc!=3)return 20;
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
 F::Config cfg{601,2,G::GuidedWorldHash,3367,1,10,1,128};
 auto registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
 auto normal=F::a2::ActiveSet::create(cfg,{{-1,0},{0,-1},{0,0}},512);
 if(!normal)return 1;
 auto source=G::prepareGuidedTerrainSource(cfg,registry,*normal,1,1,nullptr,false,true);
 if(!source||source->window.fingerprint!=0xbad74e9eb43756efULL||source->terrain.contourRuns!=2512)return 2;
 const auto* active=&source->active;
 W::Identity id{source->config,registry,1,1,{{0,0},1,3},*active,false};
 if(!id.valid()){std::cout<<"existing F5 refused exact 10-owner base; no bypass\\n";return 3;}
 auto field=F::FieldStore::create(source->config,registry,source->terrain.cells,active->fieldLimits());
 auto fresh=F::FieldStore::create(source->config,registry,source->terrain.cells,active->fieldLimits());
 if(!field||!fresh)return 4;
 constexpr size_t memory=32*1024*1024;
 auto p=P::prepareInitial(*field,field->read(),1,id.origin,1,memory,*active);
 if(!p.content)return 5;
 auto b=witness(*p.content,id);auto bytes=Q::encode(b,id);
 if(!bytes||field->commit(p.content->prepared,1)!=F::PublishError::None)return 6;
 auto root=field->read();auto model=D::BaselineDecorations::capture(*root,true);
 auto before=model?model->project(*root):std::nullopt;if(!before)return 7;
 // Same exact approved cells removed in the existing native D1 proof,
 // not an arbitrary removed sample chosen by the replay.
 std::vector<P::Removal> cut;
 for(int row=1;row>=0;--row)for(int col=-4;col<=4;++col){
    const auto at=F::a2::addressFromLocalCm(source->config,id.origin,-105.+col*10.,40.-(row+.5)*10.);
    if(!at||!active->owns(at->chunk))return 8;
    const auto it=root->chunks().find(at->chunk);
    if(it==root->chunks().end()||it->second->at(at->x,at->z)!=7)return 8;
    cut.push_back({*at,it->second->stamp(),7});
 }
 auto p2=P::prepareRemoval(*field,root,1,1,cut,id.origin,2,memory,*active);
 if(!p2.content)return 9;
 auto b2=witness(*p2.content,id);
 auto delta=Q::encode(b2,id);
 if(!delta||field->commit(p2.content->prepared,2)!=F::PublishError::None)return 10;
 if(mode=="write"){
   std::error_code ec;
   if(!Q::fs::create_directory(saved,ec)||ec)return 23; // no reuse or overwrite
   Q::Journal writer(saved,physical,id,fresh->read(),true);
   if(writer.recover(Q::P::Access::Client).status!=Q::Status::Denied)return 24;
   Q::Receipt initialAck,cutAck;
   const auto a1=writer.append(Q::P::Access::ServerInternal,b->source->base,b,initialAck);
   const auto a2=writer.append(Q::P::Access::ServerInternal,root,b2,cutAck);
   if(a1!=Q::Status::Ok||a2!=Q::Status::Ok||cutAck.root!=W::rootHash(*field->read())){
     std::cout<<"writer_status "<<int(a1)<<"/"<<int(a2)<<"\n";return 25;
   }
   std::cout<<"disk_write_tx="<<cutAck.tx<<" root_match=1 client_denied=1\n";return 0;
 }
 Q::Journal reader(saved,physical,id,fresh->read(),true);
 const auto disk=reader.recover(Q::P::Access::ServerInternal);
 if(disk.status!=Q::Status::Ok||!disk.root||disk.root->transaction()!=2||
    W::rootHash(*disk.root)!=W::rootHash(*field->read())||
    !disk.requests.empty()){
   std::cout<<"reader_status "<<int(disk.status)<<"\n";return 26;
 }
 auto initial=Q::decode(*bytes,id,fresh->read());if(!initial)return 11;
 auto restored=Q::decode(*delta,id,initial->bound->finalRoot);
 if(!restored||W::rootHash(*restored->bound->finalRoot)!=W::rootHash(*field->read()))return 12;
 const auto here=model->project(*field->read());
 const auto freshDecor=D::BaselineDecorations::capture(*initial->bound->finalRoot,true);
 const auto there=freshDecor?freshDecor->project(*disk.root):std::nullopt;
 if(!here||!there||here->size()>=before->size()||here->size()!=there->size()||
    !std::equal(here->begin(),here->end(),there->begin(),equal)||
    before->size()!=111||there->size()!=102)return 13;
 const auto countGrass=[](const auto& list){return std::count_if(list.begin(),list.end(),[](const auto& x){return x.kind==S::Kind::Grass;});};
 if(countGrass(*before)!=36||countGrass(*there)!=27)return 17;
 const auto oldB=D::DecorationBatches::partition(*before),restoredB=D::DecorationBatches::partition(*there);
 if(!oldB||!restoredB||restoredB->dirtyAgainst(&*oldB)!=1)return 18;
 // Recompute the checked live and replayed renderer packets. Disk root
 // equality above connects the recovered presentation to the real read.
 F::visual::PreparedStyle uncutStyle(b->source),liveStyle(b2->source),reloadedStyle(restored->bound->source);
 uncutStyle.compute(true,true);liveStyle.compute(true,true);reloadedStyle.compute(true,true);
 const auto live=liveStyle.pixels(),loaded=reloadedStyle.pixels();
 if(!live||!loaded||live->size()!=loaded->size()||live->size()!=10)return 31;
 size_t rgba=0;
 for(size_t i=0;i<live->size();++i){
    if((*live)[i].size()!=(*loaded)[i].size())return 32;
    for(size_t k=0;k<(*live)[i].size();++k){
       const auto a=(*live)[i][k],b=(*loaded)[i][k];
       if(a.r!=b.r||a.g!=b.g||a.b!=b.b||a.a!=b.a)return 33;
       rgba+=4;
    }
 }
 const auto oldPixel=uncutStyle.sample(-105.,35.),newPixel=reloadedStyle.sample(-105.,35.);
 if(!oldPixel||!newPixel||oldPixel->a!=255||newPixel->a!=0)return 34;
 std::cout<<"replayed_rgba_identical="<<rgba<<" removed_occupancy_pixel=transparent\n";
 auto wrong=id;wrong.config.seed=847;
 auto damaged=*delta;damaged.back()^=1;
 if(Q::decode(*delta,wrong,initial->bound->finalRoot)||Q::decode(damaged,id,initial->bound->finalRoot))return 14;
 std::cout<<"field="<<std::hex<<source->window.fingerprint<<std::dec<<" separate_process_disk_read_tx="<<disk.root->transaction()
    <<" initial_bytes="<<bytes->size()<<" delta_bytes="<<delta->size()<<" root_match=1 decor_match=1 exact_cut=18 grass_before=36 grass_after=27 non_grass_same=1 wrong_seed_rejected=1 corrupt_delta_rejected=1\n";
 return 0;
}