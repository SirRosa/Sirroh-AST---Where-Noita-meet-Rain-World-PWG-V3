#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5CommitHooks.h"
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <iomanip>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace W=A::j3wire;namespace P=A::j1prep;
namespace J=pwg::j1;namespace D=d32;namespace S=PWGv3Persistence;namespace Q=A::f5;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
    using R=A::J1RenderOwner;
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
    J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
    J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& frame)override{frame=1;return J::Code::Ok;}
    J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
    J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
    J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
static bool policy(const Q::fs::path& p){
    auto a=::GetFileAttributesW(p.c_str());
    if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
    return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
static std::string hex(const Q::Digest& d){
    std::ostringstream s;for(auto b:d)s<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b);return s.str();
}
static Q::Digest unhex(const std::string& s){
    CHECK(s.size()==64);Q::Digest d{};for(size_t i=0;i<32;++i)d[i]=static_cast<uint8_t>(std::stoul(s.substr(2*i,2),nullptr,16));return d;
}
static void printReceipt(const Q::Receipt& receipt){
    std::cout<<"WITNESS "<<receipt.tx<<" "<<hex(receipt.record)<<" "<<hex(receipt.root)<<" "<<receipt.ledger[0]<<" "<<receipt.ledger[1]<<std::endl;
}
static Q::Receipt readWitness(const char* path){
    std::ifstream in(path);std::string prefix,record,root;Q::Receipt r{};
    CHECK(bool(in>>prefix>>r.tx>>record>>root>>r.ledger[0]>>r.ledger[1])&&prefix=="WITNESS");
    r.record=unhex(record);r.root=unhex(root);return r;
}
// Inject actual abrupt process termination immediately after durable before-CAS
// gate returns success. No fake commit or simulated second authority.
struct FaultGate:Q::ICommitGate {
    Q::CommitGate& real;bool stop=false,stopAfter=false;
    explicit FaultGate(Q::CommitGate& g):real(g){}
    J::Code before(const J::CommitPermit& p,const J::BoundLease& b)noexcept override{
        CHECK(!real.publishedReceipt(b));
        const auto start=std::chrono::steady_clock::now();
        auto result=real.before(p,b);
        std::cout<<"WAL_BEFORE_US "<<b->id.content.nextTx<<" "<<std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count()<<std::endl;
        CHECK(!real.publishedReceipt(b));
        if(stop&&result==J::Code::Ok)std::_Exit(77);
        return result;
    }
    bool published(const J::BoundLease& b,const J::Root& r)noexcept override{
        auto ok=real.published(b,r);
        if(ok&&!real.replaying()){
            CHECK(real.publishedReceipt(b)==real.receipt());
            CHECK(!real.publishedReceipt(std::make_shared<const J::BoundView>(*b)));
        }
        else CHECK(!real.publishedReceipt(b));
        if(stopAfter&&ok)std::_Exit(78);
        return ok;
    }
    void abandoned()noexcept override{real.abandoned();}
    bool replaying()const noexcept override{return real.replaying();}
    bool readyForAdmission()const noexcept override{return real.readyForAdmission();}
    std::optional<Q::ReplayRecord> nextReplay()const override{return real.nextReplay();}
};
int main(int argc,char** argv){
    CHECK(argc>=4);
    const int side=std::stoi(argv[3]);CHECK(side==0||side==128||side==256);
    const std::string mode=argv[1];const auto dir=Q::fs::absolute(argv[2]).lexically_normal();
    W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.seed=8;
    id.config.cellCmNumerator=10;id.fieldEpoch=1;id.domainEpoch=9;id.origin={{0,0},1,2};
    id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    auto active=A::scaledfixture::SelectFixture(id.config,uint16_t(side));CHECK(active);
    id.active=*active;
    const uint16_t factor=uint16_t(10/id.config.cellCmNumerator);
    auto chunks=P::fixture(id.config,*id.registry,1,uint16_t(64*factor),uint16_t(4*factor),7,42,id.active);
    CHECK(chunks.size()==id.active.resident().size());
    std::thread task;
    auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,id.active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    Q::DurableOwner durable(dir,policy,id,initial,true);
    auto access=S::Access::ServerInternal;
    bool recovery=mode=="recover";
    if(recovery){
        CHECK(argc==5);auto witness=readWitness(argv[4]);
        CHECK(durable.beginReplay(S::Access::Client,initial,&witness)==Q::Status::Denied);
        CHECK(durable.beginReplay(access,initial,&witness)==Q::Status::Ok);
    }
    else CHECK(durable.startNew(access,initial)==Q::Status::Ok);
    Q::CommitGate gate(durable);FaultGate faults(gate);
    D::World world(9);
    D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{-120,770},30,86,80)&&world.capsule(p2,{120,770},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto* field=owner.get();
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
    auto limits=A::scaledfixture::FixtureLimits(id.active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},limits,id.active,&faults);
    std::vector<D::Event> events;
    CHECK(runtime.begin(9,1,id.origin));
    if(task.joinable())task.join();
    CHECK(runtime.pump()==J::Code::Ok&&runtime.initialReady());
    CHECK(runtime.attach(clock));
    auto step=[&](){
        const bool replay=durable.replaying();
        if(replay)CHECK(!runtime.interactive()&&!runtime.bundle()&&!runtime.authorityWorld());
        auto r=runtime.step(clock.nextNative(),events);
        std::cout<<"STEP tick="<<clock.tick()<<" committed="<<r.committed<<" stepped="<<r.stepped<<" code="<<int(r.code)<<std::endl;
        CHECK(r.stepped&&runtime.healthy());
        if(r.committed){
            CHECK(gate.receipt().root==W::rootHash(*field->diagnosticRoot()));
            printReceipt(gate.receipt());
        }
        if(durable.replaying())CHECK(!runtime.bundle()&&!runtime.interactive());
        return r;
    };
    CHECK(step().committed);
    if(recovery){
        while(durable.replaying()){
            CHECK(runtime.pump()==J::Code::Ok);
            step();
        }
        CHECK(durable.readyForAdmission());
        CHECK(runtime.pump()==J::Code::Ok&&runtime.interactive());
        auto r=durable.inspect(access);CHECK(r.status==Q::Status::Ok&&r.root->transaction()==2);
        CHECK(r.ledger==Q::Ledger({uint64_t(8*factor*factor),uint64_t(8*factor*factor)})&&W::rootHash(*r.root)==W::rootHash(*field->diagnosticRoot()));
        CHECK(runtime.bundle()->bound->finalRoot==field->diagnosticRoot());
    }else{
        CHECK(runtime.pump()==J::Code::Ok&&runtime.interactive());
        if(mode=="init")return 0;
        for(int i=0;i<3;++i)step();
        faults.stop=mode=="crash";faults.stopAfter=mode=="crash-after";
    }
    auto base=field->diagnosticRoot();
    J::Request req;req.key={17,1,9,base->transaction()};req.authorityPlayer=1;
    req.intentTick=clock.tick();req.baseTransaction=base->transaction();
    for(auto key:id.active.owners()){
        if(key.z!=0)continue;
        const auto& c=*base->chunks().at(key);
        for(uint16_t z=uint16_t(64*factor);z<68*factor;++z)for(uint16_t x=uint16_t((mode=="recover"?12:8)*factor);x<(mode=="recover"?14:10)*factor;++x)
            req.cells.push_back({{key,x,z},c.stamp(),c.at(x,z)});
    }
    CHECK(runtime.submit(req).code==J::Code::Pending);
    if(task.joinable())task.join();
    CHECK(runtime.pump()==J::Code::Ok);
    if(mode=="reject"){
        auto prior=runtime.bundle()->bound;
        const auto ack=gate.publishedReceipt(prior);CHECK(ack&&ack->tx==1);
        auto rejected=runtime.step(clock.nextNative(),events,nullptr,nullptr,true);
        CHECK(rejected.stepped&&!rejected.committed&&runtime.healthy());
        CHECK(runtime.bundle()->bound==prior&&field->diagnosticRoot()==base);
        CHECK(gate.publishedReceipt(prior)==ack);
        auto onDisk=durable.inspect(access,&*ack);
        CHECK(onDisk.status==Q::Status::Ok&&onDisk.root->transaction()==1&&!onDisk.tail&&!onDisk.needsManifest&&onDisk.ledger==Q::Ledger{});
        const auto pump=runtime.pump();
        CHECK(rejected.code==J::Code::Invalid&&runtime.healthy()&&runtime.interactive()&&
              (pump==J::Code::Invalid||pump==J::Code::Ok));
        std::cout<<"PASS rejected native preparation, no WAL advancement side="<<side<<std::endl;
        return 0;
    }
    CHECK(step().committed);
    CHECK(runtime.pump()==J::Code::Ok&&runtime.interactive());
    CHECK(durable.readyForAdmission());
    const auto current=runtime.bundle()->bound;
    CHECK(gate.publishedReceipt(current)==gate.receipt());
    CHECK(!durable.matchesPublished(S::Access::Client,current));
    CHECK(!gate.publishedReceipt(std::make_shared<const J::BoundView>(*current)));
    bool denied=false;std::thread wrong([&]{denied=!gate.publishedReceipt(current);});wrong.join();CHECK(denied);
    auto r=durable.inspect(access);
    CHECK(r.status==Q::Status::Ok&&r.root->transaction()==(recovery?3:2));
    CHECK(r.ledger==Q::Ledger({uint64_t((recovery?16:8)*factor*factor),uint64_t((recovery?16:8)*factor*factor)}));
    CHECK(W::rootHash(*r.root)==W::rootHash(*field->diagnosticRoot()));
    std::cout<<"PASS actual JointRuntime CAS and Box2D step "<<mode<<" side="<<side<<" owners="<<id.active.owners().size()<<" resident="<<id.active.resident().size()<<std::endl;
    return 0;
}
