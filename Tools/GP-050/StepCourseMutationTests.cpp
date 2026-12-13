// CP134: actual portable field mutation, NP11 cutover and exact replay; no Unreal network claim.
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/GP050/StepCourse.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include <iostream>
#include <thread>
#include <cstdlib>
namespace F=pwg::field; namespace A=F::a2; namespace J=pwg::j1;
namespace D=d32; namespace W=D::wire; namespace C=D::terrain::j3;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
int run(uint16_t side){
 using namespace std::chrono;
 F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;
 auto selected=A::scaledfixture::SelectFixture(cfg,side);CHECK(selected);const auto active=*selected;const auto scale=10/cfg.cellCmNumerator;
 auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
 auto chunks=A::j1prep::fixture(cfg,*reg,1,2*scale,scale,7,42,active);CHECK(pwg::gp050::stepcourse::Prepare(cfg,*reg,chunks));
 auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,active);CHECK(owner);
 auto anchor=owner->diagnosticRoot();
 D::World world(1,4,16*1024*1024,121,true);D::Key p1{1,1},p2{1,2};
 CHECK(world.capsule(p1,{-400,126},30,86,80)&&world.capsule(p2,{400,126},30,86,80));CHECK(world.setPawn(p1)&&world.setPawn(p2));
 D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
 auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),active);
 D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,[&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),active);},A::scaledfixture::FixtureLimits(active),active);
 auto until=steady_clock::now()+seconds(30);
 auto pump=[&](){CHECK(steady_clock::now()<until);auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
 CHECK(runtime.begin(1,1,{{0,0},1,2}));while(!runtime.initialReady()){pump();std::this_thread::sleep_for(milliseconds(1));}
 CHECK(runtime.attach(clock));std::vector<D::Event> events;
 while(!runtime.interactive()){pump();if(runtime.initialStepReady()){auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}std::this_thread::sleep_for(milliseconds(1));}
 auto b=runtime.bundle()->bound;auto closure=C::GeometryClosure::deriveVerified(b,active);CHECK(closure);
 const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
 constexpr auto mode=W::TraversalReceipt::Version3Steps;
 constexpr auto tp=W::transport::Profile::Scaled;
 C::traversalwire::Dependencies index(mode);
 auto resolver=[&](const W::GeometryStamp& stamp,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return index.resolve(stamp,m,tick,action);};
 C::ClientDomain ap(1,{},W::Profile::Legacy,W::Profile::Legacy,tp,mode,mode,resolver);
 C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
 // Capture an active native remote stance, then remove the exact supporting
 // canonical cell through the ordinary JointRuntime field owner.
 std::optional<W::Packet> oldRemote;std::optional<C::ClientDomain::RemoteStepVisual> oldView;
 auto step=[&](float v){
    CHECK(clock.submit(clock.nextNative(),{p1,-v,0,v!=0})==D::SubmitResult::Accepted);
    CHECK(clock.submit(clock.nextNative(),{p2,v,0,v!=0})==D::SubmitResult::Accepted);
    auto result=runtime.step(clock.nextNative(),events);CHECK(result.stepped&&runtime.healthy());return result;
 };
 auto capture=[&](uint64_t player){
    D::topology::Registry ledger;ledger.bodies={p1,p2};ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed())ledger.members.push_back({u.input.pawn==p1?1u:2u,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    auto p=runtime.capture(ledger,player,mode);CHECK(p&&p->steps);return *p;
 };
 for(int i=0;i<320&&!oldView;++i){
    step(i<30?0.f:145.f);
    auto p=capture(1);auto bytes=W::encode(p,W::Profile::Legacy,tp,mode);CHECK(bytes);
    auto received=ap.receive(*bytes,roster,installed);
    CHECK(received==C::Receive::Reseeded||received==C::Receive::Reused||received==C::Receive::Restored);
    CHECK(ap.alignExact(*bytes,roster,installed));CHECK(ap.confirmExact(*bytes,roster,installed));
    if(world.continuousFootPlan(p2)){
       oldRemote=capture(2);oldView=ap.remoteStepVisual(*oldRemote,2,1,world.pose(p2).p,roster,installed);
    }
 }
 CHECK(oldView&&oldRemote);
 const auto point=oldView->plan.stancePoint;
 const auto address=A::addressFromLocalCm(cfg,b->id.content.origin,point.x,point.z-.1f);CHECK(address);
 const auto ch=b->finalRoot->chunks().at(address->chunk);const auto mat=ch->at(address->x,address->z);
 CHECK(mat&&reg->find(mat)->solid);
 J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=2;
 req.intentTick=clock.tick();req.baseTransaction=1;req.cells.push_back({*address,ch->stamp(),mat});
 CHECK(runtime.submit(req).code==J::Code::Pending);
 until=steady_clock::now()+seconds(30);
 D::terrain::JointStep update;
 do{pump();update=step(0);std::this_thread::sleep_for(milliseconds(1));}while(!update.committed);
 while(!runtime.interactive()){pump();if(!runtime.interactive())step(0);}
 const auto final=runtime.bundle()->bound;CHECK(final->id.content.nextTx==2);
 CHECK(final->finalRoot->chunks().at(address->chunk)->at(address->x,address->z)==0);
 const auto nextClosure=C::GeometryClosure::deriveVerified(final,active);CHECK(nextClosure);
 auto packet=capture(1);auto bytes=W::encode(packet,W::Profile::Legacy,tp,mode);CHECK(bytes);
 CHECK(ap.receive(*bytes,roster,installed)==C::Receive::WaitingGeometry&&!ap.ready());
 float z=0;D::Key surface{};
 CHECK(!ap.remoteStepFloor(*oldView,point.x,z,surface,roster,installed));
 C::InstalledField installed2{nextClosure,final->finalRoot,final,C::FieldInstall::Delta};
 CHECK(ap.receive(*bytes,roster,installed2)==C::Receive::Reseeded&&ap.ready());
 CHECK(!ap.remoteStepVisual(*oldRemote,2,1,oldView->center,roster,installed2));
 CHECK(!ap.remoteStepFloor(*oldView,point.x,z,surface,roster,installed2));
 CHECK(!ap.restoreLocal(oldRemote->seed.frame,closure->stamp(),roster,installed2));
 const auto frame=ap.receipt()->frame;
 auto predict=[&](){
    CHECK(ap.advance({p1,-145,0,true},roster,installed2));
    CHECK(ap.advance({p1,-145,0,true},roster,installed2));
    auto next=ap.gameplay(roster,installed2);CHECK(next);
    auto sidecar=ap.currentSteps(*next,roster,installed2);CHECK(sidecar);
    W::Packet out{packet.geometry,*next,{},*sidecar};
    return W::encode(out,W::Profile::Legacy,tp,mode);
 };
 auto first=predict();CHECK(first);
 CHECK(ap.restoreLocal(frame,nextClosure->stamp(),roster,installed2));
 auto second=predict();CHECK(second&&first==second);
 std::cout<<"CP134 NP11 CUTOVER PASS side="<<side<<" tx=2 stale_remote_rejected=3 replay_bytes="<<first->size()<<" UE=NOT_RUN\n";
 return 0;
}
int main(){return run(128)||run(256);}
