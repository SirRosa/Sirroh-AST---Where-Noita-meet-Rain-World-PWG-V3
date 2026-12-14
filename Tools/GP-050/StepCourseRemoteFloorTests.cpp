// CP138: authenticated floor-only presentation between real step plans; no network or rendered acceptance.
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
 size_t floors=0,plans=0,negatives=0,interpolated=0,held=0,heldAfterAdvance=0,heldNeg=0,descent=0,descentNeg=0;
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
 for(int i=0;i<320;++i){
    step(i<30?0.f:145.f);
    auto p=capture(1);auto bytes=W::encode(p,W::Profile::Legacy,tp,mode);CHECK(bytes);
    auto received=ap.receive(*bytes,roster,installed);
    CHECK(received==C::Receive::Reseeded||received==C::Receive::Reused||received==C::Receive::Restored);
    CHECK(ap.alignExact(*bytes,roster,installed));CHECK(ap.confirmExact(*bytes,roster,installed));
    auto localCenter=world.pose(p1).p;
    const auto H=ap.heldFloorVisual(*bytes,1,1,p1,localCenter,1,roster,installed);
    if(H){
        ++held;
        CHECK(H->player==1&&H->pawn==p1&&H->frame==p.seed.frame&&H->direction==-1.f);
        float hz=0,refz=0;D::Key hk{},refk{};
        CHECK(ap.heldStepFloor(*H,1,localCenter.x,hz,hk,roster,installed));
        CHECK(world.continuousStaticFloor(p1,localCenter.x,refz,refk)&&std::abs(hz-refz)<.01&&hk==refk);
        CHECK(!ap.heldFloorVisual(*bytes,1,1,p1,localCenter,0,roster,installed));
        CHECK(!ap.heldFloorVisual(*bytes,1,1,p1,localCenter,31,roster,installed));
        CHECK(!ap.heldFloorVisual(*bytes,1,2,p1,localCenter,1,roster,installed));
        CHECK(!ap.heldFloorVisual(*bytes,2,1,p2,localCenter,1,roster,installed));
        CHECK(!ap.heldFloorVisual(*bytes,1,1,p2,localCenter,1,roster,installed));
        CHECK(!ap.heldFloorVisual(*bytes,1,1,p1,{localCenter.x+1,localCenter.z},1,roster,installed));
        auto wrong=*H;++wrong.geometry;CHECK(!ap.heldStepFloor(wrong,1,localCenter.x,hz,hk,roster,installed));
        auto altered=*bytes;altered.back()^=1;CHECK(!ap.heldFloorVisual(altered,1,1,p1,localCenter,1,roster,installed));
        heldNeg+=8;
        CHECK(ap.advance({p1,-145.f,0,true},roster,installed));
        CHECK(ap.gameplay(roster,installed)->frame==p.seed.frame+1);
        auto retained=ap.heldFloorVisual(*bytes,1,1,p1,localCenter,2,roster,installed);
        CHECK(retained&&retained->frame==p.seed.frame);
        CHECK(ap.heldStepFloor(*retained,2,localCenter.x,hz,hk,roster,installed));
        CHECK(ap.gameplay(roster,installed)->frame==p.seed.frame+1);
        CHECK(ap.alignExact(*bytes,roster,installed));
        ++heldAfterAdvance;
    }
    auto remote=capture(2);auto center=world.pose(p2).p;
    auto old=ap.remoteStepVisual(remote,2,1,center,roster,installed);
    auto view=ap.remoteStepVisual(remote,2,1,center,roster,installed,true);
    if(old){CHECK(view&&!view->floorOnly&&view->plan.phase==old->plan.phase);++plans;}
    // Exercise plausible displayed interpolation between the actual
    // authoritative capsule and the lower adjacent committed tread.
    // These are synthetic visual positions over real native receipts;
    // not claims of UE animation or actual network cadence.
    float authZ=0;D::Key authKey{};
    if(world.continuousStaticFloor(p2,center.x,authZ,authKey)&&std::abs(center.z-86.f-authZ)<=6.f){
        for(float dx:{-40.f,-30.f,-25.f,25.f,30.f,40.f})for(float dz:{-10.f,-7.f,-4.f,0.f}){
            D::XZ at{center.x+dx,center.z+dz};
            auto v=ap.remoteStepVisual(remote,2,1,at,roster,installed,true);
            if(!v||!v->clearanceOnly)continue;
            CHECK(v->floorOnly&&!v->state.phase&&!v->plan.phase&&v->pawn==p2);
            float floor=0;D::Key key{};
            CHECK(ap.remoteStepFloor(*v,at.x,floor,key,roster,installed));
            CHECK(key!=authKey&&floor<authZ&&at.z-86.f-floor>6.f&&at.z-86.f-floor<=40.5f);
            CHECK(!ap.remoteStepVisual(remote,2,1,at,roster,installed));
            CHECK(!ap.remoteStepVisual(remote,2,2,at,roster,installed,true));
            CHECK(!ap.remoteStepVisual(remote,2,1,{center.x+100,at.z},roster,installed,true));
            CHECK(!ap.remoteStepVisual(remote,2,1,{at.x,center.z+13},roster,installed,true));
            auto wrong=*v;++wrong.geometry;CHECK(!ap.remoteStepFloor(wrong,at.x,floor,key,roster,installed));
            auto jumping=remote;for(auto& m:jumping.seed.members)if(m.player==2)m.last.jump=200;
            CHECK(!ap.remoteStepVisual(jumping,2,1,at,roster,installed,true));
            ++descent;descentNeg+=6;
        }
    }
    if(!view||!view->floorOnly)continue;
    CHECK(!view->clearanceOnly);
    CHECK(!old&&!view->plan.phase&&!view->state.phase&&view->floorDirection==1.f);
    float z=0,ref=0;D::Key k{},refk{};
    CHECK(ap.remoteStepFloor(*view,center.x,z,k,roster,installed));
    CHECK(world.continuousStaticFloor(p2,center.x,ref,refk)&&std::abs(z-ref)<.01&&k==refk);
    CHECK(!ap.remoteStepVisual(remote,2,2,center,roster,installed,true));
    CHECK(!ap.remoteStepVisual(remote,2,1,{center.x+100,center.z},roster,installed,true));
    CHECK(!ap.remoteStepVisual(remote,2,1,{center.x+46,center.z},roster,installed,true));
    auto shifted=ap.remoteStepVisual(remote,2,1,{center.x+25,center.z},roster,installed,true);
    if(shifted){CHECK(shifted->floorOnly&&!shifted->plan.phase);++interpolated;}
    CHECK(!ap.remoteStepVisual(remote,2,1,{center.x+25,center.z},roster,installed));
    auto wrong=*view;++wrong.geometry;CHECK(!ap.remoteStepFloor(wrong,center.x,z,k,roster,installed));
    auto jumping=remote;for(auto& m:jumping.seed.members)if(m.player==2)m.last.jump=200;
    CHECK(!ap.remoteStepVisual(jumping,2,1,center,roster,installed,true));
    negatives+=6;++floors;
 }
 CHECK(plans>0&&floors>0&&interpolated>0&&held>0&&heldAfterAdvance==held&&descent>0);
 std::cout<<"CP140 FLOOR_ONLY PASS side="<<side<<" active_plans="<<plans<<" floor_only="<<floors<<" interpolated="<<interpolated<<" negative="<<negatives
    <<" held="<<held<<" held_after_advance="<<heldAfterAdvance<<" held_negative="<<heldNeg
    <<" clearance_descent="<<descent<<" clearance_negative="<<descentNeg<<" UE=NOT_RUN\n";
 return 0;
}

int main(){return run(128)||run(256);}