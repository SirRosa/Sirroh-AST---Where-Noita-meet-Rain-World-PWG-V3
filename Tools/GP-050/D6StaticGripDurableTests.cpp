#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "WorldField/ScaledFixtureA.h"
#pragma warning(push)
#pragma warning(disable:4244)
#include "WorldField/Visual/ShowcaseField.h"
#pragma warning(pop)
#include "WorldField/GP050/IntentQueue.h"
#include "Traversal/BoundFieldTraversal.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace W=A::j3wire;
namespace J=pwg::j1;namespace D=d32;namespace Q=A::f5;
namespace G=pwg::gp050;namespace P=PWGv3Persistence;
using namespace pwg::traversal;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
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
static bool policy(const Q::fs::path& p){
 auto a=::GetFileAttributesW(p.c_str());
 if(a==INVALID_FILE_ATTRIBUTES){auto e=::GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND;}
 return !(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
int main(int argc,char** argv){
 CHECK(argc==2);auto parent=Q::fs::absolute(argv[1]).lexically_normal();
 CHECK(!Q::fs::exists(parent)&&Q::fs::create_directory(parent));
 const auto access=P::Access::ServerInternal;
 using namespace std::chrono;
 // Real product raster + J1 + F5 v2 + Box2D, mock render and synthetic
 // action/clip metadata. Not a claim of actual AST animation or network.
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool near:{false,true}){
  auto dir=parent/(std::to_string(side)+(near?"-near":"-far"));CHECK(Q::fs::create_directory(dir));
  W::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
  id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
  id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
  auto active=A::scaledfixture::SelectFixture(id.config,side);CHECK(active);id.active=*active;id.generalizedMaterials=true;CHECK(id.valid());
  const int cm=int(id.config.cellCmNumerator);auto chunks=F::visual::showcase::chunks(id.config,*id.registry,1,id.active,uint16_t(20/cm),uint16_t(10/cm),uint16_t(120/cm));CHECK(chunks.size()==16);
  // Same isolated static geometry and physical profile at both resolutions.
  F::Key column{0,0};const auto& ch=*chunks.at(column);std::vector<F::MaterialId> cells(size_t(side)*side);
  for(int z=0;z<side;++z)for(int x=0;x<side;++x)cells[size_t(z)*side+x]=(x*cm>=400&&x*cm<600&&z*cm>=30&&z*cm<240)?42:ch.at(uint16_t(x),uint16_t(z));
  auto changed=F::Chunk::create(ch.stamp(),side,std::move(cells),*id.registry);CHECK(changed);chunks[column]=std::move(changed);
  auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,[](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);CHECK(owner);
  auto anchor=owner->diagnosticRoot();auto* fieldOwner=owner.get();
  Q::AsyncCommitGate durable(dir,policy,id,anchor,90);CHECK(durable.startNew(access,anchor)==Q::Status::Ok);
  D::World world(1);D::Key p1{1,1},p2{1,2};
  CHECK(world.capsule(p1,{655,165},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));CHECK(world.setPawn(p1)&&world.setPawn(p2));
  D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
  auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
  D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,[&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},A::scaledfixture::FixtureLimits(id.active),id.active,&durable);
  auto until=steady_clock::now()+seconds(60);
  auto pump=[&](){CHECK(steady_clock::now()<until);auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
  CHECK(runtime.begin(1,1,id.origin));while(!runtime.initialReady()){pump();std::this_thread::sleep_for(milliseconds(1));}
  CHECK(runtime.attach(clock));
  std::vector<D::Event> events;
  while(!runtime.interactive()){pump();if(runtime.initialStepReady()){auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}std::this_thread::sleep_for(milliseconds(1));}
  auto b=runtime.bundle()->bound;CHECK(b->finalRoot->transaction()==1);
  Scope scope{17,1,1,1};CapsuleProfile cap{6,30,86,.01};
  LedgeProfile profile{{6,1,50,0,.99,{0,1}},cap,55,75,1};
  FeatureCoverage coverage{{300,0},{950,500}};
  auto makeField=[&](const J::BoundLease& lease,uint64_t tick){
   return BoundFieldTraversal::build({scope,tick,6,lease->id.content.job,true},lease,lease,tick,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
  };
  auto current=makeField(b,clock.tick());CHECK(current);
  std::optional<TerrainTargetDescriptor> target;
  auto contour=b->finalRoot->derived(column);CHECK(contour);
  for(const auto& run:contour->runs)for(uint64_t u:{uint64_t(0),ParameterOne}){
   if(run.direction!=2)continue;
   TerrainTargetDescriptor desc{b->id,J::FeatureKey{1,column,contour->dependencies,run.a,run.direction,id.origin.revision},run,u};
   auto e=current->resolve(desc);if(e.status!=Availability::Valid||e.anchor.x!=600||e.anchor.z!=240)continue;
   if(current->convexGripCorner(desc,1)!=LedgeStatus::Ready)continue;
   CHECK(!target);target=desc;
  }
  CHECK(target);
  ActionDefinition def;def.id=189;def.revision=10;def.asset=94;def.assetRevision=11;def.profile=6;def.length=10.;
  def.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};def.supportRoles.fill(Role::Front);
  def.limits[0]={600.,235440.,20.,12.};def.limits[1]=def.limits[0];def.gripOffsets[0]={55,-75};def.gripOffsets[1]={55,-75};
  const auto front=bit(Role::Front);
  Plan plan;plan.scope=scope;plan.sequence=1;plan.startTick=clock.tick()+1;plan.expiresTick=plan.startTick+300;plan.profile=6;
  plan.targets[0]=*current->localRef(*target);plan.required={front,front,0,0};plan.grips={0,front,0,0};CHECK(plan.valid());
  auto stepFrame=[&](const D::terrain::StaticGripProfile& pol={}) {
   auto held=world.traversalAction(p1);
   const auto bound=runtime.bundle();
   auto lease=bound?bound->bound:b;
   const auto support=bound?runtime.support(target->feature,bound):runtime.retainedGripSupport(p1,*held,*target);
   CHECK(support);
   auto f=makeField(lease,clock.tick());CHECK(f);auto next=f->nextSameLease(lease,lease,clock.tick()+1);CHECK(next);
   auto v=next->view();
   IndexedProvider provider(next->geometry().features(),[&](const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& view){
     auto pos=world.pose(p1).p;auto sweep=sweepCapsulePath(view,cap,{{{pos.x,pos.z},0},{{655,165},0}},next->geometry(),1);
     return Clearance{sweep.evidence.status,view.tick,view.receipt};
   });
   ActionStep action;
   if(!held){ClipSample clip{scope,plan.sequence,def.asset,def.assetRevision,1,0,v.tick,0.,def.length,1.,0.,ClipPhase::Playing};action=beginAction(plan,def,clip,v,provider);}
   else{auto clip=held->clip;++clip.simTick;clip.position+=1./60.;
     action=advanceAction(*held,v,Phase::Attached,false,clip,provider,[](const ClipSample&,const ClipSample&,const Decision&,Vec2& vel){vel={0,0};return true;});}
   if(action.status!=ActionStatus::Ready||action.drive.status!=DriveStatus::Ready)std::cerr<<"ACTION status="<<int(action.status)<<" drive="<<int(action.drive.status)<<" decision="<<int(action.decision.outcome)<<" tick="<<v.tick<<" pose="<<world.pose(p1).p.x<<","<<world.pose(p1).p.z<<std::endl;
   CHECK(action.status==ActionStatus::Ready&&action.drive.status==DriveStatus::Ready);
   auto cmd=action.drive.command;
   auto local=D::cm(b2Body_GetLocalPoint(world.nativeBody(*support),D::meters({float(cmd.anchor.x),float(cmd.anchor.z)})));
   D::AcceptedTraversalFrame frame{action.next,D::NativeTraversalDrive{cmd,*support,local}};
   CHECK(D::validAcceptedTraversal(frame,p1,v.tick));
   CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,frame})==D::SubmitResult::Accepted);
   CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
   auto result=runtime.step(clock.nextNative(),events,nullptr,nullptr,false,pol);
   CHECK(result.stepped&&runtime.healthy());return result;
  };
  stepFrame();stepFrame();auto held=world.traversalAction(p1);CHECK(held&&held->ticket.active&&held->ticket.phase==Phase::Attached);
  std::cout<<"D6 grip before profile="<<side<<" near="<<near<<" tick="<<clock.tick()<<" center="<<world.pose(p1).p.x<<","<<world.pose(p1).p.z<<std::endl;
  G::RequestIdentity<> adapter(17,1,"session-1",1);G::IntentQueue<> queue;
  G::ValidatedIntent intent;intent.key={2,"connection-2",1,1,"session-1",1};intent.world=17;intent.fieldEpoch=1;intent.baseTx=1;intent.acceptedTick=clock.tick();
  CHECK(adapter.bind(G::scopeOf(intent.key)));
  const double aimX=near?595.:405.,aimZ=235.;
  auto cell=A::addressFromLocalCm(id.config,id.origin,aimX,aimZ);CHECK(cell);intent.target.cell=*cell;
  intent.target.offsetXmm=uint16_t(std::fmod(aimX,double(cm))*10);intent.target.offsetZmm=uint16_t(std::fmod(aimZ,double(cm))*10);
  auto admission=adapter.admitValidated(intent,intent.key);CHECK(admission.execute&&queue.push(intent,admission));
  auto prep=queue.prepare(b->finalRoot,id.active);CHECK(prep.code==G::RasterCode::Ready&&prep.request&&!prep.request->cells.empty());
  const auto req=admission.outcome.j1;CHECK(adapter.beginDurable(G::keyOf(intent.key),req));
  auto meta=adapter.durableMetadata(G::keyOf(intent.key),req);CHECK(meta&&durable.setRequestMetadata(*meta));
  CHECK(runtime.submit(*prep.request).code==J::Code::Pending);
  size_t calls=0;
  D::terrain::StaticGripProfile gripPolicy=[&](D::Key k,const ActionState& a)->std::optional<LedgeProfile>{
    CHECK(k==p1&&a.ticket.active&&a.ticket.phase==Phase::Attached);++calls;return profile;
  };
  D::terrain::JointStep result;
  do{pump();result=stepFrame(gripPolicy);std::this_thread::sleep_for(milliseconds(2));}while(!result.committed);
  CHECK(calls==1&&result.grips.size()==(near?0u:1u));
  if(near){
   CHECK(!world.traversalAction(p1));
  }else{
   CHECK(world.traversalAction(p1));target=result.grips[0].proof.after;
   auto actual=world.traversalAction(p1);
   auto proof=runtime.retainedGripBundle(p1,*actual,*target);CHECK(proof);
   CHECK(proof->bound->id.content.nextTx==2&&!runtime.bundle()&&!runtime.interactive());
   auto forged=*target;forged.parameter=forged.parameter?0:ParameterOne;
   CHECK(!runtime.retainedGripBundle(p1,*actual,forged));
   CHECK(!runtime.retainedGripBundle(p2,*actual,*target));
   b=proof->bound;
   // Continue exact native input during hidden publication; no fresh action.
   stepFrame();CHECK(world.traversalAction(p1)&&world.traversalAction(p1)->ticket.active);
  }
  while(!runtime.interactive()){
    pump();if(runtime.interactive())break;
    if(near){auto next=runtime.step(clock.nextNative(),events);CHECK(next.stepped&&!world.traversalAction(p1));}else stepFrame();
    std::this_thread::sleep_for(milliseconds(2));
  }
  auto final=runtime.bundle()->bound;CHECK(final->id.content.nextTx==2);
  auto l=D::terrain::viewport::layoutFor(final,uint16_t(20/cm),uint16_t(10/cm),uint16_t(120/cm),true);
  CHECK(l&&l->product&&!l->occupied[0]&&l->points[0].z>200.);
  auto receipt=durable.publishedReceipt(final);CHECK(receipt&&receipt->tx==2);
  CHECK(adapter.publish(G::keyOf(intent.key),req,fieldOwner->submit(*prep.request),final,durable,0));
  CHECK(near?!world.traversalAction(p1):bool(world.traversalAction(p1)));
  std::cout<<"D6 PRODUCT "<<(near?"RELEASE":"RETAIN")<<" profile="<<side<<" cells="<<prep.request->cells.size()<<" tx=2 viewport_z="<<l->points[0].z<<" PASS"<<std::endl;
 }
}
