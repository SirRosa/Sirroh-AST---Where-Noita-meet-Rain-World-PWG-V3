#include "WorldField/Traversal/AuthoredBeamLaneUE.h"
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
    return true;
}
#endif
