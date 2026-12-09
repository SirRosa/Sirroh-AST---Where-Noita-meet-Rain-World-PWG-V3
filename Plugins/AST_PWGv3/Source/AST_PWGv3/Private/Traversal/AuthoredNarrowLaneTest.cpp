#include "WorldField/Traversal/AuthoredNarrowLaneUE.h"
#include "Physics2D/GP020D32/World32.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGv3AuthoredNarrowLaneTest,
    "PWGv3.GP040.C10.AuthoredNarrowLane",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FPWGv3AuthoredNarrowLaneTest::RunTest(const FString& Parameters){
    using namespace pwg::field::traversal32::authored;
    const FName Local(TEXT("NarrowPassageActor_C_0"));
    const FString Instance(TEXT("GP040/C10/NarrowSourceTest"));
    const TCHAR* Sources[]{
        TEXT("/Game/POIKit/L_AST_Showcase_PWG.L_AST_Showcase_PWG"),
        TEXT("/AST_StateManager/Maps/ShowcaseMap.ShowcaseMap")};
    TOptional<FNarrowLane> First;
    for(const TCHAR* Source:Sources){
        const FSoftObjectPath Path(Source);
        TestFalse(TEXT("unplaced source cannot be silently snapped to Y=0"),
            bool(DescribeNarrowSource(Path,Instance,Local,FTransform::Identity,0.)));
        // CP520 read-only actual source audit captured this original Y.
        const auto Raw=DescribeNarrowSource(Path,Instance,Local,FTransform::Identity,3549.461433);
        if(!TestTrue(TEXT("actual original authored actor, chord and two query-only boxes"),bool(Raw)))return false;
        // Independently supplied explicit fixture translation. No source
        // change, no fabricated wall or contact. Align only metadata.
        const FTransform Placement(FQuat::Identity,FVector(100,0,30)-Raw->A);
        const auto Lane=DescribeNarrowSource(Path,Instance,Local,Placement,0.);
        if(!TestTrue(TEXT("explicit XZ lane placement"),bool(Lane)))return false;
        AddInfo(FString::Printf(TEXT("GP040_NARROW_SOURCE section=%s local=%s spline=%s length=%.9f a=%s b=%s start=%s end=%s half=%s"),
            *Lane->Section.GetLongPackageName(),*Lane->LocalId.ToString(),*Lane->Spline.ToString(),Lane->Length(),
            *Lane->A.ToString(),*Lane->B.ToString(),*Lane->Start.Component.ToString(),*Lane->End.Component.ToString(),
            *Lane->Start.Half.ToString()));
        TestTrue(TEXT("exact original endpoint identities and source extent"),
            Lane->Start.Component==TEXT("NODE_AddBoxComponent-1")&&Lane->End.Component==TEXT("NODE_AddBoxComponent-2")&&
            Lane->Start.Half.Equals(FVector(32,20,85),1.e-6)&&Lane->End.Half.Equals(FVector(32,20,85),1.e-6)&&
            FMath::IsNearlyEqual(Lane->Length(),500.042388916,.01)&&Lane->A.Equals(FVector(100,0,30),1.e-6));
        const FVector D=(Lane->B-Lane->A)/Lane->Length();
        const auto EntryA=Lane->Entry(Lane->Start.Component),EntryB=Lane->Entry(Lane->End.Component);
        TestTrue(TEXT("original 30cm interior entry from either endpoint"),
            EntryA&&EntryB&&EntryA->Equals(Lane->A+D*30.,1.e-6)&&EntryB->Equals(Lane->B-D*30.,1.e-6));
        TestFalse(TEXT("wrong endpoint identity unavailable"),bool(Lane->Entry(TEXT("NotAnAuthoredComponent"))));
        const auto Forward=Lane->MovementValue(0.,1.,0.),Back=Lane->MovementValue(0.,-1.,0.);
        const auto Dead=Lane->MovementValue(0.,.25,0.),Reverse=Lane->MovementValue(0.,1.,180.);
        TestTrue(TEXT("original strict signed input and reversed camera"),
            Forward&&Back&&Dead&&Reverse&&*Forward==1&&*Back==-1&&*Dead==0&&*Reverse==-1);
        const auto L=Lane->Length();const auto Center=Lane->A+D*(L*.5)+FVector(0,0,86);
        const auto Go=Lane->EndpointIntent(Center,1),BackGo=Lane->EndpointIntent(Center,-1);
        const auto Stop=Lane->EndpointIntent(Center,0);
        const auto Left=Lane->EndpointIntent(Lane->A+D*20.5+FVector(0,0,86),-1);
        const auto Right=Lane->EndpointIntent(Lane->B-D*20.5+FVector(0,0,86),1);
        const auto Inside=Lane->EndpointIntent(Lane->A+D*21.5+FVector(0,0,86),-1);
        // Original normalized input is scaled by .6; compare the actual
        // scalar and decision independently rather than one composite.
        auto Check=[&](const TCHAR* Name,const TOptional<FNarrowLane::FIntent>& V,double Axis,bool End){
            if(!TestTrue(Name,bool(V)))return;
            AddInfo(FString::Printf(TEXT("GP040_NARROW_INTENT %s axis=%.17g end=%d"),Name,V->AxisX,int32(V->bEnd)));
            TestEqual(FString(Name)+TEXT(" axis"),V->AxisX,Axis);
            TestEqual(FString(Name)+TEXT(" end"),V->bEnd,End);
        };
        Check(TEXT("interior forward"),Go,.6,false);
        Check(TEXT("interior backward"),BackGo,-.6,false);
        Check(TEXT("interior idle"),Stop,0.,false);
        Check(TEXT("outward left"),Left,0.,true);
        Check(TEXT("outward right"),Right,0.,true);
        Check(TEXT("inside threshold"),Inside,-.6,false);
        Check(TEXT("near left inward"),Lane->EndpointIntent(Lane->A+D*10.+FVector(0,0,86),1),.6,false);
        Check(TEXT("near right inward"),Lane->EndpointIntent(Lane->B-D*10.+FVector(0,0,86),-1),-.6,false);
        Check(TEXT("near left idle"),Lane->EndpointIntent(Lane->A+D*10.+FVector(0,0,86),0),0.,false);
        TestFalse(TEXT("off-lane pawn refused rather than centered by this reader"),
            bool(Lane->EndpointIntent(Center+FVector(0,1,0),1)));
        if(Path.GetLongPackageName()==TEXT("/Game/POIKit/L_AST_Showcase_PWG")){
            const auto Solids=ReadNarrowSolids(*Lane,Placement);
            if(!TestTrue(TEXT("actual surrounding simple collision source"),bool(Solids)))return false;
            int32 Side=0,Roof=0,Floor=0;
            for(const auto& S:*Solids){
                AddInfo(FString::Printf(TEXT("GP040_NARROW_SOLID actor=%s shape=%d lane=%d rect=%d min=%s max=%s section=(%.9f,%.9f,%.9f,%.9f)"),
                    *S.Actor.ToString(),S.Shape,int32(S.bIntersectsLane),int32(S.bRectangle),*S.Min.ToString(),*S.Max.ToString(),
                    S.MinX,S.MaxX,S.BottomZ,S.TopZ));
                if(S.Actor==TEXT("StaticMeshActor_67")||S.Actor==TEXT("StaticMeshActor_68")){
                    TestFalse(TEXT("lateral authored wall excluded from exact XZ plane"),S.bIntersectsLane);++Side;
                }else if(S.Actor==TEXT("StaticMeshActor_69")){
                    TestTrue(TEXT("actual roof convex section spans lane and leaves capsule height"),
                        S.bIntersectsLane&&S.Hull.Num()>=3&&S.MinX<=Lane->A.X+1.&&S.MaxX>=Lane->B.X-1.&&S.BottomZ>=Lane->A.Z+172.);
                    ++Roof;
                }else if(S.Actor==TEXT("StaticMeshActor_76")){
                    TestTrue(TEXT("actual floor convex section spans lane below original entry"),
                        S.bIntersectsLane&&S.Hull.Num()>=3&&S.MinX<=Lane->A.X&&S.MaxX>=Lane->B.X&&S.TopZ<=Lane->A.Z+1.);
                    ++Floor;
                }
            }
            TestTrue(TEXT("both lateral walls, original roof and original floor sections identified"),Side>=2&&Roof>=1&&Floor>=1);
            // Isolated native physical review of the exact source convex
            // contour. Existing native chain segment primitive, correct
            // exterior normals, no new live writer or fitted rectangle.
            for(int Direction:{-1,1}){
                d32::World Native(1);
                const d32::Key Pawn{1,1};
                const auto Initial=Direction>0?EntryA:EntryB;
                // World::newKey requires strictly increasing IDs.
                if(!Initial||!TestTrue(TEXT("actual native capsule in original entry region"),
                    Native.capsule(Pawn,{float(Initial->X),float(Initial->Z+86.)},30,86,80)))return false;
                uint64_t NextKey=2;
                std::vector<d32::Key> FloorEdges,RoofEdges;
                double MaxQuantizationError=0.;
                for(const auto& S:*Solids){
                    if(!S.bIntersectsLane)continue;
                    const int32 Count=S.Hull.Num();
                    if(Count<3)return false;
                    auto Vertex=[&](int32 I){
                        const auto& P=S.Hull[(I+Count)%Count];
                        const d32::XZ X{float(P.X),float(P.Z)};
                        const auto Actual=d32::cm(d32::meters(X));
                        MaxQuantizationError=FMath::Max(MaxQuantizationError,FMath::Max(FMath::Abs(double(Actual.x)-P.X),FMath::Abs(double(Actual.z)-P.Z)));
                        return X;
                    };
                    double TwiceArea=0.;
                    for(int32 I=0;I<Count;++I){
                        const auto A=Vertex(I),B=Vertex(I+1);
                        TwiceArea+=double(A.x)*B.z-double(A.z)*B.x;
                        const d32::Key K{1,NextKey++};
                        if(!TestTrue(TEXT("exact actual convex exterior native segment with adjacent ghosts"),
                            Native.chainSegment(K,Vertex(I-1),A,B,Vertex(I+2),.7f)))return false;
                        (S.Actor==TEXT("StaticMeshActor_76")?FloorEdges:RoofEdges).push_back(K);
                    }
                    if(!TestTrue(TEXT("convex contour exterior winding"),TwiceArea>0.))return false;
                }
                if(!TestTrue(TEXT("register original capsule owner and initial capture"),Native.setPawn(Pawn)&&Native.capture()))return false;
                auto Step=[&](float Speed){
                    d32::Command Drive;Drive.type=d32::Command::Drive;Drive.key=Pawn;Drive.value=Speed;Drive.active=Speed!=0;
                    return Native.step(Native.tick()+1,{Drive})&&Native.capture();
                };
                auto Supported=[&](){
                    const auto Ground=Native.ground(Pawn);
                    return Ground.nz>.9f&&std::find(FloorEdges.begin(),FloorEdges.end(),Ground.support)!=FloorEdges.end();
                };
                for(int I=0;I<25;++I)if(!Step(0.))return false;
                if(!TestTrue(TEXT("real floor support, not query marker"),Supported()))return false;
                const auto StartPose=Native.pose(Pawn);
                const uint64 Before=Native.tick();
                std::vector<float> Speeds;
                std::vector<uint64_t> Hashes;
                auto Advance=[&](){
                    const auto P=Native.pose(Pawn);
                    const auto Move=Lane->EndpointIntent(FVector(P.p.x,0,P.p.z),Direction);
                    if(!Move||Move->bEnd||!Supported())return false;
                    // Explicit isolated test base speed (not an authored
                    // gait claim); original 0.6 input scaling retained.
                    const float Speed=float(Move->AxisX*150.);
                    if(!Step(Speed)||!Supported())return false;
                    Speeds.push_back(Speed);Hashes.push_back(Native.stateHash());return true;
                };
                for(int I=0;I<48;++I)if(!TestTrue(TEXT("native corridor forward interval"),Advance()))return false;
                const auto EndPose=Native.pose(Pawn);
                if(!TestTrue(TEXT("exact native history restore"),Native.restore(Before)))return false;
                for(size_t I=0;I<Speeds.size();++I)
                    if(!TestTrue(TEXT("native corridor replay exact state"),Step(Speeds[I])&&Native.stateHash()==Hashes[I]&&Supported()))return false;
                bool Exit=false;int Intervals=0;
                for(;Intervals<400;++Intervals){
                    const auto Pose=Native.pose(Pawn);
                    const auto Move=Lane->EndpointIntent(FVector(Pose.p.x,0,Pose.p.z),Direction);
                    if(!Move||!Supported())return false;
                    if(Move->bEnd){Exit=true;break;}
                    if(!Step(float(Move->AxisX*150.)))return false;
                }
                if(!TestTrue(TEXT("original outward endpoint decision after native movement"),Exit&&Supported()))return false;
                AddInfo(FString::Printf(TEXT("GP040_NARROW_NATIVE direction=%d entry=%.6f first=%.6f endpoint=%.6f z=%.6f replay=%d continuation=%d quantization=%.9f"),
                    Direction,StartPose.p.x,EndPose.p.x,Native.pose(Pawn).p.x,Native.pose(Pawn).p.z,int32(Hashes.size()),Intervals,MaxQuantizationError));
            }
        }
        if(First)TestTrue(TEXT("both independently loaded original maps agree"),
            First->A.Equals(Lane->A,1.e-6)&&First->B.Equals(Lane->B,1.e-6)&&First->Start.Half.Equals(Lane->Start.Half,1.e-6));
        else First=Lane;
    }
    return true;
}
#endif
