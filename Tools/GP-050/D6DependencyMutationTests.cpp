// GP050 D6: product raster + real J1/Box2D/F5, portable render.
// Synthetic Vault11 catalogue/clip only; NOT actual AST input/montage/MP acceptance.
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
#include "WorldField/Traversal/NativeVaultDependency32.h"
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
namespace W=D::wire;namespace C=D::terrain::j3;namespace TW=C::traversalwire;
namespace V=F::traversal32::vault11;namespace G=pwg::gp050;namespace Q=A::f5;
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
static std::optional<TerrainTargetDescriptor> corner(const BoundFieldTraversal& frame,double x,double z,int side){
 std::optional<TerrainTargetDescriptor> out;
 for(const auto& owner:frame.lease()->source->owners){
  const auto contour=frame.lease()->finalRoot->derived(owner.key);CHECK(contour);
  for(const auto& run:contour->runs)for(uint64_t u:{uint64_t(0),ParameterOne}){
   if(run.direction!=2)continue;
   TerrainTargetDescriptor d{frame.lease()->id,J::FeatureKey{frame.lease()->id.content.request.fieldEpoch,owner.key,contour->dependencies,run.a,run.direction,frame.lease()->id.content.origin.revision},run,u};
   const auto e=frame.resolve(d);
   if(e.status==Availability::Valid&&e.anchor.x==x&&e.anchor.z==z&&frame.convexGripCorner(d,side)==LedgeStatus::Ready){
    CHECK(!out);out=d;
   }
  }
 }
 return out;
}
int main(int argc,char** argv){
 CHECK(argc==2||(argc==3&&std::string(argv[2])=="--owners"));const bool owners=argc==3;auto parent=Q::fs::absolute(argv[1]).lexically_normal();
 CHECK(!Q::fs::exists(parent)&&Q::fs::create_directory(parent));
 const auto access=PWGv3Persistence::Access::ServerInternal;
 using namespace std::chrono;
 const auto mode=owners?W::TraversalReceipt::Version2Owners:W::TraversalReceipt::Version1;
 constexpr auto tp=W::transport::Profile::Scaled;
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(int kind=0;kind<3;++kind){
  if(owners&&kind==2)continue;
  const bool ledge=kind==2;
  const char* name=kind==0?"landing":kind==1?"back_clearance":"new_edge";
  std::cout<<"START "<<side<<" "<<name<<std::endl;
  auto dir=parent/(std::to_string(side)+"-"+name);CHECK(Q::fs::create_directory(dir));
  A::j3wire::Identity id;id.config.world=17;id.config.generatorVersion=1;id.config.generatorHash=F::visual::ShowcaseGeneratorHash;id.config.seed=847;
  id.fieldEpoch=1;id.domainEpoch=1;id.origin={{0,0},1,2};
  id.registry=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
  auto active=A::scaledfixture::SelectFixture(id.config,side);CHECK(active);id.active=*active;id.generalizedMaterials=true;CHECK(id.valid());
  const int cm=int(id.config.cellCmNumerator);auto chunks=F::visual::showcase::chunks(id.config,*id.registry,1,id.active,uint16_t(20/cm),uint16_t(10/cm),uint16_t(120/cm));CHECK(chunks.size()==16);
  F::Key column{0,0};const auto& ch=*chunks.at(column);std::vector<F::MaterialId> cells(size_t(side)*side);
  for(int z=0;z<side;++z)for(int x=0;x<side;++x)cells[size_t(z)*side+x]=(x*cm>=400&&x*cm<(ledge?600:450)&&z*cm>=30&&z*cm<(ledge?240:120))?42:ch.at(uint16_t(x),uint16_t(z));
  auto changed=F::Chunk::create(ch.stamp(),side,std::move(cells),*id.registry);CHECK(changed);chunks[column]=std::move(changed);
  auto owner=A::J1FieldOwner::create(id.config,id.registry,std::move(chunks),1,[](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,id.active);CHECK(owner);
  auto anchor=owner->diagnosticRoot();auto* fieldOwner=owner.get();
  Q::AsyncCommitGate durable(dir,policy,id,anchor,90);CHECK(durable.startNew(access,anchor)==Q::Status::Ok);
  D::World world(1);D::Key p1{1,1},p2{1,2};
  CHECK(world.capsule(p1,ledge?D::XZ{675,165}:D::XZ{510,126},30,86,80)&&world.capsule(p2,{-240,126},30,86,80));CHECK(world.setPawn(p1)&&world.setPawn(p2));
  const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
  std::shared_ptr<const C::ObjectAdmission> objectContract;
  if(owners){auto objects=C::authoredNativeBodyAdmission32(17,1,roster);CHECK(objects&&objects->objects.size()==2);objectContract=std::make_shared<const C::ObjectAdmission>(std::move(*objects));for(const auto& spec:C::AuthoredNativeBoxes32)CHECK(world.box({1,spec.id},spec.center,spec.half,spec.mass,false,.25f));}
  D::Session session(world,1,{p1,p2});D::Coordinator clock(session,1,1);
  auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),id.active);
  D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),anchor,[&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),id.active);},A::scaledfixture::FixtureLimits(id.active),id.active,&durable);
  auto until=steady_clock::now()+seconds(60);
  auto pump=[&](){CHECK(steady_clock::now()<until);auto s=runtime.pump();CHECK(runtime.healthy()&&(s==J::Code::Ok||s==J::Code::Pending||s==J::Code::NotReady));};
  CHECK(runtime.begin(1,1,id.origin));while(!runtime.initialReady()){pump();std::this_thread::sleep_for(milliseconds(1));}
  CHECK(runtime.attach(clock));std::vector<D::Event> events;
  while(!runtime.interactive()){pump();if(runtime.initialStepReady()){auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&runtime.healthy());}std::this_thread::sleep_for(milliseconds(1));}
  const auto oldBundle=runtime.bundle();const auto b=oldBundle->bound;CHECK(b->finalRoot->transaction()==1);
  Scope scope{17,1,1,1};CapsuleProfile cap{6,30,86,.01};FeatureCoverage coverage{{180,-300},{950,500}};
  auto makeField=[&](const J::BoundLease& lease,uint64_t tick){return BoundFieldTraversal::build({scope,tick,6,lease->id.content.job,true},lease,lease,tick,coverage,[](const F::Material& m){return uint64_t(m.traversal);});};
  auto f=makeField(b,clock.tick());CHECK(f);
  auto front=corner(*f,ledge?600.:450.,ledge?240.:120.,1);CHECK(front);
  const auto closure=C::GeometryClosure::deriveVerified(b,id.active);CHECK(closure);
  TW::Dependencies index(mode);
  TW::Definition def;
  std::optional<C::TerrainActionDependency> offer;
  std::optional<W::ActionDependency> dep;
  std::optional<W::Bytes> offerBytes;
  std::optional<V::Geometry> measured;
  if(!ledge){
   const Vec2 center{510,116};
   measured=V::measure(*f,*front,center,cap,55.,85.);
   CHECK(measured&&measured->terminal.descriptor);
   auto& a=def.action;
   a.id=23;a.revision=10;a.asset=11;a.assetRevision=11;a.profile=6;a.length=10.;a.velocitySpace=RootVelocitySpace::World;
   a.modes.fill(DriveMode::Supported);a.supportRoles.fill(Role::Landing);a.limits.fill({600.,235440.,20.,12.});
   def.required.fill(V::Roles);
   offer=V::dependency(*f,*front,center,cap,55.,85.,def,1,clock.tick()+1,clock.tick()+301);
   CHECK(offer);
   dep=(V::verify)(*offer,*closure,*f,center,cap,55.,85.,def);CHECK(dep);
   offerBytes=TW::encode(*offer,mode);CHECK(offerBytes);
   CHECK(index.admit(*offerBytes,roster,*closure,def)==TW::Admission::Accepted);
   CHECK(index.admit(*offerBytes,roster,*closure,def)==TW::Admission::Duplicate);
   std::cout<<"PRE vault landing "<<measured->terminal.floor.x<<","<<measured->terminal.floor.z<<std::endl;
  }else{
   CHECK(!corner(*f,570.,240.,1)&&!corner(*f,580.,240.,1));
  }
  D::topology::Registry ledger;ledger.bodies={p1,p2};
  if(owners)for(const auto& o:objectContract->objects){ledger.bodies.push_back(o.owner.key);ledger.objectOwners.push_back(o.owner);}
  auto capture=[&](){
   ledger.terrain=*runtime.nativeCommittedKeys();ledger.members.clear();
   for(const auto& u:clock.lastUsed()){
    const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
    ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
   }
   return runtime.capture(ledger,1,mode);
  };
  auto resolver=[&](const W::GeometryStamp& stamp,const D::topology::Member& m,uint64_t tick,const W::ActionStamp& action){return index.resolve(stamp,m,tick,action);};
  C::ClientDomain ap(1,{},W::Profile::Legacy,W::Profile::Legacy,tp,mode,mode,resolver,objectContract);
  C::InstalledField installed{closure,b->finalRoot,b,C::FieldInstall::Snapshot};
  auto packet=capture();CHECK(packet);auto initialBytes=W::encode(*packet,W::Profile::Legacy,tp,mode);CHECK(initialBytes);
  CHECK(ap.receive(*initialBytes,roster,installed)==C::Receive::Reseeded);
  auto motor=[&](){
   CHECK(dep&&offer&&offer->targets[unsigned(Role::Landing)]);
   const auto current=makeField(b,clock.tick());CHECK(current);
   auto next=current->nextSameLease(b,b,clock.tick()+1);CHECK(next);
   auto v=next->view();
   const auto physical=world.pose(p1).p;const Vec2 center{physical.x,physical.z};
   IndexedProvider provider(next->geometry().features(),[&](const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& view){
    const auto clear=sweepCapsulePath(view,cap,{{center,0},{center,0}},next->geometry(),1);
    return Clearance{clear.evidence.status,view.tick,view.receipt};
   });
   auto old=world.traversalAction(p1);
   ActionStep action;
   if(old){auto clip=old->clip;++clip.simTick;clip.position+=1./60.;
     action=advanceAction(*old,v,Phase::Approach,false,clip,provider,[](const ClipSample&,const ClipSample&,const Decision&,Vec2& vel){vel={0,0};return true;});
   }else{ClipSample clip{scope,1,11,11,1,0,v.tick,0.,10.,1.,0.,ClipPhase::Playing};action=beginAction(dep->plan,dep->definition,clip,v,provider);}
   CHECK(action.status==ActionStatus::Ready&&action.drive.status==DriveStatus::Ready);
   const auto support=runtime.support(offer->targets[unsigned(Role::Landing)]->feature,runtime.bundle());CHECK(support);
   const auto cmd=action.drive.command;
   auto local=D::cm(b2Body_GetLocalPoint(world.nativeBody(*support),D::meters({float(cmd.anchor.x),float(cmd.anchor.z)})));
   D::AcceptedTraversalFrame frame{action.next,D::NativeTraversalDrive{cmd,*support,local}};
   CHECK(D::validAcceptedTraversal(frame,p1,v.tick));return frame;
  };
  auto stepFrame=[&](){
   std::optional<D::AcceptedTraversalFrame> frame;
   if(!ledge&&runtime.bundle()&&runtime.bundle()->bound==b)frame=motor();
   CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,frame})==D::SubmitResult::Accepted);
   CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
   auto s=runtime.step(clock.nextNative(),events);CHECK(s.stepped&&runtime.healthy());return s;
  };
  if(!ledge){
   auto start=motor();
   CHECK(ap.advance({p1,0,0,false,start},roster,installed));
   CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,start})==D::SubmitResult::Accepted);
   CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
   CHECK(runtime.step(clock.nextNative(),events).stepped&&world.traversalAction(p1));
  }
  G::RequestIdentity<> adapter(17,1,"session-1",1);G::IntentQueue<> queue;
  G::ValidatedIntent intent;intent.key={2,"connection-2",1,1,"session-1",1};intent.world=17;intent.fieldEpoch=1;intent.baseTx=1;intent.acceptedTick=clock.tick();
  CHECK(adapter.bind(G::scopeOf(intent.key)));
  const double aimX=kind==0?315.:kind==1?405.:595.,aimZ=kind==0?25.:kind==1?115.:235.;
  auto cell=A::addressFromLocalCm(id.config,id.origin,aimX,aimZ);CHECK(cell);intent.target.cell=*cell;
  intent.target.offsetXmm=uint16_t(std::fmod(aimX,double(cm))*10);intent.target.offsetZmm=uint16_t(std::fmod(aimZ,double(cm))*10);
  auto admission=adapter.admitValidated(intent,intent.key);CHECK(admission.execute&&queue.push(intent,admission));
  auto prep=queue.prepare(b->finalRoot,id.active);CHECK(prep.code==G::RasterCode::Ready&&prep.request&&!prep.request->cells.empty());
  const auto req=admission.outcome.j1;CHECK(adapter.beginDurable(G::keyOf(intent.key),req));
  auto meta=adapter.durableMetadata(G::keyOf(intent.key),req);CHECK(meta&&durable.setRequestMetadata(*meta));
  CHECK(runtime.submit(*prep.request).code==J::Code::Pending);
  D::terrain::JointStep result;
  do{pump();result=stepFrame();std::this_thread::sleep_for(milliseconds(2));}while(!result.committed);
  CHECK(result.grips.empty()&&result.nativeGrips.empty()&&!world.traversalAction(p1));
  CHECK(std::none_of(clock.lastUsed().begin(),clock.lastUsed().end(),[](const auto& u){return bool(u.input.traversal);}));
  while(!runtime.interactive()){pump();if(runtime.interactive())break;auto step=runtime.step(clock.nextNative(),events);CHECK(step.stepped&&!world.traversalAction(p1));std::this_thread::sleep_for(milliseconds(2));}
  const auto final=runtime.bundle()->bound;CHECK(final->id.content.nextTx==2);
  const auto nextField=makeField(final,clock.tick());CHECK(nextField);
  const auto nextClosure=C::GeometryClosure::deriveVerified(final,id.active);CHECK(nextClosure);
  CHECK(nextField->resolve(*front).status!=Availability::Valid);
  if(!ledge){
   CHECK(!C::bindTerrainAction(*offer,def.action,def.required,def.grips,*nextClosure));
   CHECK(!index.canonicalStart(nextClosure->stamp(),packet->seed.members.front(),offer->start));
   auto nowFront=corner(*nextField,450.,120.,1);CHECK(nowFront);
   const auto after=V::measure(*nextField,*nowFront,{510,116},cap,55.,85.);
   CHECK(!after);
   if(kind==0)CHECK(nextField->geometry().interior({315,29},nextField->view())==Interior::Air);
   else CHECK(nextField->geometry().interior({405,119},nextField->view())==Interior::Air);
  }else{
   const LedgeProfile profile{{6,1,65,0,.99,{0,1}},cap,75,75,1};
   auto q=nextField->ledges(profile,{575,240},{675,165});
   CHECK(q.status==LedgeStatus::Ready);
   auto found=std::find_if(q.targets.begin(),q.targets.end(),[](const auto& t){return t.anchor.x<600.&&t.anchor.x>=560.&&t.anchor.z==240.;});
   CHECK(found!=q.targets.end());
   CHECK(!corner(*f,found->anchor.x,found->anchor.z,1));
   CHECK(nextField->convexGripCorner(found->descriptor,1)==LedgeStatus::Ready&&found->descriptor.activation==final->id);
   std::cout<<"NEW_EDGE "<<found->anchor.x<<","<<found->anchor.z<<std::endl;
  }
  auto retained=fieldOwner->submit(*prep.request);
  CHECK(adapter.publish(G::keyOf(intent.key),req,retained,final,durable,0));
  const auto dup=adapter.admitValidated(intent,intent.key);
  CHECK(!dup.execute&&dup.outcome.status==G::RequestStatus::Success&&dup.outcome.activation==final->id&&dup.outcome.cost==0);
  CHECK(dup.outcome.receipt==durable.publishedReceipt(final)&&adapter.requestHighwater()==1);
  auto finalPacket=capture();CHECK(finalPacket);
  if(owners){CHECK(finalPacket->seed.bodies.size()==4&&finalPacket->seed.objectOwners==ledger.objectOwners);for(const auto& o:objectContract->objects)CHECK(world.bindingValid(o.owner.key));}auto finalBytes=W::encode(*finalPacket,W::Profile::Legacy,tp,mode);CHECK(finalBytes);
  CHECK(ap.receive(*finalBytes,roster,installed)==C::Receive::WaitingGeometry&&!ap.ready());
  C::InstalledField installed2{nextClosure,final->finalRoot,final,C::FieldInstall::Delta};
  CHECK(ap.receive(*finalBytes,roster,installed2)==C::Receive::Reseeded&&ap.ready());
  CHECK(!ap.receipt()->members.front().action);
  CHECK(!ap.restoreLocal(packet->seed.frame,closure->stamp(),roster,installed2));
  const auto tick=ap.receipt()->frame;
  auto predict=[&](){
    CHECK(ap.advance({p1,0,0,false},roster,installed2));
    CHECK(ap.advance({p1,0,0,false},roster,installed2));
    return W::encode({finalPacket->geometry,*ap.receipt(),{}},W::Profile::Legacy,tp,mode);
  };
  auto replay1=predict();CHECK(replay1);
  CHECK(ap.restoreLocal(tick,nextClosure->stamp(),roster,installed2));
  auto replay2=predict();CHECK(replay2&&replay1==replay2);
  CHECK(!ap.receipt()->members.front().action&&runtime.bundle()->bound==final&&adapter.requestHighwater()==1);
  std::cout<<"PASS D6 "<<(owners?"NP10 ":"NP9 ")<<side<<" "<<name<<" cells="<<prep.request->cells.size()<<" tx=2 replay=exact duplicate=no_execution"<<std::endl;
 }
}
