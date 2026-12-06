#include "Physics2D/GP020Terrain/J3AttachedFixture32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1RenderOwner.h"
#include "Physics2D/GP020HybridPendulum/Presentation32.h"
#include "Physics2D/GP020Terrain/J3NPCompact32.h"
#include <iostream>
#include <thread>
#include <stdexcept>
using namespace d32;
namespace F=pwg::field; namespace J=pwg::j1; namespace T=d32::terrain; namespace C=T::j3; namespace A=F::a2;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
class MockRender final:public A::J1RenderOwner::Backend {
    uint64_t frame=0;
public:
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    A::J1RenderOwner::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<A::J1RenderOwner::Batch>()};}
    J::Code pollUpload(A::J1RenderOwner::Batch&)override{return J::Code::Ok;}
    J::Code submitVisibility(A::J1RenderOwner::Batch&,A::J1RenderOwner::Batch*,uint64_t& submitted)override{submitted=++frame;return J::Code::Ok;}
    J::Code pollVisibility(A::J1RenderOwner::Batch&)override{return J::Code::Ok;}
    J::Code beginRetire(A::J1RenderOwner::Batch&)override{return J::Code::Ok;}
    J::Code pollRetired(A::J1RenderOwner::Batch&)override{return J::Code::Ok;}
};
int main(){
 try{
    F::Config cfg;cfg.world=77;cfg.generatorVersion=1;cfg.generatorHash=0x4a314632;cfg.seed=847;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    require(bool(reg),"registry");C::AttachedFixtureSpec spec;
    auto chunks=C::authoredAttachedChunks(cfg,*reg,1,spec);
    auto field=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[](std::function<void()> f){std::thread(std::move(f)).detach();return true;},true);
    require(bool(field),"field");auto initial=field->diagnosticRoot();
    World w(1);
    C::Roster roster={C::Participant{256,2,{1,1},30,86,80},C::Participant{257,2,{1,2},30,86,80}};
    require(w.capsule({1,1},{-440,126},30,86,80)&&w.capsule({1,2},{-240,126},30,86,80)&&w.setPawn({1,1})&&w.setPawn({1,2}),"capsules");
    auto rt=std::make_unique<T::JointRuntime>(std::move(field),std::make_unique<A::J1RenderOwner>(std::make_unique<MockRender>()),initial,[](const J::ContentView& c){return T::digest::validateContent(c);});
    auto await=[&](auto pred,const char* why){for(int i=0;i<2000;++i){rt->pump();require(rt->healthy(),"runtime unhealthy");if(pred())return;std::this_thread::sleep_for(std::chrono::milliseconds(2));}throw std::runtime_error(why);};
    require(rt->begin(1,1,{{0,0},1,2}),"begin");
    await([&]{return rt->initialReady();},"initial preparation");
    auto authored=C::authoredAttachedFixture(rt->initialContent(),spec,roster);
    require(bool(authored)&&C::stageAuthoredAttached(w,*authored,roster),"actual native stage");
    Session session(w,1,{{1,1},{1,2}});Coordinator clock(session,1,100);
    // Keep runtime alive only while its referenced owner exists.
    struct Reset {std::unique_ptr<T::JointRuntime>& p;~Reset(){p.reset();}} reset{rt};
    require(rt->attach(clock)&&rt->reserveAttached(authored->unbound,roster,wire::Profile::Attached,wire::Profile::Attached),"reserve");
    std::vector<Event> ev;
    auto tick=[&](bool inject=false){auto x=rt->step(clock.nextNative(),ev,nullptr,nullptr,inject);require(x.stepped&&rt->healthy(),"native tick");return x;};
    require(tick().committed,"initial CAS");
    await([&]{return rt->attachedDisplayReady();},"initial presentation (mock)");
    auto registry=[&]{topology::Registry a;a.bodies={{1,1},{1,2}};for(auto& r:roster)a.members.push_back({r.player,r.generation,r.capsule,0,{r.capsule,0,0,false},clock.tick()});return a;};
    require(rt->finalizeAttached(registry(),256,roster,ev),"finalize");
    auto original=rt->captureSelected(registry(),256,roster);
    require(bool(original),"original native receipt");
    const auto anchor=original->assembly->anchorFeature;const auto g=original->seed.groups.front();
    auto old=wire::encode(*original,wire::Profile::Attached);require(bool(old),"encode attached");
    wire::Gate gate(wire::Profile::Attached);require(gate.commit(*old,*original,wire::Admission::RequiresReseed),"initial gate");
    auto admitted=std::make_shared<const C::AttachedAdmission>(*rt->selectedAttached());
    C::FixedProfile profile({77,1,1,256,2,0,0},admitted,wire::Profile::Attached,wire::Profile::Attached);
    auto oldBundle=rt->bundle();auto oldClosure=C::GeometryClosure::deriveVerified(oldBundle->bound);
    require(bool(oldClosure),"initial closure");
    C::ClientDomain client(256,admitted,wire::Profile::Attached,wire::Profile::Attached);
    C::InstalledField first{oldClosure,oldBundle->bound->finalRoot,oldBundle->bound,C::FieldInstall::Snapshot};
    require(client.receive(*old,roster,first)==C::Receive::Reseeded,"client initial real reconstruction");
    auto initialZ=w.pose(g.bodies[2]).p.z;
    // Force failure AFTER the actual mount removal inside the real transaction;
    // prior field and exact native bindings must survive pre-CAS rollback.
    require(rt->submitAnchorLoss(256,1,clock.tick()).code==J::Code::Pending,"submit rollback");
    await([&]{return rt->readyForCommit();},"rollback candidate");
    auto rejected=tick(true);require(!rejected.committed&&w.bindingValid(g.bodies[0])&&w.bindingValid(g.joints[0])&&w.bindingValid(anchor)&&!rt->detached()&&rt->bundle()->bound->id.content.nextTx==1,"preCAS rollback");
    await([&]{return rt->interactive();},"old presentation");
    require(rt->submitAnchorLoss(256,1,clock.tick()).code==J::Code::Pending,"submit actual");
    await([&]{return rt->readyForCommit();},"actual candidate");
    require(tick().committed&&rt->detached(),"actual CAS");
    await([&]{return rt->interactive();},"detached presentation (mock)");
    require(!w.valid(anchor)&&!w.valid(g.bodies[0])&&!w.valid(g.joints[0])&&w.bindingValid(g.bodies[1])&&w.bindingValid(g.bodies[2])&&w.bindingValid(g.joints[1]),"native topology");
    for(int i=0;i<20;++i)tick();
    auto p=rt->captureSelected(registry(),256,roster);
    require(bool(p)&&p->seed.groups.front().kind==topology::Assembly::DetachedHybridPendulum,"detached receipt");
    require(initialZ-w.pose(g.bodies[2]).p.z>10&&w.jointErrorCm(g.joints[1])<5,"gravity and retained lower hinge");
    auto bytes=wire::encode(*p,wire::Profile::Attached);require(bool(bytes),"encode detached");
    auto decoded=wire::decode(*bytes,wire::Profile::Attached);require(bool(decoded),"decode detached");
    require(gate.inspect(*bytes,*p)==wire::Admission::RequiresReseed&&gate.commit(*bytes,*p,wire::Admission::RequiresReseed),"one-way gate");
    require(gate.inspect(*old,*original)==wire::Admission::Rejected,"stale attached receipt");
    auto replacement=topology::FrozenDomain::fromAuthority(p->seed);
    require(bool(replacement)&&replacement->binding(g.bodies[1])&&replacement->binding(g.bodies[2])&&replacement->binding(g.joints[1])&&!replacement->binding(g.joints[0]),"client native reconstruction");
    auto bundle=rt->bundle();auto closure=C::GeometryClosure::deriveVerified(bundle->bound);
    require(bool(closure),"detached canonical closure");
    C::InstalledField second{closure,bundle->bound->finalRoot,bundle->bound,C::FieldInstall::Delta};
    require(client.receive(*bytes,roster,first)==C::Receive::WaitingGeometry,"client waits for geometry");
    auto cut=client.prepareCutover(*bytes,roster,closure,C::FieldInstall::Delta);
    require(bool(cut)&&!cut->ready()&&cut->openCutover(roster,second)&&cut->ready(),"client cutover after matching field");
    require(cut->advance({{1,1},0,0,false},roster,second),"client physical prediction");
    auto packed=C::npcompact::pack(*bytes);
    require(bool(packed)&&C::npcompact::unpack(*packed,bytes->size())==bytes,"NP compact round trip");
    const auto& seed=p->seed;
    C::NPStamp np{int32_t(seed.epoch),int32_t(seed.frame),int32_t(seed.revision),int32_t(seed.geometryRevision),int32_t(seed.nativeOrigin),1,true};
    require(bool(profile.decodeNP(*bytes,C::AttachedNP,np,roster)),"NP profile detached receipt");
    auto proj=hybrid::projectCommitted(authored->descriptor,seed,{seed.epoch,seed.frame,seed.revision,seed.geometryRevision,seed.originId,g.id,admitted->binding.generation,admitted->semanticFeature,seed.ownPlayer,seed.nativeOrigin},topology::Assembly::HybridPendulum);
    require(bool(proj),"detached presentation projection");
    require(rt->submitAnchorLoss(256,2,clock.tick()).code!=J::Code::Pending,"duplicate detach");
    std::cout<<"PASS actual Box2D + canonical field CAS, rollback, native detach and falling payload="<<(initialZ-w.pose(g.bodies[2]).p.z)<<" cm, lower hinge error="<<w.jointErrorCm(g.joints[1])<<" cm, wire reseed and stale rejection; renderer PortableMock\n";
    return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
