#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "WorldField/GP050/CheckpointActivationEnvelope.h"
#include "WorldField/GP050/DomainBoundaryRecord.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include <iostream>
#include <source_location>
#include <fstream>
namespace C=pwg::gp050::catchup;
namespace F=pwg::field;
namespace Q=F::a2::f5;
namespace W=F::a2::j3wire;
namespace J=pwg::j1;
Q::Bytes read(const Q::fs::path& p){
    std::ifstream in(p,std::ios::binary);
    if(!in)throw std::runtime_error("input unavailable");
    return Q::Bytes(std::istreambuf_iterator<char>(in),{});
}
J::Digest hex(std::string_view s){
    J::Digest d{};if(s.size()!=64)throw std::runtime_error("hash size");
    auto v=[](char c){if(c>='0'&&c<='9')return unsigned(c-'0');if(c>='a'&&c<='f')return unsigned(c-'a'+10);throw std::runtime_error("hash char");};
    for(size_t n=0;n<d.size();++n)d[n]=uint8_t(v(s[2*n])*16+v(s[2*n+1]));return d;
}
namespace D=d32;namespace A=F::a2;namespace R=pwg::gp050::fresh;
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using Render=A::J1RenderOwner;
 uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 Render::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(Render::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(Render::Batch&,Render::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(Render::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(Render::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(Render::Batch&)override{return J::Code::Ok;}
};
int main(int argc,char** argv){
    try{
        size_t checks=0;
        auto check=[&](bool v,const std::source_location where=std::source_location::current()){if(!v)throw std::runtime_error("check "+std::to_string(checks+1)+" line "+std::to_string(where.line()));++checks;};
        check(argc==3);Q::fs::path dir(argv[1]);Q::fs::path scratch(argv[2]);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847; // actual host-ready.json effective seed, not launch override 0
        auto active=F::a2::scaledfixture::SelectFixture(cfg,128);check(bool(reg)&&bool(active));
        W::Identity id{cfg,reg,1,1,{{0,0},1,2},*active,true};check(id.valid());
        // Independently pinned actual I1K acknowledged record/root chain, not
        // merely hashes obtained from the input directory under test.
        const std::array<std::string_view,4> records{
            "e6e631d2acc47a81a1322d4a197a7a1ebe49b5d23064b44b8d3826db510b5e4d",
            "86cf7b5e37944f82626940cf8d5012f19e74c1e93261e17473be6f985706cd26",
            "324fe38fab06eed76ce83b9cc86cd866af52b7547f7b6e661aa24d9dc69f134b",
            "0a1c7cd4fdc0bd52f5b32d24b59239d34d6a561b4a5df32c6150eb2eac013294"};
        const std::array<std::string_view,4> roots{
            "c6e8b0ff47dc28ce0eac56aa5416765cc2adec1969c067b8d12552bd4fd429f0",
            "35309459b875c3ebb35a1610fa680504bd5f3961fa9a6134e7f3644872c53036",
            "54b12452e8a167883e408abf5b01de6f8a3130d0574697903e6f8302d8e4e569",
            "1e5790be477d378a325e30988119538cf211626278cd5c42428526d4217d0523"};
        std::array<J::BoundLease,4> bounds;
        std::array<Q::Receipt,4> receipts;
        std::array<C::Payload,4> payloads;
        J::Root prior;J::Digest previous{};auto ledger=Q::emptyLedger(id);
        for(size_t n=0;n<4;++n){
            auto base=std::to_string(n+1);auto raw=read(dir/(base+".record"));
            check(W::hash(raw)==hex(records[n]));check(Q::sealed(raw));
            W::Reader reader{std::span<const uint8_t>(raw).subspan(176)};
            auto size=reader.u(4);check(reader.ok&&size<=reader.bytes.size()-reader.pos);
            auto packet=reader.bytes.subspan(reader.pos,size_t(size));
            payloads[n]=std::make_shared<const Q::Bytes>(packet.begin(),packet.end());
            if(!prior){
                auto initial=C::Codec::decode(packet,id,{},true);check(initial.status==W::Status::Ok&&bool(initial.value));
                prior=initial.value->bound()->source->base;
            }
            auto decoded=Q::decode(raw,id,prior,previous);check(bool(decoded));
            bounds[n]=decoded->bound;check(W::rootHash(*bounds[n]->finalRoot)==hex(roots[n]));
            auto next=Q::accumulate(ledger,bounds[n]->source->sink,id);check(bool(next));ledger=*next;
            receipts[n]={uint64_t(n+1),hex(records[n]),hex(roots[n]),ledger};
            auto manifest=Q::decodeWitnessV2(read(dir/(base+".manifest")),*reg);
            check(manifest&&*manifest==receipts[n]);
            check(read(dir/(base+".commit"))==Q::marker(Q::CommitMagic,receipts[n].tx,receipts[n].record,receipts[n].root,ledger));
            prior=bounds[n]->finalRoot;previous=receipts[n].record;
        }
        // Old scope from the independently pinned and verified archived
        // Tx4 metadata, never from a fresh client's packet.
        auto tail=Q::decode(read(dir/"4.record"),id,bounds[2]->finalRoot,receipts[2].record);
        check(tail&&tail->metadata);
        const R::Domain archived{tail->metadata->key.scope.sessionEpoch,id.domainEpoch};
        const R::Domain live{pwg::gp050::ExactIdentity("R3-CP25-fresh"),2};
        auto newId=id;newId.domainEpoch=live.epoch;
        const auto head=receipts[3];const auto oldTick=bounds[3]->finalRoot->tick();
        const auto base=oldTick+1;constexpr int64_t native=19;
        auto plan=R::VerifiedDomainBoundary::createExpected(head,id,newId,archived,live,oldTick,base,native,bounds[3]->id.content.request.id);
        check(bool(plan));check(Q::fs::create_directory(scratch));
        auto physical=[](const Q::fs::path& p){return p.is_absolute()&&!Q::fs::is_symlink(p);};
        const auto access=Q::P::Access::ServerInternal;
        for(int variant=0;variant<3;++variant){
            auto dest=scratch/std::to_string(variant);check(Q::fs::create_directory(dest));
            for(int n=1;n<=4;++n)for(auto suffix:{".record",".commit",".manifest"}){
                auto name=std::to_string(n)+suffix;check(Q::fs::copy_file(dir/name,dest/name));
            }
            auto field=A::J1FieldOwner::create(cfg,reg,bounds[0]->source->base->chunks(),id.fieldEpoch,
                [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,*active);
            check(bool(field));auto* actualField=field.get();auto anchor=field->diagnosticRoot();
            Q::AsyncCommitGate durable(dest,physical,id,anchor,90,{},plan);
            check(durable.queueCheckpoint(access,head));
            std::optional<Q::Recovery> recovered;
            auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
            while(!(recovered=durable.pollCheckpoint())){
                check(std::chrono::steady_clock::now()<deadline);std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            check(recovered->status==Q::Status::Ok&&recovered->boundaryPrior&&recovered->root->transaction()==4);
            auto b=recovered->boundaryPrior;
            check(b->id==bounds[3]->id&&b->finalRoot==recovered->root&&W::rootHash(*b->finalRoot)==head.root);
            check(durable.checkpointReady(b,head)&&!durable.readyForAdmission());
            auto fake=std::make_shared<J::BoundView>(*b);check(!durable.checkpointReady(fake,head));
            D::World world(live.epoch);D::Key p1{live.epoch,1},p2{live.epoch,2};
            // For variant 2 intentionally place one capsule inside intact
            // solid floor, so native first-install overlap guard must deny.
            // The left authored overhang occupies z740..1100. Use the
            // established upper-floor spawn height (126cm) instead.
            auto z=variant==2?25.f:126.f;
            check(world.capsule(p1,{-650,z},30,86,80)&&world.capsule(p2,{650,126},30,86,80));
            check(world.setPawn(p1)&&world.setPawn(p2));
            D::Session session(world,live.epoch,{p1,p2});D::Coordinator clock(session,live.epoch,native);
            const auto priorHigh=world.highWater();const auto priorRev=world.rev();
            auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
            D::terrain::JointRuntime runtime(std::move(field),std::move(renderer),anchor,
                [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
                A::scaledfixture::FixtureLimits(*active),*active,&durable);
            check(runtime.stageCheckpoint(fake,head,id,archived,live,base,native)==J::Code::NotReady);
            auto wrong=live;wrong.session=pwg::gp050::ExactIdentity("wrong-fresh");
            check(runtime.stageCheckpoint(b,head,id,archived,wrong,base,native)==J::Code::Invalid);
            check(runtime.stageCheckpoint(b,head,id,archived,live,base,native+1)==J::Code::Invalid);
            check(runtime.stageCheckpoint(b,head,id,archived,live,base,native)==J::Code::Pending);
            check(!runtime.begin(live.epoch,id.fieldEpoch,id.origin)&&!runtime.interactive()&&!runtime.bundle());
            const auto result=runtime.installCheckpoint(clock,variant==1);
            std::cout<<"INSTALL variant="<<variant<<" code="<<int(result)<<" healthy="<<runtime.healthy()<<std::endl;
            if(variant){
                check(result!=J::Code::Ok&&!runtime.healthy()&&!runtime.bundle());
                check(actualField->diagnosticRoot()==anchor&&world.highWater()==priorHigh&&world.rev()==priorRev);
                check(!durable.readyForAdmission()&&!runtime.checkpointDisplayedRoot());
            }else{
                check(result==J::Code::Ok&&runtime.healthy());
                check(!runtime.checkpointDisplayedRoot()&&!runtime.bundle()&&!runtime.interactive()&&!runtime.authorityWorld());
                check(actualField->diagnosticRoot()==b->finalRoot&&actualField->diagnosticRoot()->tick()==oldTick);
                check(world.highWater()==priorHigh+b->source->totalRuns&&world.rev()>priorRev);
                auto keys=runtime.nativeCommittedKeys();check(keys&&keys->size()==b->source->totalRuns);
                for(auto k:*keys)check(k.epoch==live.epoch&&world.bindingValid(k));
                check(runtime.pump()==J::Code::Ok);
                check(runtime.checkpointDisplayedRoot()==b->finalRoot&&!runtime.interactive()&&!runtime.bundle());
                std::vector<D::Event> events;
                check(!runtime.step(clock.nextNative(),events).stepped&&clock.tick()==0&&world.tick()==0);
                check(!runtime.initialStepReady()&&!runtime.authorityWorld()&&!durable.readyForAdmission());
                J::Request denied;denied.key={17,1,2,b->id.content.request.id+1};
                check(runtime.submit(denied).code==J::Code::NotReady);
                check(b->id==bounds[3]->id&&W::rootHash(*b->finalRoot)==head.root);
                const auto pin=R::CheckpointPin::make(b,head,id,archived,live,base,native);
                check(bool(pin));
                check(pin->localActivation(b->id)==std::optional<uint64_t>(1));
                auto next=b->id.content;next.request.domainEpoch=live.epoch;next.request.id++;
                next.baseTx=next.nextTx;next.nextTx++;next.job++;next.geometryRevision++;
                const auto mapped=pin->liveMap.reserve(live,next,10,native+10,90);
                check(mapped&&mapped->completedDomainTick==base+100&&mapped->activationTick==base+101&&mapped->nativeOutputFrame==native+100);
                check(pin->localActivation(*mapped)==std::optional<uint64_t>(101));
                auto forged=*mapped;forged.nativeOutputFrame++;check(!pin->localActivation(forged));
                forged=*mapped;forged.content.request.fieldEpoch++;check(!pin->localActivation(forged));
                forged=*mapped;forged.content.request.domainEpoch=archived.epoch;check(!pin->localActivation(forged));
                forged=*mapped;forged.content.request.id=b->id.content.request.id;check(!pin->localActivation(forged));
                auto projected=D::terrain::j3::GeometryClosure::deriveVerified(b,*active,&*pin);
                check(projected&&projected->bound()==b&&projected->stamp().activationTick==1&&b->id.activationTick==oldTick);
                check(!durable.queueCheckpointInstall(access,head,bounds[3]->finalRoot)); // equal bytes, different owner pointer
                check(durable.queueCheckpointInstall(access,head,runtime.checkpointDisplayedRoot()));
                std::optional<Q::Status> confirmed;
                auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(10);
                while(!(confirmed=durable.pollCheckpointInstall())){
                    check(std::chrono::steady_clock::now()<limit);std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                check(*confirmed==Q::Status::Ok&&durable.readyForAdmission()&&durable.recoveredHead(b));
                check(durable.publishedReceipt(b)==std::optional<Q::Receipt>(head)&&!durable.publishedMetadata(b));
                check(!durable.publishedReceipt(fake)&&!durable.recoveredHead(fake));
                check(!durable.ioMetrics().flushes&&!durable.ioMetrics().renames);
                // Durable readiness alone still cannot open either gameplay or NP.
                check(!runtime.interactive()&&!runtime.bundle()&&!runtime.authorityWorld()&&!runtime.initialStepReady());
                check(!runtime.step(clock.nextNative(),events).stepped&&clock.tick()==0&&world.tick()==0);
            }
            check(!Q::fs::exists(dest/"5.record"));
            for(int n=1;n<=4;++n)for(auto suffix:{".record",".commit",".manifest"}){
                auto name=std::to_string(n)+suffix;check(read(dir/name)==read(dest/name));
            }
            std::cout<<"R3_DORMANT_CASE "<<variant<<" checks="<<checks<<" result="<<int(result)<<" no_live_admission\n";
        }
        std::cout<<"R3_DORMANT_NATIVE_PORTABLE_PASS "<<checks<<" checks; actual archived Tx4, original root and stamp; existing J1 CAS/Box2D, PortableMock render; no UE/NP admission\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
