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
    constexpr float Left=300.f,Right=400.f,Top=125.f,Mid=350.f;
    auto contractFor=[](const C::Roster& Roster){
        auto Out=C::authoredNativeBodyAdmission32(17,9,Roster);
        if(!Out)return Out;
        D::topology::Body Body;Body.key={9,3};Body.shape=D::topology::Shape::StaticBox;
        Body.half=D::cm(D::meters({50.f,2.5f}));Body.pose.p=D::cm(D::meters({350.f,122.5f}));
        Body.mass=0;Body.friction=.25f;Body.lock=true;
        Out->objects.clear();Out->objects.push_back({{Body.key,Body.shape,Body.half,1,0},Body});
        if(!Out->valid())Out.reset();
        return Out;
    };
    for(uint16_t Resolution:{uint16_t(128),uint16_t(256)})for(int Direction:{-1,1}){
        std::cout<<"BEAM_OWNER_BEGIN profile="<<Resolution<<" side="<<Direction<<std::endl;
        BF::Config Config;Config.world=17;Config.generatorVersion=1;Config.generatorHash=BF::visual::ShowcaseGeneratorHash;Config.seed=847;
        const auto Active=BA::scaledfixture::SelectFixture(Config,Resolution);BMC(Active);
        const auto Registry=BF::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true}});BMC(Registry);
        BF::Chunks Chunks;
        const int Cell=int(Config.cellCmNumerator);
        for(auto Key:Active->resident()){
            std::vector<BF::MaterialId> Cells(size_t(Resolution)*Resolution);
            for(int Z=0;Z<Resolution;++Z){
                const int WorldZ=int(Key.z)*1280+Z*Cell;
                if(WorldZ>=20&&WorldZ<30)
                    for(int X=0;X<Resolution;++X)Cells[size_t(Z)*Resolution+X]=7;
            }
            auto Chunk=BF::Chunk::create({Key,9,1},Resolution,std::move(Cells),*Registry);BMC(Chunk);
            Chunks.emplace(Key,std::move(Chunk));
        }
        BMC(Chunks.size()==16);
        std::thread Worker;
        auto Owner=BA::J1FieldOwner::create(Config,Registry,std::move(Chunks),9,
            [&](std::function<void()> Job){Worker=std::thread(std::move(Job));return true;},true,{},10000,*Active);
        BMC(Owner);
        const auto Initial=Owner->diagnosticRoot();
        D::World World(9);const D::Key P1{9,1},P2{9,2},Support{9,3};
        const uint64_t Recipient=Direction>0?1:2;
        const auto Pawn=Recipient==1?P1:P2,Other=Recipient==1?P2:P1;
        const D::XZ Start{Direction>0?Left-30.f:Right+30.f,180.f},Idle{-900.f,180.f};
        BMC(World.capsule(P1,Recipient==1?Start:Idle,30,86,80)&&World.capsule(P2,Recipient==2?Start:Idle,30,86,80));
        BMC(World.setPawn(P1)&&World.setPawn(P2));
        const C::Roster Roster{{{1,1,P1,30,86,80},{2,1,P2,30,86,80}}};
        const auto AuthorityContract=contractFor(Roster);
        const auto ClientContract=contractFor(Roster);
        BMC(AuthorityContract&&ClientContract&&AuthorityContract->objects.size()==1&&ClientContract->objects.size()==1);
        const auto& Body=AuthorityContract->objects.front().body;
        BMC(Body.key==Support&&Body.shape==D::topology::Shape::StaticBox);
        BMC(World.box(Body.key,Body.pose.p,Body.half,Body.mass,Body.lock,Body.friction));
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

        BMC(Runtime.interactive()&&World.ground(Pawn).support.id&&World.ground(Pawn).support!=Support);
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
        const auto InitialReceipt=Capture();BMC(InitialReceipt);
        BMC(AuthorityContract->descriptor(*InitialReceipt,Roster,Recipient)&&ClientContract->descriptor(*InitialReceipt,Roster,Recipient));
        W::ActionResolver Resolver=[](const W::GeometryStamp&,const D::topology::Member&,uint64_t,const W::ActionStamp&)->std::optional<W::ActionDependency>{return {};};
        C::ClientDomain AP(Recipient,{},W::Profile::Legacy,W::Profile::Legacy,Transport,Mode,Mode,Resolver,
            std::make_shared<const C::ObjectAdmission>(*ClientContract));
        auto Bytes=W::encode(*InitialReceipt,W::Profile::Legacy,Transport,Mode);BMC(Bytes);
        BMC(AP.receive(*Bytes,Roster,Installed)==C::Receive::Reseeded);
        bool ClientLanded=false,Corrected=false;unsigned Steps=0,Corrections=0;float Peak=-1000.f;
        auto Advance=[&](float Speed,float Up,bool Inject=false){
            D::Input Input{Pawn,Speed,Up,Speed!=0};
            D::Input Local=Input;if(Inject){Local.targetX=-Speed;Local.active=Local.targetX!=0;}
            if(!AP.advance(Local,Roster,Installed)){std::cerr<<"AP_ADVANCE_FAIL frame="<<World.tick()<<std::endl;return false;}
            if(!Tick(Input))return false;
            ++Steps;
            ClientLanded|=AP.ground(Pawn,Roster,Installed).support==Support;
            if(Inject||Steps%4==0){
                const auto Packet=Capture();if(!Packet){std::cerr<<"CAPTURE_FAIL frame="<<World.tick()<<std::endl;return false;}
                const auto Encoded=W::encode(*Packet,W::Profile::Legacy,Transport,Mode);if(!Encoded){std::cerr<<"ENCODE_FAIL frame="<<World.tick()<<std::endl;return false;}
                const auto Result=AP.receive(*Encoded,Roster,Installed);
                if(Result!=C::Receive::Reused&&Result!=C::Receive::Reseeded&&Result!=C::Receive::Restored){std::cerr<<"RECEIVE_FAIL frame="<<World.tick()<<" result="<<int(Result)<<std::endl;return false;}
                const auto* Seed=AP.gameplay(Roster,Installed);if(!Seed||Seed->frame!=Packet->seed.frame)return false;
                const auto After=W::encode({Packet->geometry,*Seed,Packet->assembly},W::Profile::Legacy,Transport,Mode);
                if(!After||*After!=*Encoded){std::cerr<<"CORRECTION_MISMATCH frame="<<World.tick()<<std::endl;return false;}
                if(Inject){if(Result!=C::Receive::Reseeded)return false;Corrected=true;}
                ++Corrections;
            }
            return true;
        };
        bool Airborne=false,Landed=false;unsigned JumpTicks=0;
        for(;JumpTicks<100&&!Landed;++JumpTicks){
            const auto Pose=World.pose(Pawn);
            const float Speed=Direction*(Direction*(Pose.p.x-Mid)<-4.f?165.f:0.f);
            BMC(Advance(Speed,JumpTicks==0?484.320f:0.f));
            const auto Now=World.pose(Pawn);const auto Ground=World.ground(Pawn);
            Airborne|=!Ground.support.id;Peak=std::max(Peak,Now.p.z-86.f);
            Landed=Airborne&&Peak>Top&&Ground.support==Support&&Ground.nz>.9f;
        }
        BMC(Landed&&ClientLanded);
        const auto Land=World.pose(Pawn);unsigned Walk=0;
        for(;Walk<90&&Direction*(World.pose(Pawn).p.x-Mid)<-20.f;++Walk){
            const auto Pose=World.pose(Pawn);
            BMC(World.ground(Pawn).support==Support&&std::clamp(Pose.p.x,Left,Right)+Direction*5>=Left&&std::clamp(Pose.p.x,Left,Right)+Direction*5<=Right);
            BMC(Advance(Direction*60.f,0.f,Walk==5));
        }
        for(int I=0;I<20;++I){BMC(World.ground(Pawn).support==Support);BMC(Advance(0,0));}
        BMC(Corrected&&World.ground(Pawn).support==Support&&std::abs(World.pose(Pawn).v.x)<1.f);
        bool EndIntent=false,FloorAgain=false;
        for(int I=0;I<180&&!EndIntent;++I){
            const auto Pose=World.pose(Pawn);
            BMC(World.ground(Pawn).support==Support);
            if(std::clamp(Pose.p.x,Left,Right)+Direction*5<Left||std::clamp(Pose.p.x,Left,Right)+Direction*5>Right){EndIntent=true;break;}
            BMC(Advance(Direction*60.f,0.f));
        }
        BMC(EndIntent);
        for(int I=0;I<140&&!FloorAgain;++I){
            BMC(Advance(Direction*165.f,0.f));
            const auto G=World.ground(Pawn);FloorAgain=G.support.id&&G.support!=Support&&G.nz>.9f;
        }
        BMC(FloorAgain);
        std::cout<<"BEAM_OWNER_PASS profile="<<Resolution<<" side="<<Direction<<" recipient="<<Recipient<<" landing_x="<<Land.p.x<<" peak="<<Peak<<" steps="<<Steps<<" corrections="<<Corrections<<" forced="<<Corrected<<" AP_landed="<<ClientLanded<<std::endl;
        ++Passed;
    }
#undef BMC
    std::cout<<"PASS "<<Passed<<" portable owner prediction cases"<<std::endl;
    return Passed==4?0:1;
}
