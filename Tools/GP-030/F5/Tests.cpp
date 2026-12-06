#include "WorldField/Persistence/F5DurableOwner.h"
#include <iomanip>
#include <iostream>
#include <cstdlib>
#ifdef _WIN32
#include <psapi.h>
#else
#include <sys/resource.h>
#endif
using namespace pwg::field;
namespace A=pwg::field::a2;namespace F=A::f5;namespace W=A::j3wire;namespace P=A::j1prep;namespace J=pwg::j1;
namespace S=PWGv3Persistence;
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} }while(false)
struct Fixture {
    W::Identity id;
    J::Root anchor;
    std::unique_ptr<FieldStore> store;
    Prepared deferred;J::BoundLease deferredBound;
    uint16_t bottom=64,thickness=4;
    Fixture(){
        id.config.world=17;id.config.generatorVersion=1;id.config.seed=8;
        id.config.cellCmNumerator=10;id.fieldEpoch=1;id.domainEpoch=9;id.origin={{0,0},1,2};
        id.registry=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
        const auto* profile=std::getenv("F5_PROFILE");
        const std::string selected=profile?profile:"legacy";
        if(selected=="scaled256"){id.config.side=256;id.config.cellCmNumerator=5;bottom=128;thickness=8;}
        if(selected!="legacy"){
            CHECK(selected=="scaled128"||selected=="scaled256");
            auto active=A::ActiveSet::create(id.config,{{-1,0},{-1,1},{0,0},{0,1}},512);
            CHECK(active&&active->resident().size()==16&&active->owners().size()==4);
            id.active=*active;
        }
        Chunks chunks;
        for(auto key:id.active.resident()){
            std::vector<MaterialId> cells(size_t(id.config.side)*id.config.side,0);
            if(key.z==0)for(uint16_t z=bottom;z<bottom+thickness;++z)
                for(uint16_t x=0;x<id.config.side;++x)cells[size_t(z)*id.config.side+x]=key.x<0?7:42;
            auto chunk=Chunk::create({key,id.fieldEpoch,1},id.config.side,std::move(cells),*id.registry);
            CHECK(chunk);chunks.emplace(key,std::move(chunk));
        }
        store=FieldStore::create(id.config,id.registry,std::move(chunks),id.active.fieldLimits());CHECK(store);
        anchor=store->read();
    }
    // Independent authority fixture, same actual FieldStore preparation primitives
    // as J3FieldTests. No fake D8 permit; fixture CAS is not the native gate.
    J::BoundLease candidate(uint16_t from,bool publish=true){
        CHECK(!deferredBound);
        auto old=store->read();auto tx=old->transaction()+1;auto tick=tx*10-9;
        std::map<MaterialId,uint64_t> sink;std::vector<Edit> edits;
        if(tx>1){
            std::vector<P::Removal> cells;
            for(auto key:id.active.owners()){
                if(key.z!=0)continue;
                const auto& c=*old->chunks().at(key);
                for(uint16_t z=bottom;z<bottom+thickness;++z)for(uint16_t x=from;x<uint32_t(from)+2;++x)
                    cells.push_back({{key,x,z},c.stamp(),c.at(x,z)});
            }
            P::RemovalPlan plan;CHECK(P::removalPlan(*old,id.fieldEpoch,cells,plan,id.active)==P::Error::None);
            edits=std::move(plan.edits);sink=std::move(plan.sink);
        }
        auto p=store->prepare(old,tx,tick,edits,tx>1?std::vector<Key>{}:id.active.owners());
        auto collected=P::collect(std::move(p),old,id.fieldEpoch,id.origin,tx,std::move(sink),32*1024*1024,id.active);CHECK(collected.content);
        auto& c=*collected.content;auto v=std::make_shared<J::ContentView>();
        v->id.request={id.config.world,id.fieldEpoch,id.domainEpoch,tx-1};
        v->id.baseTx=old->transaction();v->id.nextTx=tx;v->id.job=tx;v->id.geometryRevision=tx;v->id.origin=id.origin;
        v->base=old;v->unboundPreview=c.prepared.preview();
        v->render=std::move(c.render);v->geometry=std::move(c.geometry);
        v->totalCells=c.cells;v->totalRuns=c.runs;v->chargedBytes=c.chargedBytes;
        for(auto key:id.active.owners()){auto d=v->unboundPreview->derived(key);v->owners.push_back({key,d->owner,d->dependencies});}
        for(const auto& item:c.sink)v->sink.push_back({item.first,item.second});
        for(const auto& f:c.invalidated)v->invalidated.push_back({f.owner.epoch,f.owner.key,f.halo,f.descriptor.a,f.descriptor.direction,id.origin.revision});
        std::sort(v->invalidated.begin(),v->invalidated.end(),P::featureLess);
        v->id.digest=P::canonicalDigest(*v);
        // Actual immutable Prepared preview, before portable FieldStore CAS.
        auto bound=std::make_shared<J::BoundView>(J::BoundView{{v->id,tick-1,tick,int64_t(100+tick)},v,c.prepared.preview()});
        CHECK(store->read()==old&&bound->finalRoot->tick()==tick);
        if(publish){
            CHECK(store->commit(c.prepared,tick)==PublishError::None);
            CHECK(store->read()==bound->finalRoot);
        }else{
            deferred=std::move(c.prepared);deferredBound=bound;
        }
        return bound;
    }
    void commitDeferred(){
        CHECK(deferredBound&&store->read()==deferredBound->source->base);
        CHECK(store->commit(deferred,deferredBound->id.activationTick)==PublishError::None);
        CHECK(store->read()==deferredBound->finalRoot);
        deferredBound.reset();deferred=Prepared{};
    }
};
static bool policy(const F::fs::path& p){
#ifdef _WIN32
    if(::GetDriveTypeW(p.root_path().c_str())!=DRIVE_FIXED)return false;
    auto a=::GetFileAttributesW(p.c_str());
    if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
    return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
#else
    // CI private temporary directory on runner filesystem; production local
    // filesystem/mount validation must be supplied by native owner.
    (void)p;return true;
#endif
}
static constexpr auto Server=S::Access::ServerInternal;
static uint64_t peakBytes(){
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    counters.cb=sizeof(counters);
    if(!::GetProcessMemoryInfo(::GetCurrentProcess(),&counters,sizeof(counters)))return 0;
    return static_cast<uint64_t>(counters.PeakWorkingSetSize);
#else
    struct rusage ru{};
    if(::getrusage(RUSAGE_SELF,&ru)!=0)return 0;
    return static_cast<uint64_t>(ru.ru_maxrss)*1024;
#endif
}
static F::Ledger counts(const Snapshot& root){
    F::Ledger n{};for(auto& [key,c]:root.chunks()){for(uint16_t z=0;z<root.config().side;++z)for(uint16_t x=0;x<root.config().side;++x){
        auto m=c->at(x,z);if(m==7)++n[0];if(m==42)++n[1];}}
    return n;
}
static std::string hex(const F::Digest& d){
    std::ostringstream s;for(auto b:d)s<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b);return s.str();
}
static F::Digest unhex(const std::string& s){
    CHECK(s.size()==64);F::Digest d{};for(size_t i=0;i<32;++i)d[i]=static_cast<uint8_t>(std::stoul(s.substr(2*i,2),nullptr,16));return d;
}
static void printReceipt(const F::Receipt& receipt){
    std::cout<<"WITNESS "<<receipt.tx<<" "<<hex(receipt.record)<<" "<<hex(receipt.root)<<" "<<receipt.ledger[0]<<" "<<receipt.ledger[1]<<std::endl;
}
static F::Receipt readWitness(const char* path){
    std::ifstream in(path);std::string prefix,record,root;F::Receipt r{};
    CHECK(bool(in>>prefix>>r.tx>>record>>root>>r.ledger[0]>>r.ledger[1])&&prefix=="WITNESS");
    r.record=unhex(record);r.root=unhex(root);return r;
}
static void conservation(const Fixture& f,const F::Recovery& v){
    CHECK(v.status==F::Status::Ok&&v.root);
    auto before=counts(*f.anchor),after=counts(*v.root);
    for(size_t i=0;i<2;++i)CHECK(before[i]==after[i]+v.ledger[i]);
}
int main(int argc,char** argv){
    CHECK(argc>=3);
    std::string mode=argv[1];auto dir=F::fs::absolute(argv[2]).lexically_normal();
    Fixture f;auto b1=f.candidate(0),b2=f.candidate(8);
    auto b3=f.candidate(12);
    if(mode=="wrong-epoch")++f.id.domainEpoch;
    if(mode=="wrong-config")++f.id.config.seed;
    if(mode=="wrong-registry")f.id.registry=Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,999,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    F::Journal j(dir,policy,f.id,f.anchor,true);F::Receipt receipt;
    auto now=[](){return std::chrono::steady_clock::now();};
    auto start=now();
    if(mode=="empty-write"){
        CHECK(argc==4);
        Fixture live;auto b=live.candidate(0,false);
        F::DurableOwner owner(dir,policy,live.id,live.anchor,true);
        CHECK(owner.startNew(Server,live.anchor)==F::Status::Ok);
        auto fault=static_cast<F::Fault>(std::stoi(argv[3]));
        auto stop=[](F::Fault){std::_Exit(77);};
        auto status=owner.persistBound(Server,live.anchor,b,receipt,fault,stop);
        CHECK(status==F::Status::Io&&!receipt.tx&&owner.needsColdRecovery());
    }else if(mode=="empty-recover"){
        Fixture live;auto b=live.candidate(0,false);
        F::DurableOwner owner(dir,policy,live.id,live.anchor,true);
        auto v=owner.inspect(Server);
        CHECK(v.status==F::Status::Ok&&v.root==live.anchor&&v.tail&&!v.needsManifest);
        CHECK(owner.startNew(Server,live.anchor)==F::Status::Conflict);
        CHECK(owner.repairEmpty(S::Access::Client,live.anchor)==F::Status::Denied);
        CHECK(owner.repairEmpty(Server,live.anchor)==F::Status::Ok);
        CHECK(owner.startNew(Server,live.anchor)==F::Status::Ok);
        CHECK(owner.persistBound(Server,live.anchor,b,receipt)==F::Status::Ok&&receipt.tx==1);
        live.commitDeferred();CHECK(owner.observePublished(Server,b,live.store->read(),receipt)==F::Status::Ok);
        conservation(live,owner.inspect(Server));printReceipt(receipt);
    }else if(mode=="owner-init"||mode=="hold"){
        Fixture live;auto b=live.candidate(0,false);
        F::DurableOwner owner(dir,policy,live.id,live.anchor,true);
        CHECK(owner.startNew(S::Access::Client,live.anchor)==F::Status::Denied);
        CHECK(F::fs::is_empty(dir)); // denied before any I/O
        CHECK(owner.startNew(Server,live.anchor)==F::Status::Ok);
        CHECK(j.recover(Server).status==F::Status::Denied); // competing writer
        CHECK(owner.persistBound(S::Access::Client,live.anchor,b,receipt)==F::Status::Denied&&!receipt.tx);
        CHECK(owner.persistBound(Server,live.anchor,b,receipt)==F::Status::Ok&&receipt.tx==1);
        CHECK(live.store->read()==live.anchor&&owner.needsColdRecovery());
        F::Receipt duplicate;
        CHECK(owner.persistBound(Server,live.anchor,b,duplicate)==F::Status::NotReady&&!duplicate.tx);
        live.commitDeferred();
        CHECK(owner.observePublished(Server,b,live.store->read(),receipt)==F::Status::Ok&&!owner.needsColdRecovery());
        printReceipt(receipt);
        if(mode=="hold"){std::cout<<"LOCK_HELD"<<std::endl;std::string line;std::getline(std::cin,line);}
    }else if(mode=="lock-denied"){
        CHECK(j.recover(Server).status==F::Status::Denied);
    }else if(mode=="owner-write"){
        CHECK(argc==5);auto witness=readWitness(argv[3]);auto fault=static_cast<F::Fault>(std::stoi(argv[4]));
        Fixture live;auto initial=live.candidate(0);auto b=live.candidate(8,false);
        F::DurableOwner owner(dir,policy,live.id,live.anchor,true);
        CHECK(owner.confirmRecovered(Server,witness,live.store->read())==F::Status::Ok);
        auto stop=[](F::Fault){std::_Exit(77);};
        auto result=owner.persistBound(Server,live.store->read(),b,receipt,fault,stop);
        if(fault==F::Fault::FlushError){CHECK(result==F::Status::Io&&!receipt.tx&&owner.needsColdRecovery());}
        else {
            CHECK(result==F::Status::Ok&&receipt.tx==2&&owner.needsColdRecovery());
            live.commitDeferred();
            CHECK(owner.observePublished(Server,b,live.store->read(),receipt)==F::Status::Ok);
            printReceipt(receipt);
        }
    }else if(mode=="owner-recover"){
        CHECK(argc==5);auto witness=readWitness(argv[3]);auto tx=std::stoull(argv[4]);
        Fixture live;
        F::DurableOwner owner(dir,policy,live.id,live.anchor,true);
        auto v=owner.inspect(Server,&witness);
        CHECK(v.status==F::Status::Ok&&v.root->transaction()==tx);
        conservation(live,v);
        auto b=live.candidate(0);
        if(tx==2)b=live.candidate(8);
        CHECK(W::rootHash(*live.store->read())==W::rootHash(*v.root));
        if(v.tail||v.needsManifest){
            CHECK(owner.confirmRecovered(Server,witness,live.store->read())==F::Status::Conflict);
            CHECK(owner.repair(Server,witness)==F::Status::Ok);
        }
        CHECK(owner.confirmRecovered(Server,witness,live.store->read())==F::Status::Ok);
        auto next=live.candidate(tx==1?8:12,false);
        CHECK(owner.persistBound(Server,live.store->read(),next,receipt)==F::Status::Ok&&receipt.tx==tx+1);
        CHECK(owner.observePublished(S::Access::Client,next,next->finalRoot,receipt)==F::Status::Denied);
        live.commitDeferred();
        CHECK(owner.observePublished(Server,next,live.store->read(),receipt)==F::Status::Ok);
        auto final=owner.inspect(Server,&witness);conservation(live,final);
        CHECK(final.root->transaction()==tx+1&&final.root->tick()==live.store->read()->tick()&&
              W::rootHash(*final.root)==W::rootHash(*live.store->read())&&final.ledger==receipt.ledger);
        printReceipt(receipt);
    }else if(mode=="witness-reject"){
        CHECK(argc==4);auto witness=readWitness(argv[3]);
        auto v=j.recover(Server,&witness);
        CHECK(v.status==F::Status::Corrupt&&!v.root);
    }else if(mode=="init"){
        CHECK(j.append(S::Access::Client,b1->source->base,b1,receipt)==F::Status::Denied);
        CHECK(j.recover(S::Access::Client).status==F::Status::Denied);
        F::Journal disabled(dir,policy,f.id,f.anchor,false);
        CHECK(disabled.recover(Server).status==F::Status::Denied);
        F::Status threadResult=F::Status::Ok;
        std::thread foreign([&]{threadResult=j.recover(Server).status;});foreign.join();
        CHECK(threadResult==F::Status::Denied);
        Fixture other;
        CHECK(j.append(Server,other.anchor,b1,receipt)==F::Status::Invalid&&!receipt.tx);
        CHECK(j.append(Server,b2->source->base,b2,receipt)==F::Status::Conflict&&!receipt.tx);
        CHECK(j.append(Server,b1->source->base,b1,receipt)==F::Status::Ok&&receipt.tx==1);
        CHECK(f.anchor->transaction()==0&&f.anchor->tick()==0);
        CHECK(j.append(Server,b1->source->base,b1,receipt)==F::Status::Duplicate);
    }else if(mode=="write"){
        CHECK(argc==4);auto fault=static_cast<F::Fault>(std::stoi(argv[3]));
        auto stop=[](F::Fault){std::_Exit(77);};
        auto begin=now();
        auto result=j.append(Server,b2->source->base,b2,receipt,fault,stop);
        std::cout<<"APPEND_US "<<std::chrono::duration_cast<std::chrono::microseconds>(now()-begin).count()<<"\n";
        if(fault==F::Fault::FlushError){CHECK(result==F::Status::Io&&!receipt.tx);}
        else CHECK(result==F::Status::Ok&&receipt.tx==2);
    }else if(mode=="recover"){
        CHECK(argc==4);auto tx=std::stoull(argv[3]);auto begin=now();auto v=j.recover(Server);
        std::cout<<"RECOVERY_US "<<std::chrono::duration_cast<std::chrono::microseconds>(now()-begin).count()<<"\n";
        CHECK(v.status==F::Status::Ok&&v.root&&v.root->transaction()==tx);
        auto expected=tx==0?f.anchor:tx==1?b1->finalRoot:tx==2?b2->finalRoot:b3->finalRoot;
        CHECK(W::rootHash(*v.root)==W::rootHash(*expected)&&v.root->tick()==expected->tick());
        auto before=counts(*f.anchor),after=counts(*v.root);
        for(size_t i=0;i<2;++i)CHECK(before[i]==after[i]+v.ledger[i]);
        std::cout<<"RECOVER tx="<<tx<<" tail="<<v.tail<<" needs_manifest="<<v.needsManifest<<" sink="<<v.ledger[0]<<","<<v.ledger[1]<<"\n";
    }else if(mode=="resume"){
        auto v=j.recover(Server);CHECK(v.status==F::Status::Ok);
        if(v.tail)CHECK(j.abort(Server)==F::Status::Ok);
        if(v.needsManifest)CHECK(j.finishCheckpoint(Server)==F::Status::Ok);
        auto result=j.append(Server,b2->source->base,b2,receipt);
        CHECK((result==F::Status::Ok||result==F::Status::Duplicate)&&receipt.tx==2);
        CHECK(j.append(Server,b2->source->base,b2,receipt)==F::Status::Duplicate);
        auto changed=std::make_shared<J::BoundView>(*b2);changed->id.nativeOutputFrame++;
        CHECK(j.append(Server,b2->source->base,changed,receipt)==F::Status::Conflict);
        CHECK(j.append(Server,b3->source->base,b3,receipt)==F::Status::Ok&&receipt.tx==3);
    }else if(mode=="capacity"){
        CHECK(j.append(Server,b1->source->base,b1,receipt)==F::Status::Ok);
        CHECK(j.append(Server,b2->source->base,b2,receipt)==F::Status::Ok);
        CHECK(j.append(Server,b3->source->base,b3,receipt)==F::Status::Ok);
        J::BoundLease last=b3;
        for(uint64_t n=4;n<=F::MaxTransactions;++n){
            last=f.candidate(static_cast<uint16_t>(8+4*(n-2)));
            CHECK(j.append(Server,last->source->base,last,receipt)==F::Status::Ok&&receipt.tx==n);
        }
        auto rejected=f.candidate(40);
        CHECK(j.append(Server,rejected->source->base,rejected,receipt)==F::Status::Full&&!receipt.tx);
        auto v=j.recover(Server);
        CHECK(v.status==F::Status::Ok&&v.root->transaction()==F::MaxTransactions);
        CHECK(W::rootHash(*v.root)==W::rootHash(*last->finalRoot));
        auto before=counts(*f.anchor),after=counts(*v.root);
        for(size_t i=0;i<2;++i)CHECK(before[i]==after[i]+v.ledger[i]);
        CHECK(j.append(Server,b1->source->base,b1,receipt)==F::Status::Duplicate&&!receipt.tx);
    }else if(mode=="deterministic"){
        Fixture live;
        auto initial=live.candidate(0,false);
        CHECK(live.store->read()==live.anchor);
        CHECK(j.append(Server,initial->source->base,initial,receipt)==F::Status::Ok&&receipt.tx==1);
        CHECK(live.store->read()==live.anchor); // durable receipt precedes actual portable CAS
        live.commitDeferred();
        auto prior=live.store->read();
        auto next=live.candidate(8,false);
        CHECK(j.append(Server,prior,next,receipt,F::Fault::AfterCommit)==F::Status::Interrupted&&!receipt.tx);
        CHECK(live.store->read()==prior&&prior->transaction()==1);
        auto recovery=j.recover(Server);
        CHECK(recovery.needsManifest&&recovery.root->transaction()==2&&
              W::rootHash(*recovery.root)==W::rootHash(*next->finalRoot));
        CHECK(j.append(Server,prior,next,receipt)==F::Status::Duplicate&&!receipt.tx);
        CHECK(j.finishCheckpoint(Server)==F::Status::Ok);
        CHECK(j.append(Server,prior,next,receipt)==F::Status::Duplicate&&receipt.tx==2);
        CHECK(live.store->read()==prior);
        live.commitDeferred();
        CHECK(W::rootHash(*live.store->read())==receipt.root);
        auto third=live.candidate(12,false);
        auto reused=std::make_shared<J::ContentView>(*third->source);
        reused->id.request.id=next->id.content.request.id;
        reused->id.digest=P::canonicalDigest(*reused);
        auto invalid=std::make_shared<J::BoundView>(*third);
        invalid->source=reused;invalid->id.content=reused->id;
        CHECK(j.append(Server,third->source->base,invalid,receipt)==F::Status::Conflict&&!receipt.tx);
        CHECK(live.store->read()->transaction()==2);
        // Actual exclusive creation error; no mock here, committed bytes unchanged.
        auto saved=j.recover(Server);
        CHECK(!F::writeFile(dir/"2.record",F::Bytes{1,2,3}));
        auto observed=j.recover(Server);
        CHECK(observed.status==F::Status::Ok&&observed.lastRecord==saved.lastRecord);
    }else if(mode=="corrupt"||mode=="wrong-epoch"||mode=="wrong-config"||mode=="wrong-registry"){
        auto v=j.recover(Server);CHECK(v.status!=F::Status::Ok&&!v.root);
    }else CHECK(false);
    std::cout<<"PEAK_PROCESS_BYTES "<<peakBytes()<<"\n";
    std::cout<<"PASS "<<mode<<" elapsed_us="<<std::chrono::duration_cast<std::chrono::microseconds>(now()-start).count()<<"\n";
}
