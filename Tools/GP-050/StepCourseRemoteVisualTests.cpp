// CP133: scoped remote presentation from actual native authority + local geometry.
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
 size_t plans=0,frames=0,rejected=0,floorHits=0;
 for(int i=0;i<320;++i){
  float v=i<30?0.f:145.f;
  CHECK(clock.submit(clock.nextNative(),{p1,-v,0,v!=0})==D::SubmitResult::Accepted);
  CHECK(clock.submit(clock.nextNative(),{p2,v,0,v!=0})==D::SubmitResult::Accepted);
  CHECK(runtime.step(clock.nextNative(),events).stepped);
  D::topology::Registry ledger;ledger.bodies={p1,p2};ledger.terrain=*runtime.nativeCommittedKeys();
  for(const auto& u:clock.lastUsed())ledger.members.push_back({u.input.pawn==p1?1u:2u,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
  auto p=runtime.capture(ledger,1,mode);CHECK(p&&p->steps);
  auto bytes=W::encode(*p,W::Profile::Legacy,tp,mode);CHECK(bytes);
  auto result=ap.receive(*bytes,roster,installed);CHECK(result==C::Receive::Reseeded||result==C::Receive::Reused||result==C::Receive::Restored);
  CHECK(ap.alignExact(*bytes,roster,installed));
  CHECK(ap.confirmExact(*bytes,roster,installed));
  auto current=ap.gameplay(roster,installed);CHECK(current);
  auto steps=ap.currentSteps(*current,roster,installed);CHECK(steps&&steps->plans==p->steps->plans);
  const auto native=world.continuousFootPlan(p2);
  if(native){
   auto remote=runtime.capture(ledger,2,mode);CHECK(remote&&remote->steps);
   auto remoteBytes=W::encode(*remote,W::Profile::Legacy,tp,mode);CHECK(remoteBytes);
   auto packet=W::decode(*remoteBytes,W::Profile::Legacy,tp,mode,resolver);CHECK(packet);
   const auto center=world.pose(p2).p;
   const auto visual=ap.remoteStepVisual(*packet,2,1,center,roster,installed);
   CHECK(visual&&visual->pawn==p2&&visual->frame==p->seed.frame);
   CHECK(visual->plan.stance==native->stance&&visual->plan.other==native->other);
   CHECK(std::abs(visual->plan.progress-native->progress)<.0001f);
   float z=0;D::Key surface{};
   if(ap.remoteStepFloor(*visual,visual->plan.stancePoint.x,z,surface,roster,installed)){
    CHECK(surface==visual->plan.stance&&std::abs(z-visual->plan.stancePoint.z)<1.01f);++floorHits;
   }
   CHECK(!ap.remoteStepVisual(*packet,2,2,center,roster,installed));
   CHECK(!ap.remoteStepVisual(*packet,1,1,center,roster,installed));
   CHECK(!ap.remoteStepVisual(*packet,2,1,{center.x+21,center.z},roster,installed));
   CHECK(!ap.remoteStepVisual(*packet,2,1,{center.x,center.z+13},roster,installed));
   auto bad=*packet;bad.steps->geometryRevision++;CHECK(!ap.remoteStepVisual(bad,2,1,center,roster,installed));
   bad=*packet;bad.seed.segments.front().key.id=bad.seed.high+1;CHECK(!ap.remoteStepVisual(bad,2,1,center,roster,installed));
   bad=*packet;bad.seed.frame+=31;bad.steps->frame+=31;CHECK(!ap.remoteStepVisual(bad,2,1,center,roster,installed));
   auto stale=*visual;stale.geometry++;CHECK(!ap.remoteStepFloor(stale,center.x,z,surface,roster,installed));
   CHECK(!ap.remoteStepFloor(*visual,center.x+151,z,surface,roster,installed));
   CHECK(ap.gameplay(roster,installed)==current&&ap.currentSteps(*current,roster,installed)->plans==steps->plans);
   rejected+=9;++plans;
  }
  ++frames;
 }
 CHECK(plans>0&&floorHits>0);std::cout<<"CP133 REMOTE_VISUAL PASS side="<<side<<" frames="<<frames<<" native_plans="<<plans<<" floor_hits="<<floorHits<<" rejected="<<rejected<<" UE=NOT_RUN\n";
 return 0;
}
int main(){return run(128)||run(256);}
