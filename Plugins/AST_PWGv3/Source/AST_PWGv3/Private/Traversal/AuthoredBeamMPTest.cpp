#include "WorldField/Traversal/AuthoredBeamLaneUE.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3AuthoredBeamOwnerPrediction,
    "PWGv3.GP040.C10.AuthoredBeamOwnerPrediction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
namespace {
bool RunBeamOwnerPrediction(FAutomationTestBase& Test,bool bWalkOn,bool bSupportLoss=false){
    namespace D=d32;namespace C=D::terrain::j3;namespace W=D::wire;
    using namespace pwg::field::traversal32::authored;
#define BMC(x) do{if(!Test.TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    constexpr auto Mode=W::TraversalReceipt::Version2Owners;
    constexpr auto Transport=W::transport::Profile::Scaled;
    unsigned Passed=0;
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/POIKit/Catalog/DT_UserShaftModules.DT_UserShaftModules"));
    BMC(Table);
    const auto Lane=DescribeSectionBeam(*Table,TEXT("L_POI_Shaft_S_U_6a1260_ENTRANCE_01_Background_Layer0"),
        TEXT("GP040/C10/BeamOwnerPrediction"),TEXT("BeamActor_C_2"),FTransform(FQuat::Identity,FVector(0,20,bWalkOn?-255.:-160.)),0.);
    BMC(Lane);
    const auto Section=Lane->ExactStaticSection();BMC(Section);
    const float Left=float(Section->MinX),Right=float(Section->MaxX),Top=float(Section->TopZ),Mid=(Left+Right)*.5f;
    for(uint16_t Resolution:{uint16_t(128),uint16_t(256)})for(int Side:{-1,1}){
        // New scenario covers the missing right-to-left traversal for
        // both recipient identities; previous normal forward human
        // crossing remains separately accepted.
        const int Direction=bSupportLoss?-1:Side;
        Test.AddInfo(FString::Printf(TEXT("BEAM_OWNER_BEGIN profile=%u side=%d recipient_side=%d support_loss=%d"),Resolution,Direction,Side,int(bSupportLoss)));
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
        if(bWalkOn)BMC(PrepareBeamWalkOnField(Config,*Registry,9,Chunks,*Lane));
        std::thread Worker;
        auto Owner=BA::J1FieldOwner::create(Config,Registry,std::move(Chunks),9,
            [&](std::function<void()> Job){Worker=std::thread(std::move(Job));return true;},true,{},10000,*Active);
        BMC(Owner);
        const auto Initial=Owner->diagnosticRoot();
        D::World World(9);const D::Key P1{9,1},P2{9,2},Support{9,3};
        const uint64_t Recipient=Side>0?1:2;
        const auto Pawn=Recipient==1?P1:P2,Other=Recipient==1?P2:P1;
        const D::XZ Start{Direction>0?Left-(bWalkOn?90.f:30.f):Right+(bWalkOn?90.f:30.f),180.f},Idle{-900.f,180.f};
        BMC(World.capsule(P1,Recipient==1?Start:Idle,30,86,80)&&World.capsule(P2,Recipient==2?Start:Idle,30,86,80));
        BMC(World.setPawn(P1)&&World.setPawn(P2));
        const C::Roster Roster{{{1,1,P1,30,86,80},{2,1,P2,30,86,80}}};
        TOptional<FBeamLane> AuthorityLane,ClientLane;
        const auto AuthorityContract=AuthoredBeamContract(17,9,Roster,&AuthorityLane,bWalkOn);
        const auto ClientContract=AuthoredBeamContract(17,9,Roster,&ClientLane,bWalkOn);
        BMC(AuthorityContract&&ClientContract&&AuthorityContract->objects.size()==1&&ClientContract->objects.size()==1);
        BMC(AuthorityLane&&ClientLane&&AuthorityLane->InstanceId==ClientLane->InstanceId&&
            AuthorityLane->Section==ClientLane->Section&&AuthorityLane->LocalId==ClientLane->LocalId&&
            AuthorityLane->ComponentId==ClientLane->ComponentId&&AuthorityLane->A.Equals(ClientLane->A,1.e-6)&&
            AuthorityLane->B.Equals(ClientLane->B,1.e-6)&&AuthorityLane->A.Equals(Lane->A,1.e-6)&&
            AuthorityLane->B.Equals(Lane->B,1.e-6));
        auto InvalidLane=AuthorityLane;
        BMC(!AuthoredBeamContract(17,0,Roster,&InvalidLane)&&!InvalidLane);
        const auto& Body=AuthorityContract->objects.front().body;
        BMC(Body.key==Support&&Body.shape==D::topology::Shape::StaticBox);
        BMC(World.box(Body.key,Body.pose.p,Body.half,Body.mass,Body.lock,Body.friction));
        if(bWalkOn){
            const auto Bounds=b2Body_ComputeBounds(World.nativeBody(Support));
            Test.AddInfo(FString::Printf(TEXT("BEAM_NATIVE_AABB x=(%.9f,%.9f) z=(%.9f,%.9f)"),double(Bounds.lowerBound.x)*100.,double(Bounds.upperBound.x)*100.,double(Bounds.lowerBound.y)*100.,double(Bounds.upperBound.y)*100.));
            BMC(Bounds.lowerBound.x>2.9f&&Bounds.upperBound.x<4.1f);
        }
        D::Session Session(World,9,{P1,P2});D::Coordinator Clock(Session,9,1);
        auto Renderer=std::make_unique<BA::J1RenderOwner>(std::make_unique<BeamMPBackend>(),*Active);
        D::terrain::JointRuntime Runtime(std::move(Owner),std::move(Renderer),Initial,
            [&](const BJ::ContentView& V){return BA::admitContent(std::make_shared<const BJ::ContentView>(V),*Active);},
            BA::scaledfixture::FixtureLimits(*Active),*Active);
        const bool Began=Runtime.begin(9,9,{{0,0},1,2});if(Worker.joinable())Worker.join();BMC(Began);
        BMC(Runtime.pump()==BJ::Code::Ok&&Runtime.initialReady()&&Runtime.attach(Clock));
        std::vector<D::Event> Events;
        const auto First=Runtime.step(Clock.nextNative(),Events);
        Test.AddInfo(FString::Printf(TEXT("BEAM_FIRST_INSTALL code=%d stepped=%d committed=%d healthy=%d"),int(First.code),int(First.stepped),int(First.committed),int(Runtime.healthy())));
        BMC(First.stepped&&First.committed&&Runtime.healthy());BMC(Runtime.pump()==BJ::Code::Ok&&Runtime.bundle());
        for(int I=0;I<40;++I){
            Events.clear();const auto Next=Runtime.step(Clock.nextNative(),Events);
            BMC(Next.stepped&&Runtime.healthy());
            const auto Code=Runtime.pump();BMC(Code==BJ::Code::Ok||Code==BJ::Code::Pending||Code==BJ::Code::NotReady);
        }
        auto Tick=[&](D::Input Input){
            const auto OwnSubmit=Clock.submit(Clock.nextNative(),Input);
            const auto OtherSubmit=Clock.submit(Clock.nextNative(),{Other,0,0,false});
            if(OwnSubmit!=D::SubmitResult::Accepted||OtherSubmit!=D::SubmitResult::Accepted){
                Test.AddError(FString::Printf(TEXT("BEAM_SUBMIT_FAIL frame=%llu own=%d other=%d"),(unsigned long long)World.tick(),int(OwnSubmit),int(OtherSubmit)));return false;
            }
            Events.clear();const auto Step=Runtime.step(Clock.nextNative(),Events);
            if(!Step.stepped||!Runtime.healthy()){Test.AddError(FString::Printf(TEXT("BEAM_STEP_FAIL frame=%llu code=%d stepped=%d healthy=%d"),(unsigned long long)World.tick(),int(Step.code),int(Step.stepped),int(Runtime.healthy())));return false;}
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
        unsigned EntryReads=0;
        // New CP18 read seam: exact retained authored descriptor and support
        // on actual native authority and independently restored AP owner.
        // Querying is read-only and cannot move either owner or mint a base.
        auto EntryPair=[&](bool Supported){
            const auto* Before=AP.gameplay(Roster,Installed);
            if(!Before)return false;
            const auto It=std::find_if(Before->bodies.begin(),Before->bodies.end(),[&](const auto& B){return B.key==Pawn;});
            if(It==Before->bodies.end())return false;
            const auto Pose=World.pose(Pawn);
            const auto H=AuthorityLane->DesiredProbe(FVector(Pose.p.x,0,Pose.p.z),0);
            const auto A=ClientLane->DesiredProbe(FVector(It->pose.p.x,0,It->pose.p.z),0);
            if(!H||!A||!AuthorityLane->HasAuthoredSupport(*H)||!ClientLane->HasAuthoredSupport(*A))return false;
            const auto BeforeWire=W::encode({InitialReceipt->geometry,*Before,InitialReceipt->assembly},W::Profile::Legacy,Transport,Mode);
            const auto Hash=World.stateHash();
            const D::XZ HS{float(H->X),float(H->Z+15.)},AS{float(A->X),float(A->Z+15.)},Delta{0,-35.f};
            const bool HostHit=World.beamEntryRay(Pawn,Support,HS,Delta);
            const bool APHit=AP.beamEntryRay(Pawn,Support,AS,Delta,Roster,Installed);
            const bool WrongHost=World.beamEntryRay(Other,Support,HS,Delta);
            const bool WrongAP=AP.beamEntryRay(Pawn,{8,Support.id},AS,Delta,Roster,Installed);
            const D::XZ Outside{Right+10.f,HS.z};
            const bool OutsideHost=World.beamEntryRay(Pawn,Support,Outside,Delta);
            const bool OutsideAP=AP.beamEntryRay(Pawn,Support,Outside,Delta,Roster,Installed);
            const auto* After=AP.gameplay(Roster,Installed);
            const auto AfterWire=After?W::encode({InitialReceipt->geometry,*After,InitialReceipt->assembly},W::Profile::Legacy,Transport,Mode):std::nullopt;
            const bool Good=HostHit==Supported&&APHit==Supported&&!WrongHost&&!WrongAP&&!OutsideHost&&!OutsideAP&&
                World.stateHash()==Hash&&BeforeWire&&AfterWire&&*BeforeWire==*AfterWire;
            if(Good)++EntryReads;
            Test.AddInfo(FString::Printf(TEXT("BEAM_ENTRY_PAIR profile=%u side=%d expected=%d host=%d ap=%d read_only=%d"),
                Resolution,Direction,int(Supported),int(HostHit),int(APHit),int(Good)));
            return Good;
        };
        BMC(EntryPair(false));
        bool ClientLanded=false,Corrected=false;unsigned Steps=0,Corrections=0;float Peak=-1000.f;
        auto Advance=[&](float Speed,float Up,bool Inject=false){
            D::Input Input{Pawn,Speed,Up,Speed!=0};
            D::Input Local=Input;if(Inject){Local.targetX=-Speed;Local.active=Local.targetX!=0;}
            if(!AP.advance(Local,Roster,Installed)||!Tick(Input))return false;
            ++Steps;
            ClientLanded|=AP.ground(Pawn,Roster,Installed).support==Support;
            if(bSupportLoss||Inject||Steps%4==0){
                const auto Packet=Capture();if(!Packet)return false;
                const auto Encoded=W::encode(*Packet,W::Profile::Legacy,Transport,Mode);if(!Encoded)return false;
                const auto Result=AP.receive(*Encoded,Roster,Installed);
                if(Result!=C::Receive::Reused&&Result!=C::Receive::Reseeded&&Result!=C::Receive::Restored)return false;
                const auto* Seed=AP.gameplay(Roster,Installed);if(!Seed||Seed->frame!=Packet->seed.frame)return false;
                const auto After=W::encode({Packet->geometry,*Seed,Packet->assembly},W::Profile::Legacy,Transport,Mode);
                if(!After||*After!=*Encoded)return false;
                if(Inject){if(Result!=C::Receive::Reseeded)return false;Corrected=true;}
                ++Corrections;
            }
            return true;
        };
        if(bSupportLoss){
            using pwg::traversal::BeamTransition;
            using pwg::traversal::EAstBeamTransition;
            bool HostBeam=false,APBeam=false;
            unsigned Enters=0,Exits=0,UnsupportedApproach=0,AirIntervals=0;
            float ApproachMin=World.pose(Pawn).p.z,ApproachMax=ApproachMin,AirPeak=ApproachMin;
            const auto Axis=Lane->MovementValue(0.,-1.,0.);BMC(Axis);
            auto Pair=[&](int32 Value,FPWGv3AstBeamRead& H,FPWGv3AstBeamRead& A){
                const auto* Before=AP.gameplay(Roster,Installed);if(!Before)return false;
                const auto It=std::find_if(Before->bodies.begin(),Before->bodies.end(),[&](const auto& B){return B.key==Pawn;});
                if(It==Before->bodies.end())return false;
                const auto P=World.pose(Pawn);const auto G=World.ground(Pawn),AG=AP.ground(Pawn,Roster,Installed);
                const auto NativeSupport=[&](const auto& Cnt){return Cnt.support==Support&&FMath::IsFinite(Cnt.nz)&&Cnt.nz>=.9f;};
                if(!ReadBeamContact(*AuthorityLane,FVector(P.p.x,0,P.p.z),Value,NativeSupport(G),H,
                        [&](D::XZ Start,D::XZ Delta){return World.beamEntryRay(Pawn,Support,Start,Delta);})||
                   !ReadBeamContact(*ClientLane,FVector(It->pose.p.x,0,It->pose.p.z),Value,NativeSupport(AG),A,
                        [&](D::XZ Start,D::XZ Delta){return AP.beamEntryRay(Pawn,Support,Start,Delta,Roster,Installed);}))return false;
                if(H.bReady!=A.bReady||H.bSupported!=A.bSupported||H.bCanEnter!=A.bCanEnter||H.bAtEnd!=A.bAtEnd||
                   !H.Direction.Equals(A.Direction,1.e-6)||!H.bReady)return false;
                const auto HChange=BeamTransition(H,!HostBeam,HostBeam,false);
                const auto AChange=BeamTransition(A,!APBeam,APBeam,false);
                if(HChange!=AChange)return false;
                if(HChange==EAstBeamTransition::Enter){HostBeam=APBeam=true;++Enters;}
                if(HChange==EAstBeamTransition::Exit){HostBeam=APBeam=false;++Exits;}
                if(HChange!=EAstBeamTransition::None)
                    Test.AddInfo(FString::Printf(TEXT("BEAM_TECH_TRANSITION profile=%u recipient=%llu frame=%llu x=%.5f z=%.5f transition=%d support=%d end=%d"),
                        Resolution,(unsigned long long)Recipient,(unsigned long long)World.tick(),P.p.x,P.p.z,int(HChange),int(H.bSupported),int(H.bAtEnd)));
                // Both original callers agree about exiting; the walk
                // function alone must never initiate an entry.
                return BeamTransition(H,!HostBeam,HostBeam,true)==EAstBeamTransition::None&&
                       BeamTransition(A,!APBeam,APBeam,true)==EAstBeamTransition::None;
            };
            FPWGv3AstBeamRead H,A;
            BMC(Pair(*Axis,H,A)&&!HostBeam&&!APBeam&&!H.bSupported);
            // Ordinary reverse entry, no jump. Measure all fixed native
            // intervals, including a temporarily missing ground contact.
            // Do not change the historical strict-continuity test.
            for(int I=0;I<160;++I){
                const float X=World.pose(Pawn).p.x,Delta=Mid-X;
                // Test-only approach controller; native owner still integrates all motion.
                BMC(Advance(FMath::Abs(Delta)<1.f?0.f:FMath::Clamp(Delta*5.f,-165.f,165.f),0.f));
                const auto P=World.pose(Pawn);
                ApproachMin=FMath::Min(ApproachMin,P.p.z);ApproachMax=FMath::Max(ApproachMax,P.p.z);
                UnsupportedApproach+=!World.ground(Pawn).support.id;
                BMC(Pair(*Axis,H,A));
                if(HostBeam&&FMath::Abs(P.p.x-Mid)<12.f&&FMath::Abs(P.v.x)<1.f)break;
            }
            Test.AddInfo(FString::Printf(TEXT("BEAM_REVERSE_APPROACH profile=%u recipient=%llu min_z=%.6f max_z=%.6f unsupported=%u final_x=%.6f final_vx=%.6f"),
                Resolution,(unsigned long long)Recipient,ApproachMin,ApproachMax,UnsupportedApproach,World.pose(Pawn).p.x,World.pose(Pawn).v.x));
            BMC(HostBeam&&APBeam&&Enters==1&&Exits==0&&H.bSupported&&H.bCanEnter&&!H.bAtEnd);
            BMC(FMath::Abs(World.pose(Pawn).p.x-Mid)<12.f&&ApproachMax-ApproachMin<2.f);
            const float XBeforeJump=World.pose(Pawn).p.x;
            bool bLost=false,bReturned=false;
            // Deliberate vertical departure *from* a confirmed active
            // beam. This tests loss, not an artificial jump-on entry.
            for(int I=0;I<150;++I){
                BMC(Advance(0.f,I==0?484.320f:0.f));
                const auto P=World.pose(Pawn);
                BMC(FMath::Abs(P.p.x-XBeforeJump)<2.f&&Lane->IsNativeTransitionInterior(FVector(P.p.x,0,P.p.z)));
                BMC(Pair(0,H,A));
                AirPeak=FMath::Max(AirPeak,P.p.z);
                if(!H.bSupported){
                    bLost=true;++AirIntervals;
                    BMC(!HostBeam&&!APBeam&&!H.bAtEnd&&!H.bCanEnter&&Exits==1&&Enters==1);
                }else if(bLost){
                    bReturned=HostBeam&&APBeam&&Enters==2&&Exits==1;
                    BMC(bReturned);break;
                }
            }
            BMC(bLost&&bReturned&&AirIntervals>0&&AirPeak-ApproachMax>20.f);
            Test.AddInfo(FString::Printf(TEXT("BEAM_ACTIVE_LOSS_REACQUIRE profile=%u recipient=%llu unsupported=%u peak=%.6f"),
                Resolution,(unsigned long long)Recipient,AirIntervals,AirPeak));
            // Finish by moving onto real left terrain. Only one normal
            // endpoint exit; the loss and reacquisition above are separate.
            bool bLeftFloor=false;
            for(int I=0;I<180;++I){
                const auto P=World.pose(Pawn);
                BMC(Advance(HostBeam?-60.f:(P.p.x>Left-75.f?-165.f:0.f),0.f));
                BMC(Pair(*Axis,H,A));
                const auto G=World.ground(Pawn);const auto Now=World.pose(Pawn);
                if(Now.p.x<Left-35.f&&G.support.id&&G.support!=Support&&G.nz>.9f&&FMath::Abs(Now.v.x)<1.f){bLeftFloor=true;break;}
            }
            BMC(bLeftFloor&&!HostBeam&&!APBeam&&Enters==2&&Exits==2);
            BMC(EntryPair(false)&&EntryReads==2);
            Test.AddInfo(FString::Printf(TEXT("BEAM_REVERSE_LOSS_PASS profile=%u recipient=%llu entries=%u exits=%u steps=%u receipts=%u"),
                Resolution,(unsigned long long)Recipient,Enters,Exits,Steps,Corrections));
            ++Passed;continue;
        }
        bool Airborne=false,Landed=false;unsigned JumpTicks=0;
        for(;JumpTicks<100&&!Landed;++JumpTicks){
            const auto Pose=World.pose(Pawn);
            const float Speed=Direction*(Direction*(Pose.p.x-Mid)<-4.f?165.f:0.f);
            BMC(Advance(Speed,!bWalkOn&&JumpTicks==0?484.320f:0.f));
            const auto Now=World.pose(Pawn);const auto Ground=World.ground(Pawn);
            Airborne|=!Ground.support.id;Peak=FMath::Max(Peak,Now.p.z-86.f);
            Landed=(bWalkOn?std::abs(Now.p.z-86.f-Top)<2.f:Airborne&&Peak>Top)&&Ground.support==Support&&Ground.nz>.9f;
        }
        BMC(Landed&&ClientLanded);
        if(bWalkOn)BMC(!Airborne&&std::abs(Peak-Top)<2.f);
        const auto Land=World.pose(Pawn);unsigned Walk=0;
        for(;Walk<90&&Direction*(World.pose(Pawn).p.x-Mid)<-20.f;++Walk){
            const auto Pose=World.pose(Pawn);const FVector P(Pose.p.x,0,Pose.p.z);
            const auto Move=Lane->WalkInput(P,Direction);const auto Probe=Lane->DesiredProbe(P,Direction);
            BMC(Move&&Probe&&!Move->bEndOfBeam&&Lane->HasAuthoredSupport(*Probe)&&World.ground(Pawn).support==Support);
            BMC(Advance(float(Move->AxisX*60.),0.f,Walk==5));
        }
        for(int I=0;I<20;++I){BMC(World.ground(Pawn).support==Support);BMC(Advance(0,0));}
        BMC(World.ground(Pawn).support==Support&&std::abs(World.pose(Pawn).v.x)<1.f);
        if(!Corrected&&bWalkOn){BMC(Advance(0,0));BMC(Advance(Direction*60.f,0,true));for(int I=0;I<20;++I)BMC(Advance(0,0));}
        BMC(Corrected&&World.ground(Pawn).support==Support);
        BMC(EntryPair(true));
        bool EndIntent=false,FloorAgain=false;
        for(int I=0;I<180&&!EndIntent;++I){
            const auto Pose=World.pose(Pawn);const FVector P(Pose.p.x,0,Pose.p.z);
            const auto Move=Lane->WalkInput(P,Direction);const auto Probe=Lane->DesiredProbe(P,Direction);
            BMC(Move&&Probe&&World.ground(Pawn).support==Support);
            if(Move->bEndOfBeam||!Lane->HasAuthoredSupport(*Probe)){EndIntent=true;break;}
            BMC(Advance(float(Move->AxisX*60.),0.f));
        }
        BMC(EndIntent);
        for(int I=0;I<140&&!FloorAgain;++I){
            BMC(Advance(Direction*165.f,0.f));
            const auto G=World.ground(Pawn);FloorAgain=G.support.id&&G.support!=Support&&G.nz>.9f;
        }
        BMC(FloorAgain);
        // Reconcile the actual final owner receipt before comparing reads.
        const auto FinalReceipt=Capture();BMC(FinalReceipt);
        const auto FinalBytes=W::encode(*FinalReceipt,W::Profile::Legacy,Transport,Mode);BMC(FinalBytes);
        const auto FinalResult=AP.receive(*FinalBytes,Roster,Installed);
        BMC(FinalResult==C::Receive::Reused||FinalResult==C::Receive::Reseeded||FinalResult==C::Receive::Restored);
        BMC(EntryPair(false)&&EntryReads==3);
        Test.AddInfo(FString::Printf(TEXT("BEAM_OWNER_PASS profile=%u side=%d recipient=%llu landing_x=%.5f peak=%.5f steps=%u corrections=%u forced=%d AP_landed=%d"),
            Resolution,Direction,(unsigned long long)Recipient,Land.p.x,Peak,Steps,Corrections,int(Corrected),int(ClientLanded)));
        ++Passed;
    }
#undef BMC
    Test.TestEqual(TEXT("actual authored owner, NP10 native prediction, landing/exit, correction"),Passed,4u);
    return Passed==4;
}
}
bool FPWGv3AuthoredBeamOwnerPrediction::RunTest(const FString&){return RunBeamOwnerPrediction(*this,false);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3AuthoredBeamWalkOn,
    "PWGv3.GP040.C10.AuthoredBeamWalkOn",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPWGv3AuthoredBeamWalkOn::RunTest(const FString&){return RunBeamOwnerPrediction(*this,true);}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3AuthoredBeamReverseLoss,
    "PWGv3.GP040.C10.AuthoredBeamReverseLoss",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPWGv3AuthoredBeamReverseLoss::RunTest(const FString&){return RunBeamOwnerPrediction(*this,true,true);}
#endif