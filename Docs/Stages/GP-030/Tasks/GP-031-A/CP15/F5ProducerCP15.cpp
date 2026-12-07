#include "Physics2D/GP020Terrain/F5FreshStart32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#include "Physics2D/GP020Terrain/J3RemovalAuthority32.h"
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
    Q::AsyncCommitGate& real;bool stop=false,stopAfter=false;
    uint64_t maxGateUs=0;
    using Clock=std::chrono::steady_clock;
    bool deferred()const noexcept override{return true;}
    uint64_t leadTicks()const noexcept override{return real.leadTicks();}
    bool schedule(const J::BoundLease& b)override{return real.schedule(b);}
    bool pollIO()noexcept override{return real.pollIO();}
    bool prepared(const J::BoundLease& b)const noexcept override{return real.prepared(b);}
    bool publicationPending()const noexcept override{return real.publicationPending();}
    bool recoveredHead(const J::BoundLease& b)const noexcept override{return real.recoveredHead(b);}
    explicit FaultGate(Q::AsyncCommitGate& g):real(g){}
    J::Code before(const J::CommitPermit& p,const J::BoundLease& b)noexcept override{
        auto start=Clock::now();auto result=real.before(p,b);
        maxGateUs=std::max(maxGateUs,uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()));
        if(stop&&result==J::Code::Ok)std::_Exit(77);
        return result;
    }
    bool published(const J::BoundLease& b,const J::Root& r)noexcept override{
        auto start=Clock::now();auto ok=real.published(b,r);
        maxGateUs=std::max(maxGateUs,uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()));
        if(stopAfter&&ok)std::_Exit(78);
        return ok;
    }
    void abandoned()noexcept override{real.abandoned();}
    bool replaying()const noexcept override{return real.replaying();}
    bool readyForAdmission()const noexcept override{return real.readyForAdmission();}
    std::optional<Q::ReplayRecord> nextReplay()const override{return real.nextReplay();}
};
int main(int argc,char** argv){
    CHECK(argc>=4);const int side=std::stoi(argv[3]);CHECK(side==128||side==256);
    const std::string mode=argv[1];const auto dir=Q::fs::absolute(argv[2]).lexically_normal();
    W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=0x4a314632;id.config.seed=0;
    id.config.cellCmNumerator=10;id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
    id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    auto active=A::scaledfixture::SelectFixture(id.config,uint16_t(side));CHECK(active);id.active=*active;
    const uint16_t factor=uint16_t(10/id.config.cellCmNumerator);
    auto chunks=P::fixture(id.config,*id.registry,1,uint16_t(2*factor),factor,7,42,id.active);
    CHECK(chunks.size()==16&&id.active.owners().size()==4);
    for(int x=-2;x<=1;++x){
        F::Key k{x,0};auto it=chunks.find(k);CHECK(it!=chunks.end()&&it->second);
        const auto& old=*it->second;std::vector<F::MaterialId> cells(size_t(side)*side);
        for(uint16_t z=0;z<side;++z)for(uint16_t i=0;i<side;++i)cells[size_t(z)*side+i]=old.at(i,z);
        for(uint16_t z=0;z<factor;++z)for(uint16_t i=0;i<side;++i){
            CHECK(cells[size_t(z)*side+i]==0&&cells[size_t(z+factor)*side+i]==0);
            cells[size_t(z)*side+i]=x<0?7:42;
        }
        it->second=F::Chunk::create(old.stamp(),uint16_t(side),std::move(cells),*id.registry);CHECK(it->second);
    }

    std::thread task;
    auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,id.active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    const bool late=mode=="late";Q::AsyncCommitGate durable(dir,policy,id,initial,late?1:90,std::chrono::milliseconds(180));
    auto access=S::Access::ServerInternal;
    bool recovery=mode=="recover";
    if(recovery){CHECK(argc==5);auto witness=readWitness(argv[4]);
        CHECK(durable.beginReplay(S::Access::Client,initial,&witness)==Q::Status::Denied);
        auto bad=witness;bad.root[0]^=1;CHECK(durable.beginReplay(access,initial,&bad)==Q::Status::Corrupt);
        CHECK(durable.beginReplay(access,initial,&witness)==Q::Status::Ok);}
    else CHECK(durable.startNew(access,initial)==Q::Status::Ok);
    auto& gate=durable;FaultGate faults(gate);
    D::World world(1);
    D::Key p1{1,1},p2{1,2};
    CHECK(world.capsule(p1,{-85,126},30,86,80)&&world.capsule(p2,{115,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    namespace N=D::terrain::f5start;
    constexpr int32_t firstObservedNative=17003;
    const auto reserved=N::reserve(firstObservedNative);
    CHECK(reserved&&*reserved==firstObservedNative+90);
    CHECK(!N::reserve(-1)&&!N::reserve(INT32_MAX-90)&&!N::reserve(INT32_MAX));
    D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,*reserved);
    auto* field=owner.get();
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
    auto limits=A::scaledfixture::FixtureLimits(id.active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},limits,id.active,&faults);
    std::vector<D::Event> events;
    CHECK(runtime.begin(1,1,id.origin));
    if(task.joinable())task.join();
    CHECK(runtime.pump()==J::Code::Ok&&runtime.initialReady());
    CHECK(runtime.attach(clock));
    using namespace std::chrono;
    uint64_t maxStepUs=0,oldSteps=0;uint64_t lastAck=0;
    auto pump=[&](){auto code=runtime.pump();CHECK(code==J::Code::Ok||code==J::Code::Pending||code==J::Code::NotReady);};
    auto deadline=steady_clock::now()+seconds(15);
    for(int32_t native=firstObservedNative;native<*reserved;++native){
        const auto choice=N::atBoundary(native,clock.nextNative(),clock.tick(),true,runtime.initialStepReady());
        CHECK(choice==N::Decision::Wait&&clock.tick()==0&&!runtime.bundle());
        CHECK(!runtime.captureForNativeFrame(clock,native,{},1));
        pump();std::this_thread::sleep_for(milliseconds(16));
    }
    CHECK(steady_clock::now()<deadline);
    CHECK(N::atBoundary(*reserved,clock.nextNative(),clock.tick(),true,runtime.initialStepReady())==N::Decision::Release);
    CHECK(N::atBoundary(*reserved,clock.nextNative(),0,true,false)==N::Decision::Reject);
    CHECK(N::atBoundary(*reserved+1,clock.nextNative(),0,true,true)==N::Decision::Reject);
    CHECK(N::atBoundary(*reserved,clock.nextNative(),1,true,true)==N::Decision::Reject);
    CHECK(N::atBoundary(*reserved,clock.nextNative(),0,false,true)==N::Decision::Reject);
    std::cout<<"START_EXACT reserved="<<*reserved<<" preadmission_frames=90 logical_before="<<clock.tick()<<"\n";
    auto waitPublished=[&](){
        auto end=steady_clock::now()+seconds(5);
        CHECK(!gate.publishedReceipt(runtime.bundle()?runtime.bundle()->bound:J::BoundLease{}));
        while(gate.publicationPending()){
            CHECK(steady_clock::now()<end);pump();std::this_thread::sleep_for(milliseconds(1));
        }
        // Do not ACK replayed prefix until entire head has been observed.
        if(!gate.replaying()){
            pump();CHECK(runtime.bundle()&&runtime.interactive());
            auto b=runtime.bundle()->bound;auto ack=gate.publishedReceipt(b);CHECK(ack&&ack->tx==b->id.content.nextTx);
            CHECK(!gate.publishedReceipt(std::make_shared<const J::BoundView>(*b)));
            CHECK(ack->root==W::rootHash(*field->diagnosticRoot()));
            CHECK(ack->tx>lastAck);lastAck=ack->tx;
            printReceipt(*ack);
        }
        std::cout<<"OBSERVED tx="<<gate.receipt().tx<<" ledger="<<gate.receipt().ledger[0]<<","<<gate.receipt().ledger[1]<<" io_us="<<gate.ioMicros()<<" flush_us="<<gate.ioMetrics().flushMicros<<" rename_us="<<gate.ioMetrics().renameMicros<<" flushes="<<gate.ioMetrics().flushes<<" renames="<<gate.ioMetrics().renames<<std::endl;
    };
    auto step=[&](){
        const bool replay=gate.replaying();
        if(replay)CHECK(!runtime.interactive()&&!runtime.bundle()&&!runtime.authorityWorld());
        auto start=steady_clock::now();
        auto r=runtime.step(clock.nextNative(),events);
        maxStepUs=std::max(maxStepUs,uint64_t(duration_cast<microseconds>(steady_clock::now()-start).count()));
        CHECK(r.stepped&&runtime.healthy());
        if(r.committed){
            std::cout<<"COMMIT tick="<<clock.tick()<<" tx="<<field->diagnosticRoot()->transaction()<<std::endl;
            CHECK(!runtime.interactive()&&!runtime.bundle()&&!gate.publishedReceipt({}));
            CHECK(runtime.nativeCommittedKeys()&&!runtime.nativeCommittedKeys()->empty());
            D::topology::Registry reg;
            reg.bodies={p1,p2};reg.terrain=*runtime.nativeCommittedKeys();
            for(const auto& u:clock.lastUsed()){
                const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
                reg.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
            }
            CHECK(!runtime.capture(reg,1));
            CHECK(!runtime.captureForNativeFrame(clock,clock.nextNative(),reg,1));
            auto native=runtime.captureForNativeFrame(clock,clock.nextNative()-1,reg,1);
            if(replay)CHECK(!native);
            else{
                CHECK(native&&native->seed.frame==clock.tick()&&native->geometry.transaction==field->diagnosticRoot()->transaction());
                CHECK(native->seed.nativeOrigin==clock.origin());
                CHECK(D::wire::encode(*native,D::wire::Profile::Legacy,runtime.transportProfile()));
                CHECK(!runtime.bundle()&&!runtime.interactive()&&!gate.publishedReceipt({}));
                std::cout<<"NATIVE_FRAME_EXACT_WHILE_ACK_CLOSED frame="<<clock.tick()<<" tx="<<native->geometry.transaction<<std::endl;
            }

            waitPublished();
        }else ++oldSteps;
        if(gate.replaying())CHECK(!runtime.bundle()&&!runtime.interactive());
        return r;
    };
    CHECK(step().committed);
    if(recovery){
        while(gate.replaying()){
            pump();
            auto end=steady_clock::now()+seconds(5);
            while(!runtime.initialStepReady()){CHECK(steady_clock::now()<end);pump();std::this_thread::sleep_for(milliseconds(1));}
            step();std::this_thread::sleep_for(milliseconds(16));
        }
        CHECK(gate.readyForAdmission()&&runtime.interactive());
        auto r=gate.inspect(access);CHECK(r.status==Q::Status::Ok&&r.root->transaction()==2&&r.highestRequest==19);
        CHECK(r.ledger==Q::Ledger({uint64_t(8*factor*factor),uint64_t(8*factor*factor)})&&W::rootHash(*r.root)==W::rootHash(*field->diagnosticRoot()));
        CHECK(runtime.bundle()->bound->finalRoot==field->diagnosticRoot());
        namespace K=D::terrain::j3;
        K::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
        K::RemovalAuthority restored(runtime,roster,uint16_t(64*factor),uint16_t(4*factor),uint16_t(4*factor));
        CHECK(restored.requestHighWater()==19);
        K::RemovalAuthority duplicate(runtime,roster,uint16_t(64*factor),uint16_t(4*factor),uint16_t(4*factor));
        CHECK(!duplicate.requestHighWater());
        std::cout<<"RECOVERED_AUTHORITY_HIGH_WATER=19 duplicate_denied=1"<<std::endl;
    }else{
        CHECK(runtime.interactive());
        if(mode=="init")return 0;
        for(int i=0;i<3;++i)step();
        faults.stop=mode=="crash";faults.stopAfter=mode=="crash-after";
    }
    auto base=field->diagnosticRoot();
    J::Request req;req.key={17,1,1,recovery?20ull:1ull};req.authorityPlayer=1;
    req.intentTick=clock.tick();req.baseTransaction=base->transaction();
    for(auto key:id.active.owners()){
        if(key.z!=0)continue;
        const auto& c=*base->chunks().at(key);
        for(uint16_t z=uint16_t(2*factor);z<3*factor;++z)for(uint16_t x=uint16_t(key.x<0?side-12*factor:0);x<(key.x<0?side:12*factor);++x)
            req.cells.push_back({{key,x,z},c.stamp(),c.at(x,z)});
    }
    if(recovery){auto stale=req;stale.key.id=18;CHECK(runtime.submit(stale).code==J::Code::ExpiredRequest);}
    CHECK(runtime.submit(req).code==J::Code::Pending);
    if(task.joinable())task.join();
    pump();
    const auto old=runtime.bundle()->bound;CHECK(gate.publishedReceipt(old));
    if(late){
        std::this_thread::sleep_for(milliseconds(10));CHECK(!step().committed); // old root advances
        const auto bad=runtime.step(clock.nextNative(),events);
        CHECK(!bad.stepped&&!runtime.healthy()&&!runtime.bundle()&&field->diagnosticRoot()==old->finalRoot);
        CHECK(!gate.publishedReceipt(old));std::cout<<"LATE_FAIL_CLOSED"<<std::endl;return 0;
    }
    auto end=steady_clock::now()+seconds(15);
    const auto before=oldSteps;
    while(runtime.busy()){
        CHECK(steady_clock::now()<end);pump();
        auto r=step();if(!r.committed){CHECK(runtime.bundle()->bound==old&&gate.publishedReceipt(old)&&runtime.nativeCommittedKeys());}
        std::this_thread::sleep_for(milliseconds(16));
    }
    CHECK(oldSteps-before>=90&&runtime.interactive()&&!gate.publishedReceipt(old));
    CHECK(durable.readyForAdmission());
    auto r=gate.inspect(access);
    CHECK(r.status==Q::Status::Ok&&r.root->transaction()==(recovery?3:2));
    CHECK(r.ledger==Q::Ledger({uint64_t(12*factor*factor),uint64_t(12*factor*factor)}));
    CHECK(W::rootHash(*r.root)==W::rootHash(*field->diagnosticRoot()));
    CHECK(r.highestRequest==(recovery?20:1));
    std::cout<<"PASS_ASYNC side="<<side<<" mode="<<mode<<" old_steps="<<oldSteps<<" max_step_us="<<maxStepUs<<" max_gate_us="<<faults.maxGateUs<<" last_io_us="<<gate.ioMicros()<<std::endl;
    return 0;
}
