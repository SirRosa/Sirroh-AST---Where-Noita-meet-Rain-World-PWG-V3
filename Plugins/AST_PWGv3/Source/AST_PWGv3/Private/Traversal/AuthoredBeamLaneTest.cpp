#include "WorldField/Traversal/AuthoredBeamLaneUE.h"
#include "Physics2D/GP020D32/World32.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3AuthoredBeamLaneTest,
    "PWGv3.GP040.C10.AuthoredBeamLane",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPWGv3AuthoredBeamLaneTest::RunTest(const FString& Parameters){
    using namespace pwg::field::traversal32::authored;
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/POIKit/Catalog/DT_UserShaftModules.DT_UserShaftModules"));
    if(!TestNotNull(TEXT("published shaft table"),Table))return false;
    const FName Row(TEXT("L_POI_Shaft_S_U_6a1260_ENTRANCE_01_Background_Layer0"));
    const FName Local(TEXT("BeamActor_C_2"));
    const FString Instance(TEXT("GP040/C10/BeamSourceTest"));
    const auto Off=DescribeSectionBeam(*Table,Row,Instance,Local,FTransform::Identity,0.);
    TestFalse(TEXT("unplaced source at Y=-20 is not the native lane"),bool(Off));
    // Independently supplied explicit fixture translation, never a hidden
    // snap in the descriptor; the source package stays unchanged.
    const FTransform Placement(FQuat::Identity,FVector(0,20,0));
    const auto Beam=DescribeSectionBeam(*Table,Row,Instance,Local,Placement,0.);
    if(!TestTrue(TEXT("actual tagged published BeamActor lane"),bool(Beam)))return false;
    AddInfo(FString::Printf(TEXT("GP040_BEAM_SOURCE section=%s local=%s component=%s a=%s b=%s supports=%d"),
        *Beam->Section.GetLongPackageName(),*Beam->LocalId.ToString(),*Beam->ComponentId.ToString(),
        *Beam->A.ToString(),*Beam->B.ToString(),Beam->CollisionComponents.Num()));
    const auto Forward=Beam->MovementValue(0.,1.,0.);
    const auto Back=Beam->MovementValue(0.,-1.,0.);
    const auto Dead=Beam->MovementValue(0.,.25,0.);
    const auto ReverseCamera=Beam->MovementValue(0.,1.,180.);
    TestTrue(TEXT("original strict signed input"),Forward&&Back&&Dead&&ReverseCamera&&
        *Forward==1&&*Back==-1&&*Dead==0&&*ReverseCamera==-1);
    const FVector Mid=(Beam->A+Beam->B)*.5;
    const auto Ahead=Beam->DesiredProbe(Mid+FVector(0,0,86),1);
    const auto Behind=Beam->DesiredProbe(Mid+FVector(0,0,86),-1);
    TestTrue(TEXT("original directional probe positions"),Ahead&&Behind&&
        Ahead->Equals(Mid+FVector(5,0,0),1.e-6)&&Behind->Equals(Mid-FVector(5,0,0),1.e-6));
    TestFalse(TEXT("off-lane actor cannot be silently centered"),bool(Beam->DesiredProbe(Mid+FVector(0,1,86),1)));
    const auto Move=Beam->WalkInput(Mid+FVector(0,0,86),1);
    const auto BackMove=Beam->WalkInput(Mid+FVector(0,0,86),-1);
    const auto Stop=Beam->WalkInput(Mid+FVector(0,0,86),0);
    const auto ExitLeft=Beam->WalkInput(Beam->A+FVector(0,0,86),-1);
    const auto ExitRight=Beam->WalkInput(Beam->B+FVector(0,0,86),1);
    const auto ReachEnd=Beam->WalkInput(Beam->B+FVector(-1,0,86),1);
    TestTrue(TEXT("native planar command preserves original normalized movement and strict endpoint exit"),
        Move&&BackMove&&Stop&&ExitLeft&&ExitRight&&ReachEnd&&
        Move->AxisX==1.&&!Move->bEndOfBeam&&BackMove->AxisX==-1.&&!BackMove->bEndOfBeam&&
        Stop->AxisX==0.&&!Stop->bEndOfBeam&&ExitLeft->AxisX==0.&&ExitLeft->bEndOfBeam&&
        ExitRight->AxisX==0.&&ExitRight->bEndOfBeam&&ReachEnd->AxisX==1.&&!ReachEnd->bEndOfBeam);
    TestFalse(TEXT("beam movement rejects lateral displacement"),bool(Beam->WalkInput(Mid+FVector(0,1,86),1)));
    // Inspect the actual source geometry; no substitute collider. A
    // missing/unsupported source is a real test failure, not a fake PASS.
    if(!TestTrue(TEXT("complete simple authored collision projection"),bool(Beam->SupportSpans)))return false;
    for(const auto& S:*Beam->SupportSpans)AddInfo(FString::Printf(
        TEXT("GP040_BEAM_SPAN component=%s shape=%d x=(%.9f,%.9f) z=%.9f collapsed=%d"),
        *S.Component.ToString(),S.ShapeIndex,S.MinX,S.MaxX,S.TopZ,int32(S.bCollapsedEndpoint)));
    TestTrue(TEXT("entire original chord supported by actual nondegenerate spans"),
        Beam->HasAuthoredSupport(Beam->A)&&Beam->HasAuthoredSupport(Beam->B));
    for(const auto& S:*Beam->SupportSpans)if(S.bCollapsedEndpoint)
        TestTrue(TEXT("collapsed final component has no independent walking span"),
            S.MinX==S.MaxX&&FMath::IsNearlyEqual(S.MinX,Beam->B.X,1.e-6));
    TestTrue(TEXT("actual tagged source supports both original directional probes"),
        Ahead&&Behind&&Beam->HasAuthoredSupport(*Ahead)&&Beam->HasAuthoredSupport(*Behind));
    TestFalse(TEXT("distant probe is not supported"),Beam->HasAuthoredSupport(Mid+FVector(100000,0,0)));
    TestFalse(TEXT("off-lane probe cannot be snapped"),Beam->HasAuthoredSupport(Mid+FVector(0,1,0)));
    const auto Section=Beam->ExactStaticSection();
    if(!TestTrue(TEXT("entire original deformed collision union is a rectangular planar section"),bool(Section)))return false;
    AddInfo(FString::Printf(TEXT("GP040_BEAM_EXACT_SECTION x=(%.9f,%.9f) z=(%.9f,%.9f)"),
        Section->MinX,Section->MaxX,Section->BottomZ,Section->TopZ));
    // Cold isolated native physics review, never a new live writer.
    // The box is the proved exact union of this loaded authored asset.
    // Walk intents go through the existing native ground motor only.
    for(int Direction:{-1,1}){
        d32::World World(1);const d32::Key Pawn{1,1},Support{1,2};
        const d32::XZ Center{float((Section->MinX+Section->MaxX)*.5),float((Section->BottomZ+Section->TopZ)*.5)};
        const d32::XZ Half{float((Section->MaxX-Section->MinX)*.5),float((Section->TopZ-Section->BottomZ)*.5)};
        if(!TestTrue(TEXT("native exact source registration and real capsule"),
            World.capsule(Pawn,{Center.x-float(Direction*20),float(Section->TopZ+87)},30,86,80)&&
            World.box(Support,Center,Half,0,true,.7f)&&World.setPawn(Pawn)&&World.capture()))return false;
        auto Step=[&](float Speed){
            d32::Command Drive;Drive.type=d32::Command::Drive;Drive.key=Pawn;Drive.value=Speed;Drive.active=Speed!=0;
            return World.step(World.tick()+1,{Drive})&&World.capture();
        };
        for(int I=0;I<25;++I)if(!Step(0.))return false;
        if(!TestTrue(TEXT("real native ground contact is the authored support key"),
            World.ground(Pawn).support==Support&&World.ground(Pawn).nz>.9f))return false;
        const auto Entry=World.pose(Pawn);
        const uint64 Before=World.tick();
        std::vector<uint64> Hashes;std::vector<float> Speeds;
        auto Advance=[&](int Value){
            const auto Pose=World.pose(Pawn);
            const FVector P(Pose.p.x,0,Pose.p.z);
            const auto Probe=Beam->DesiredProbe(P,Value);
            const auto Move=Beam->WalkInput(P,Value);
            if(!Probe||!Move||World.ground(Pawn).support!=Support||
               Move->bEndOfBeam||!Beam->HasAuthoredSupport(*Probe))return false;
            const float Speed=float(Move->AxisX*60.);
            if(!Step(Speed))return false;
            Speeds.push_back(Speed);Hashes.push_back(World.stateHash());return true;
        };
        for(int I=0;I<38;++I)if(!Advance(Direction))return false;
        for(int I=0;I<20;++I)if(!Advance(0))return false;
        const auto End=World.pose(Pawn);
        if(!TestTrue(TEXT("native beam walk stays supported, moves and stops"),
            World.ground(Pawn).support==Support&&Direction*(End.p.x-Entry.p.x)>10.f&&std::abs(End.v.x)<1.f))return false;
        if(!TestTrue(TEXT("restore exact native entry"),World.restore(Before)))return false;
        for(size_t I=0;I<Speeds.size();++I)
            if(!TestTrue(TEXT("native beam forward/replay state equality"),Step(Speeds[I])&&World.stateHash()==Hashes[I]))return false;
        // Continue ordinary native movement to the original 5cm
        // directional support boundary; stop issuing beam intent there.
        bool Exited=false;
        for(int I=0;I<160;++I){
            const auto Pose=World.pose(Pawn);const FVector P(Pose.p.x,0,Pose.p.z);
            const auto Probe=Beam->DesiredProbe(P,Direction);const auto ExitIntent=Beam->WalkInput(P,Direction);
            if(!Probe||!ExitIntent)return false;
            if(ExitIntent->bEndOfBeam||!Beam->HasAuthoredSupport(*Probe)){
                Exited=true;break;
            }
            if(World.ground(Pawn).support!=Support||!Step(float(ExitIntent->AxisX*60.)))return false;
        }
        if(!TestTrue(TEXT("original forward probe releases beam intent at endpoint"),Exited))return false;
        AddInfo(FString::Printf(TEXT("GP040_BEAM_NATIVE direction=%d source=%llu entry=%.6f end=%.6f exit=%.6f replay=%d"),
            Direction,(unsigned long long)Support.id,Entry.p.x,End.p.x,World.pose(Pawn).p.x,int32(Hashes.size())));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3BeamEndpointState,
    "PWGv3.GP040.C10.BeamEndpointState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPWGv3BeamEndpointState::RunTest(const FString&){
    using namespace pwg::field::traversal32::authored;
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/POIKit/Catalog/DT_UserShaftModules.DT_UserShaftModules"));
    if(!TestNotNull(TEXT("published shaft table"),Table))return false;
    const auto Beam=DescribeSectionBeam(*Table,FName(TEXT("L_POI_Shaft_S_U_6a1260_ENTRANCE_01_Background_Layer0")),
        FString(TEXT("GP040/C10/BeamEndpointState")),FName(TEXT("BeamActor_C_2")),
        FTransform(FQuat::Identity,FVector(0,20,-255)),0.);
    if(!TestTrue(TEXT("actual authored rectangular source"),bool(Beam)))return false;
    const auto Section=Beam->ExactStaticSection();
    if(!TestTrue(TEXT("exact authored static section"),bool(Section)))return false;
    const double L=Section->MinX,R=Section->MaxX,Mid=(L+R)*.5;
    const double Z=Section->TopZ+86.;
    for(double X:{L-20.,L,L+.5,L+1.,R-1.,R-.5,R,R+20.}){
        const FVector Center(X,0,Z);
        TestFalse(TEXT("boundary or outside cannot re-enter even with clamped neutral probe"),Beam->IsNativeTransitionInterior(Center));
        for(int Value:{-1,0,1}){
            const auto Walk=Beam->WalkInput(Center,Value);
            TestTrue(TEXT("actual original direction may differ; state boundary remains closed"),Walk.IsSet()&&!Beam->IsNativeTransitionInterior(Center));
        }
    }
    for(double X:{L+1.01,Mid,R-1.01}){
        const FVector Center(X,0,Z);
        const auto Probe=Beam->DesiredProbe(Center,0);
        TestTrue(TEXT("interior re-admission uses real authored support"),Beam->IsNativeTransitionInterior(Center)&&Probe&&Beam->HasAuthoredSupport(*Probe));
    }
    TestFalse(TEXT("off-lane centre cannot enter"),Beam->IsNativeTransitionInterior(FVector(Mid,1,Z)));
    AddInfo(FString::Printf(TEXT("GP040_BEAM_ENDPOINT_STATE exact=(%.3f,%.3f) interior=(%.3f,%.3f)"),L,R,L+1.,R-1.));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3AuthoredBeamJumpLanding,
    "PWGv3.GP040.C10.AuthoredBeamJumpLanding",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPWGv3AuthoredBeamJumpLanding::RunTest(const FString&){
    using namespace pwg::field::traversal32::authored;
#define BEAM_CHECK(x) do{if(!TestTrue(TEXT(#x),bool(x)))return false;}while(false)
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/POIKit/Catalog/DT_UserShaftModules.DT_UserShaftModules"));
    BEAM_CHECK(Table);
    // Exact same authored source and explicit section placement as CP509
    // real MP owner contract; no replacement collider or changed asset.
    const auto Beam=DescribeSectionBeam(*Table,FName(TEXT("L_POI_Shaft_S_U_6a1260_ENTRANCE_01_Background_Layer0")),
        FString(TEXT("GP040/C10/BeamJumpLanding")),FName(TEXT("BeamActor_C_2")),
        FTransform(FQuat::Identity,FVector(0,20,-160)),0.);
    BEAM_CHECK(Beam);
    const auto Section=Beam->ExactStaticSection();BEAM_CHECK(Section);
    BEAM_CHECK(Section->MinX==300.&&Section->MaxX==400.&&Section->BottomZ==120.&&Section->TopZ==125.);
    constexpr float Radius=30.,HalfHeight=86.,Mass=80.;
    // Measured existing AST proposed jump speed in CP109 host trace,
    // also reproduces CP511 measured apex foot148.507. Not a new profile.
    constexpr float Jump=484.320f,Gait=165.f;
    const float Left=float(Section->MinX),Right=float(Section->MaxX),Top=float(Section->TopZ),Bottom=float(Section->BottomZ);
    const float Mid=(Left+Right)*.5f;
    unsigned Passed=0;
    for(int Direction:{-1,1}){
        d32::World World(1);const d32::Key Pawn{1,1},Floor{1,2},Support{1,3};
        BEAM_CHECK(World.capsule(Pawn,{Direction>0?Left-Radius:Right+Radius,117},Radius,HalfHeight,Mass));
        // The isolated native seam's existing ordinary floor is at z30.
        BEAM_CHECK(World.box(Floor,{Mid,-20},{1280,50},0,true,.7f));
        BEAM_CHECK(World.box(Support,{Mid,(Top+Bottom)*.5f},{(Right-Left)*.5f,(Top-Bottom)*.5f},0,true,.7f));
        BEAM_CHECK(World.setPawn(Pawn)&&World.capture());
        auto Step=[&](float Speed,float Up){
            d32::Command Drive;Drive.type=d32::Command::Drive;Drive.key=Pawn;Drive.value=Speed;Drive.active=Speed!=0;
            d32::Command Impulse;Impulse.type=d32::Command::Jump;Impulse.key=Pawn;Impulse.value=Up;
            return World.step(World.tick()+1,{Drive,Impulse})&&World.capture();
        };
        for(int I=0;I<30;++I)BEAM_CHECK(Step(0,0));
        BEAM_CHECK(World.ground(Pawn).support==Floor);
        const uint64 Before=World.tick();
        struct Row{float Speed,Up;uint64 Hash;};
        std::vector<Row> Rows;
        auto Advance=[&](float Speed,float Up){
            if(!Step(Speed,Up))return false;
            Rows.push_back({Speed,Up,World.stateHash()});return true;
        };
        bool Airborne=false,Cleared=false,Landed=false;
        float Peak=-1000.;int JumpTicks=0;
        for(;JumpTicks<100&&!Landed;++JumpTicks){
            const auto P=World.pose(Pawn);
            const float Speed=Direction*(Direction*(P.p.x-Mid)<-4?Gait:0.f);
            BEAM_CHECK(Advance(Speed,JumpTicks==0?Jump:0.f));
            const auto Now=World.pose(Pawn);const auto G=World.ground(Pawn);
            Airborne|=!G.support.id;Cleared|=Now.p.z-HalfHeight>Top;
            Peak=FMath::Max(Peak,Now.p.z-HalfHeight);
            Landed=Airborne&&Cleared&&G.support==Support&&G.nz>.9f;
        }
        BEAM_CHECK(Landed);
        const auto Entry=World.pose(Pawn);
        int WalkTicks=0;
        for(;WalkTicks<90&&Direction*(World.pose(Pawn).p.x-Mid)<-20;++WalkTicks){
            const auto P=World.pose(Pawn);
            const FVector Position(P.p.x,0,P.p.z);
            const auto Move=Beam->WalkInput(Position,Direction);
            const auto Probe=Beam->DesiredProbe(Position,Direction);
            BEAM_CHECK(Move&&Probe&&!Move->bEndOfBeam&&Move->AxisX==Direction&&
                Beam->HasAuthoredSupport(*Probe)&&World.ground(Pawn).support==Support);
            // Existing CP507 isolated beam-walk motor speed, not an
            // assertion of original gameplay gait or BPC activation.
            BEAM_CHECK(Advance(float(Move->AxisX*60.),0));
        }
        for(int I=0;I<20;++I){
            const auto P=World.pose(Pawn);const auto Stop=Beam->WalkInput(FVector(P.p.x,0,P.p.z),0);
            BEAM_CHECK(Stop&&Stop->AxisX==0.&&!Stop->bEndOfBeam&&World.ground(Pawn).support==Support);
            BEAM_CHECK(Advance(0,0));
        }
        const auto End=World.pose(Pawn);
        BEAM_CHECK(Direction*(End.p.x-Mid)>=-25&&std::abs(End.v.x)<1.&&World.ground(Pawn).support==Support);
        BEAM_CHECK(World.restore(Before));
        for(const auto& R:Rows)BEAM_CHECK(Step(R.Speed,R.Up)&&World.stateHash()==R.Hash);
        AddInfo(FString::Printf(TEXT("GP040_BEAM_JUMP_LANDING side=%d peak_foot=%.6f landing_x=%.6f stop_x=%.6f jump_ticks=%d walk_ticks=%d replay=%d actual_support=%llu"),
            Direction,Peak,Entry.p.x,End.p.x,JumpTicks,WalkTicks,int32(Rows.size()),(unsigned long long)Support.id));
        ++Passed;
    }
#undef BEAM_CHECK
    TestEqual(TEXT("both directions actual authored jump/landing/walk/replay"),Passed,2u);
    return true;
}
#endif
