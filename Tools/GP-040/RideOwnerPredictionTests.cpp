#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include <iostream>
#include <cstdlib>
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
namespace {
namespace BF=pwg::field;namespace BA=BF::a2;namespace BJ=pwg::j1;
struct BeamMPBatch final:BA::J1RenderOwner::Batch{};
struct BeamMPBackend final:BA::J1RenderOwner::Backend {
 using R=BA::J1RenderOwner;
 uint64_t count=0;
 BJ::RenderEvidence evidence()const noexcept override{return BJ::RenderEvidence::PortableMock;}
 R::Build buildHidden(const BJ::ContentLease&)override{return {BJ::Code::Ok,std::make_unique<BeamMPBatch>()};}
 BJ::Code pollUpload(R::Batch&)override{return BJ::Code::Ok;}
 BJ::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return BJ::Code::Ok;}
 BJ::Code pollVisibility(R::Batch&)override{return BJ::Code::Ok;}
 BJ::Code beginRetire(R::Batch&)override{return BJ::Code::Ok;}
 BJ::Code pollRetired(R::Batch&)override{return BJ::Code::Ok;}
};
}
int main(){
    namespace D=d32;namespace C=D::terrain::j3;namespace W=D::wire;
#define BMC(x) do{if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;return 1;}}while(false)
    constexpr auto Mode=W::TraversalReceipt::Version2Owners;
    constexpr auto Transport=W::transport::Profile::Scaled;
    unsigned Passed=0;
    // Recorded CP607 actual authored exact static section. Portable seam
    // isolates coordinator and client-domain behavior, not asset loading.
    auto contractFor=[](const C::Roster& Roster){return C::authoredMovingPlatformAdmission32(17,9,Roster);};
    for(uint16_t Resolution:{uint16_t(128),uint16_t(256)})for(int Direction:{1}){
        std::cout<<"BEAM_OWNER_BEGIN profile="<<Resolution<<" side="<<Direction<<std::endl;
        BF::Config Config;Config.world=17;Config.generatorVersion=1;Config.generatorHash=BF::visual::ShowcaseGeneratorHash;Config.seed=847;
        const auto Active=BA::scaledfixture::SelectFixture(Config,Resolution);BMC(Active);
        const auto Registry=BF::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true}});BMC(Registry);
        const auto Reg=BF::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});BMC(Reg);
        const uint16_t scale=10/Config.cellCmNumerator;
        auto Chunks=BF::visual::showcase::chunks(Config,*Reg,9,*Active,2*scale,scale,12*scale);
        BMC(Chunks.size()==16);
        std::thread Worker;
        auto Owner=BA::J1FieldOwner::create(Config,Reg,std::move(Chunks),9,
            [&](std::function<void()> Job){Worker=std::thread(std::move(Job));return true;},true,{},10000,*Active);
        BMC(Owner);
        const auto Initial=Owner->diagnosticRoot();
        D::World World(9);const D::Key P1{9,1},P2{9,2},Support{9,3};
        const uint64_t Recipient=Direction>0?1:2;
        const auto Pawn=Recipient==1?P1:P2,Other=Recipient==1?P2:P1;
        const D::XZ Start{-200.f,156.f},Idle{-900.f,126.f};
        BMC(World.capsule(P1,Recipient==1?Start:Idle,30,86,80)&&World.capsule(P2,Recipient==2?Start:Idle,30,86,80));
        BMC(World.setPawn(P1)&&World.setPawn(P2));
        const C::Roster Roster{{{1,1,P1,30,86,80},{2,1,P2,30,86,80}}};
        const auto AuthorityContract=contractFor(Roster);
        const auto ClientContract=contractFor(Roster);
        BMC(AuthorityContract&&ClientContract&&AuthorityContract->objects.size()==1&&ClientContract->objects.size()==1);
        const auto& Body=AuthorityContract->objects.front().body;
        BMC(Body.key==Support&&Body.shape==D::topology::Shape::RidePlatform);
        BMC(World.movingPlatform(Body.key,Body.pose.p,Body.pose.v));
        D::Session Session(World,9,{P1,P2});D::Coordinator Clock(Session,9,1);
        auto Renderer=std::make_unique<BA::J1RenderOwner>(std::make_unique<BeamMPBackend>(),*Active);
        D::terrain::JointRuntime Runtime(std::move(Owner),std::move(Renderer),Initial,
            [&](const BJ::ContentView& V){return BA::admitContent(std::make_shared<const BJ::ContentView>(V),*Active);},
            BA::scaledfixture::FixtureLimits(*Active),*Active);
        const bool Began=Runtime.begin(9,9,{{0,0},1,2});if(Worker.joinable())Worker.join();BMC(Began);
        BMC(Runtime.pump()==BJ::Code::Ok&&Runtime.initialReady()&&Runtime.attach(Clock));
        std::vector<D::Event> Events;
        const auto first=Runtime.step(Clock.nextNative(),Events);
        std::cout<<"FIRST_INSTALL code="<<int(first.code)<<" stepped="<<first.stepped<<" committed="<<first.committed<<" healthy="<<Runtime.healthy()<<std::endl;
        BMC(first.stepped&&first.committed&&Runtime.healthy());BMC(Runtime.pump()==BJ::Code::Ok&&Runtime.bundle());
        for(int I=0;I<40;++I){
            Events.clear();const auto next=Runtime.step(Clock.nextNative(),Events);
            BMC(next.stepped&&Runtime.healthy());
            const auto code=Runtime.pump();BMC(code==BJ::Code::Ok||code==BJ::Code::Pending||code==BJ::Code::NotReady);
        }
        auto Tick=[&](D::Input Input){
            const auto a=Clock.submit(Clock.nextNative(),Input);
            const auto b=Clock.submit(Clock.nextNative(),{Other,0,0,false});
            if(a!=D::SubmitResult::Accepted||b!=D::SubmitResult::Accepted){std::cerr<<"SUBMIT_FAIL frame="<<World.tick()<<" a="<<int(a)<<" b="<<int(b)<<std::endl;return false;}
            Events.clear();const auto Step=Runtime.step(Clock.nextNative(),Events);
            if(!Step.stepped||!Runtime.healthy()){std::cerr<<"STEP_FAIL frame="<<World.tick()<<" stepped="<<Step.stepped<<" healthy="<<Runtime.healthy()<<std::endl;return false;}
            const auto Code=Runtime.pump();
            return Code==BJ::Code::Ok||Code==BJ::Code::Pending||Code==BJ::Code::NotReady;
        };

        BMC(Runtime.interactive()&&World.ground(Pawn).support==Support);
        const auto Bound=Runtime.bundle()->bound;
        const auto Closure=C::GeometryClosure::deriveVerified(Bound,*Active);BMC(Closure);
        C::InstalledField Installed{Closure,Bound->finalRoot,Bound,C::FieldInstall::Snapshot};
        D::topology::Registry Ledger;Ledger.bodies={P1,P2,Support};Ledger.objectOwners={AuthorityContract->objects.front().owner};
        Ledger.terrain=*Runtime.nativeCommittedKeys();
        auto Capture=[&](){
            Ledger.members.clear();
            for(const auto& Used:Clock.lastUsed()){
                const auto Player=Used.input.pawn==P1?uint64_t(1):uint64_t(2);
                Ledger.members.push_back({Player,1,Used.input.pawn,0,Used.input,Used.missing?uint64_t(0):Clock.tick()});
            }
            return Runtime.capture(Ledger,Recipient,Mode);
        };
        auto initial=Capture();BMC(initial&&AuthorityContract->descriptor(*initial,Roster,Recipient)&&ClientContract->descriptor(*initial,Roster,Recipient));
        W::ActionResolver Resolver=[](const W::GeometryStamp&,const D::topology::Member&,uint64_t,const W::ActionStamp&)->std::optional<W::ActionDependency>{return {};};
        C::ClientDomain AP(Recipient,{},W::Profile::Legacy,W::Profile::Legacy,Transport,Mode,Mode,Resolver,
            std::make_shared<const C::ObjectAdmission>(*ClientContract));
        auto Bytes=W::encode(*initial,W::Profile::Legacy,Transport,Mode);BMC(Bytes);
        BMC(AP.receive(*Bytes,Roster,Installed)==C::Receive::Reseeded);
        unsigned steps=0,pairs=0;double maxErr=0.;
        auto Advance=[&](float speed){
            D::Input in{Pawn,speed,0,speed!=0};
            if(!AP.advance(in,Roster,Installed)||!Tick(in))return false;
            ++steps;
            const auto packet=Capture();if(!packet||!AuthorityContract->descriptor(*packet,Roster,Recipient))return false;
            const auto* predicted=AP.gameplay(Roster,Installed);
            if(!predicted||predicted->frame!=packet->seed.frame)return false;
            const auto b=std::find_if(predicted->bodies.begin(),predicted->bodies.end(),[&](const auto& x){return x.key==Support;});
            if(b==predicted->bodies.end())return false;
            const auto actual=World.pose(Support);
            maxErr=std::max(maxErr,double(std::abs(b->pose.p.x-actual.p.x)));
            if(std::abs(b->pose.p.x-actual.p.x)>.1||std::abs(b->pose.v.x-actual.v.x)>.1)return false;
            if(steps%4==0){
                const auto bytes=W::encode(*packet,W::Profile::Legacy,Transport,Mode);if(!bytes)return false;
                const auto result=AP.receive(*bytes,Roster,Installed);
                if(result!=C::Receive::Reused&&result!=C::Receive::Reseeded&&result!=C::Receive::Restored)return false;
                ++pairs;
            }
            return true;
        };
        const auto p0=World.pose(Pawn),s0=World.pose(Support);
        const float rel0=p0.p.x-s0.p.x;
        for(int i=0;i<120;++i){BMC(Advance(0));BMC(World.ground(Pawn).support==Support);}
        const auto p1=World.pose(Pawn),s1=World.pose(Support);
        BMC(s1.p.x-s0.p.x>70&&std::abs((p1.p.x-s1.p.x)-rel0)<5&&std::abs(p1.v.x-s1.v.x)<1);
        unsigned walk=0;
        for(;walk<90&&World.pose(Pawn).p.x-World.pose(Support).p.x<60.f;++walk){
            BMC(World.ground(Pawn).support==Support);BMC(Advance(165));
        }
        BMC(walk>0&&World.ground(Pawn).support==Support);
        bool exit=false;
        for(int i=0;i<140&&!exit;++i){BMC(Advance(165));const auto g=World.ground(Pawn);exit=g.support.id&&g.support!=Support;}
        BMC(exit);
        for(int i=0;i<40;++i)BMC(Advance(0));
        BMC(World.ground(Pawn).support.id&&World.ground(Pawn).support!=Support);
        std::cout<<"RIDE_PORTABLE_PASS profile="<<Resolution<<" neutral_travel="<<s1.p.x-s0.p.x<<" rel_drift="<<((p1.p.x-s1.p.x)-rel0)<<" walk="<<walk<<" steps="<<steps<<" corrections="<<pairs<<" max_platform_error_cm="<<maxErr<<std::endl;
    }
    return 0;
}
