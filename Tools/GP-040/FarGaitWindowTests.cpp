#include "Traversal/VerticalWallProbe.h"
#include "Traversal/GroundObstacleMeasure.h"
#include "Traversal/GroundLedgeTrace.h"
#include "WorldField/Traversal/NativeTraversalField32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
using namespace pwg::traversal;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;
 uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
// Read-only geometry study of the CURRENT isolated Far fixture.
// No owner steps beyond ordinary initial field publication. Hypothetical
// sampled centres do not count as real requests, actual gait or motor proof.
static const char* groundEligibility(const BoundFieldTraversal& frame,Vec2 center,int side,double reach,const CapsuleProfile& capsule){
    const Vec2 probe{center.x-side*reach*.5,center.z+50.};
    const double r=std::hypot(reach*.5+35.,120.);
    // CP47 actual type2 definition, assetrev18126048381110892568.
    const LedgeProfile ledge{{capsule.revision,1,r,0,.99,{0,1}},capsule,52.38,77.87,side};
    const auto targets=frame.ledges(ledge,probe,center);
    if(targets.status==LedgeStatus::NoTarget)return "no_target";
    if(targets.status!=LedgeStatus::Ready||targets.targets.empty())return "incomplete";
    GroundLedgeFallbackEvidence eligibility;
    bool anyExact=false;
    for(const auto& target:targets.targets){
        const auto exact=originalGroundLedgeTrace(center.x,center.z,target.anchor.x,target.anchor.z,side,reach);
        if(!exact)return "incomplete";
        if(!*exact)continue;
        anyExact=true;
        const auto measured=measureGroundObstacle(frame,target.descriptor,center,capsule);
        if(measured.status!=Availability::Valid||measured.depthCm<=0||measured.front.z<=center.z-capsule.halfHeightCm){eligibility.observe({});continue;}
        const auto hit=originalGroundLedgeTrace(center.x,center.z,measured.front.x,measured.front.z,side,reach);
        if(!hit||!*hit){eligibility.observe({});continue;}
        const Vec2 gs{measured.front.x+side*60.,measured.front.z};
        const Vec2 ge{gs.x,center.z-capsule.halfHeightCm-20.};
        const Vec2 ps{center.x+side*60.,center.z+50.};
        const auto g=sweepGroundSphere(frame,gs,ge,25.);
        const auto p=sweepGroundSphere(frame,ps,measured.front,15.);
        const auto e=originalGroundLedgeEligibility(g.status==Availability::Valid,g.hit,
            p.status==Availability::Valid,p.hit,std::hypot(p.impact.x-measured.front.x,p.impact.z-measured.front.z));
        if(e&&*e)return "eligible";
        eligibility.observe(e);
    }
    if(!anyExact)return "exact_miss";
    return eligibility.completeMiss()?"authored_miss":"incomplete";
}
int main(){
 unsigned combinations=0, windows=0, nativeWindows=0;
 for(uint16_t resolution:{uint16_t(128),uint16_t(256)})for(int side:{-1,1})for(bool free:{false,true}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,resolution);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
    F::Chunks chunks;const int cm=int(cfg.cellCmNumerator);
    const int mid=-side*310,left=mid-100,right=mid+100,front=-side*210;
    for(auto k:active->resident()){
        std::vector<F::MaterialId> cells(size_t(cfg.side)*cfg.side);
        for(int z=0;z<cfg.side;++z)for(int x=0;x<cfg.side;++x){
            int xx=int(k.x)*1280+x*cm,zz=int(k.z)*1280+z*cm;
            const bool wall=xx>=left&&xx<right&&zz>=30&&zz<(free?170:270);
            const bool lip=free&&xx>=left+20&&xx<right-20&&zz>=240&&zz<270;
            cells[size_t(z)*cfg.side+x]=zz<30?(k.x<0?7:42):((wall||lip)?7:0);
        }
        auto ch=F::Chunk::create({k,1,1},cfg.side,std::move(cells),*reg);CHECK(ch);
        chunks.emplace(k,std::move(ch));
    }
    CHECK(chunks.size()==16);
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    CHECK(world.capsule(p1,{float(front+side*600),126},30,86,80)&&world.capsule(p2,{float(-side*800),126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    const J::Origin origin{{0,0},1,2};
    CHECK(runtime.begin(9,1,origin));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady()&&runtime.attach(clock));
    std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy()&&runtime.pump()==J::Code::Ok);
    auto bundle=runtime.bundle();CHECK(bundle&&runtime.interactive());
    const auto b=bundle->bound;
    View v{{17,9,1,1},world.tick(),6,b->id.content.job,true};
    auto materials=[](const F::Material& m){return uint64_t(m.solid?m.traversal:0);};
    const CapsuleProfile capsule{6,30,86,.01};
    const double reach=300.,z=115.993;
    for(double gap:{281.5,285.,290.,295.,300.,305.,310.,315.,320.,325.}){
        const Vec2 center{front+side*gap,z},probe{center.x-side*reach*.5,center.z+50.};
        const double r=std::hypot(reach*.5+35.,120.);
        const FeatureCoverage gc{{probe.x-r,probe.z-r},{probe.x+r,probe.z+r}};
        auto ordinary=BoundFieldTraversal::build(v,b,b,world.tick(),gc,materials);
        CHECK(ordinary);
        const auto status=groundEligibility(*ordinary,center,side,reach,capsule);
        const FeatureCoverage vc{{center.x-400,center.z-400},{center.x+400,center.z+400}};
        auto vertical=BoundFieldTraversal::build(v,b,b,world.tick(),vc,materials);
        CHECK(vertical);
        const auto request=probeVerticalWall(*vertical,capsule,center,side,reach,1);
        const Vec2 start{center.x-side*(29.*375./60.),z};
        const auto later=probeVerticalWall(*vertical,capsule,start,side,reach,1);
        const bool same=request.wall&&later.wall&&request.far&&later.far&&
            request.wall->feature==later.wall->feature&&request.wall->parameter==later.wall->parameter;
        const bool fallback=std::string(status)=="no_target"||std::string(status)=="exact_miss"||std::string(status)=="authored_miss";
        const bool window=same&&fallback;
        ++combinations;windows+=unsigned(window);
        std::cout<<"FAR_WINDOW profile="<<resolution<<" side="<<side<<" free="<<free<<" gap="<<gap
            <<" ground="<<status<<" wall="<<request.reason<<" far="<<request.far
            <<" next="<<later.reason<<" next_far="<<later.far<<" same="<<same<<" candidate="<<window<<'\n';
        CHECK(window==(free&&gap>=310.));
    }
    if(free){
        // Same immutable live-fixture geometry, but real native movement
        // from rest to steady gait. No BPC/PoseSearch or motor admission.
        auto advance=[&](const D::Input& input){
            CHECK(clock.submit(clock.nextNative(),input)==D::SubmitResult::Accepted);
            const auto next=runtime.step(clock.nextNative(),events);
            CHECK(next.stepped&&runtime.healthy());
            const auto poll=runtime.pump();
            CHECK(poll==J::Code::Ok||poll==J::Code::Pending||poll==J::Code::NotReady);
            CHECK(runtime.interactive()&&runtime.bundle()->bound==b);
            return true;
        };
        for(unsigned i=0;i<60;++i)advance({p1,0,0,false});
        const D::Input drive{p1,float(-side*375),0,true};
        for(unsigned i=0;i<160&&side*(world.pose(p1).p.x-front)>320.;++i)advance(drive);
        const auto requestPose=world.pose(p1);const auto requestTick=world.tick();
        const Vec2 c0{requestPose.p.x,requestPose.p.z};
        const double gap0=side*(c0.x-front),speed0=-side*requestPose.v.x;
        CHECK(gap0>=310.&&gap0<=320.&&std::abs(speed0-375.)<5.);
        CHECK(world.ground(p1).support.id&&world.ground(p1).nz>=.9f);
        const double reach0=75.+225.*std::clamp(speed0/375.,0.,1.);
        const Vec2 gp{c0.x-side*reach0*.5,c0.z+50.};
        const double rr=std::hypot(reach0*.5+35.,120.);
        v.tick=requestTick;
        auto ordinary=BoundFieldTraversal::build(v,b,b,requestTick,{{gp.x-rr,gp.z-rr},{gp.x+rr,gp.z+rr}},materials);
        CHECK(ordinary);
        const auto elig=std::string(groundEligibility(*ordinary,c0,side,reach0,capsule));
        CHECK(elig=="no_target"||elig=="exact_miss"||elig=="authored_miss");
        auto fieldAt=[&](Vec2 c){
            const auto tick=world.tick();
            return F::traversal32::hostField({b,F::traversal32::stampOf(b),tick},runtime,p1,v.scope,capsule,
                {{c.x-400,c.z-400},{c.x+400,c.z+400}},materials);
        };
        const auto f0=fieldAt(c0);CHECK(f0.field);
        const auto w0=probeVerticalWall(*f0.field,capsule,c0,side,reach0,1);
        CHECK(w0.wall&&w0.far&&F::traversal32::hostFieldSupport(*f0.field,*w0.wall,runtime));
        // Offer at request tick, start at +30. There are exactly 29
        // ordinary locomotion intervals before the starting motor tick.
        for(unsigned i=0;i<29;++i)advance(drive);
        CHECK(world.tick()==requestTick+29);
        const auto pose1=world.pose(p1);const Vec2 c1{pose1.p.x,pose1.p.z};
        const double gap1=side*(c1.x-front),speed1=-side*pose1.v.x;
        CHECK(gap1>100.&&std::abs(speed1-375.)<5.);
        CHECK(world.ground(p1).support.id&&world.ground(p1).nz>=.9f);
        const auto f1=fieldAt(c1);CHECK(f1.field);
        const auto w1=probeVerticalWall(*f1.field,capsule,c1,side,75.+225.*std::clamp(speed1/375.,0.,1.),1);
        CHECK(w1.wall&&w1.far&&w0.wall->feature==w1.wall->feature);
        CHECK(F::traversal32::hostFieldSupport(*f1.field,*w0.wall,runtime));
        CHECK(std::abs(w0.frontLocation.x-w1.frontLocation.x)<=.01&&std::abs(w0.frontLocation.z-w1.frontLocation.z)<=.01);
        ++nativeWindows;
        std::cout<<"FAR_NATIVE_LEAD profile="<<resolution<<" side="<<side<<" request_tick="<<requestTick
            <<" gap0="<<gap0<<" speed0="<<speed0<<" z0="<<c0.z<<" eligibility="<<elig
            <<" prestart_tick="<<world.tick()<<" gap1="<<gap1<<" speed1="<<speed1<<" z1="<<c1.z
            <<" exact_same_wall=1 PASS"<<'\n';
    }
 }
 CHECK(combinations==80&&windows==16&&nativeWindows==4);
 std::cout<<"FAR_WINDOW_GEOMETRY combinations="<<combinations<<" windows="<<windows<<" native_leads="<<nativeWindows<<" structural_checks="<<checks<<'\n';
 return EXIT_SUCCESS;
}