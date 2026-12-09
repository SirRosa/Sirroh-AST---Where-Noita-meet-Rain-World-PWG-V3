#include "WorldField/Traversal/AuthoredPOISectionUE.h"
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGP040AuthoredPOISectionTest,"PWGv3.GP040.AuthoredPOISection",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FGP040AuthoredPOISectionTest::RunTest(const FString&){
    using namespace pwg::field::traversal32::authored;
    const FVector A0(0,0,0),B0(100,0,0);
    TestTrue(TEXT("Linear authored chord"),StraightSplineChord(A0,B0,FVector::ZeroVector,FVector::ZeroVector,1.,ESplinePointType::Linear));
    TestTrue(TEXT("Cubic collinear chord"),StraightSplineChord(A0,B0,FVector(100,0,0),FVector(100,0,0),1.,ESplinePointType::Curve));
    TestTrue(TEXT("Cubic zero endpoint tangents"),StraightSplineChord(A0,B0,FVector::ZeroVector,FVector::ZeroVector,1.,ESplinePointType::CurveClamped));
    TestFalse(TEXT("Reject bent curve"),StraightSplineChord(A0,B0,FVector(100,1,0),FVector(100,0,0),1.,ESplinePointType::Curve));
    TestFalse(TEXT("Reject backtracking controls"),StraightSplineChord(A0,B0,FVector(250,0,0),FVector(250,0,0),1.,ESplinePointType::CurveCustomTangent));
    TestFalse(TEXT("Reject constant interpolation"),StraightSplineChord(A0,B0,FVector::ZeroVector,FVector::ZeroVector,1.,ESplinePointType::Constant));
    TestFalse(TEXT("Reject zero length"),StraightSplineChord(A0,A0,FVector::ZeroVector,FVector::ZeroVector,1.,ESplinePointType::Linear));
    auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/POIKit/Catalog/DT_UserUndergroundPOIs.DT_UserUndergroundPOIs"));
    if(!TestNotNull(TEXT("Real published POI catalog"),Table))return false;
    const FName Row(TEXT("L_Pushable_U_247625_Pushable_U_02_Background_Layer1"));
    const FName Actor(TEXT("BP_Pushable_U_Crate_C_0"));
    const FTransform Placement(FQuat::Identity,FVector(1000,0,-600));
    const auto A=DescribeSectionObject(*Table,Row,TEXT("test-placement-A"),Actor,Placement);
    if(!TestTrue(TEXT("Independently read real crate and original AST child edges"),A.IsSet()))return false;
    TestEqual(TEXT("Actual source actor name"),A->LocalId,Actor);
    TestEqual(TEXT("Actual published asset"),A->Section.GetLongPackageName(),FString(TEXT("/Game/POIKit/Published/L_Pushable_U_247625_Pushable_U_02_Background_e32138287ef6")));
    TestEqual(TEXT("Placed origin from real map and independent placement"),A->PlacedTransform.GetLocation(),FVector(820,0,-500));
    TestEqual(TEXT("Actual native crate mesh"),A->Mesh.ToString(),FString(TEXT("/Game/POIKit/Underground/Meshes/SM_Pushable_Crate.SM_Pushable_Crate")));
    TestEqual(TEXT("Four original AST edges"),A->Edges.Num(),4);
    for(const auto& E:A->Edges){
        TestEqual(TEXT("Preserve authored Mantle, not Catch"),uint8(E.Kind),uint8(EFeatureKind::Mantle));
        TestEqual(TEXT("Original braced style"),E.ClimbStyle,uint8(0));
        TestFalse(TEXT("Mantle must not be relabelled Catch"),E.SupportsAirCatch());
        TestTrue(TEXT("Original spline is at authored top"),FMath::IsNearlyEqual(E.LocalA.Z,100.,.01)&&FMath::IsNearlyEqual(E.LocalB.Z,100.,.01));
        AddInfo(FString::Printf(TEXT("Authored POI %s %s localA=%s localB=%s kind=%u"),*A->LocalId.ToString(),*E.ComponentId.ToString(),*E.LocalA.ToString(),*E.LocalB.ToString(),uint32(E.Kind)));
    }
    const auto B=DescribeSectionObject(*Table,Row,TEXT("test-placement-B"),Actor,FTransform::Identity);
    TestTrue(TEXT("Distinct placement retains local identity"),B&&B->InstanceId!=A->InstanceId&&B->LocalId==A->LocalId&&B->Section==A->Section);
    TestFalse(TEXT("Unknown row is denied"),DescribeSectionObject(*Table,TEXT("nonexistent"),TEXT("valid"),Actor,Placement).IsSet());
    TestFalse(TEXT("Unknown actor is denied"),DescribeSectionObject(*Table,Row,TEXT("valid"),TEXT("nonexistent"),Placement).IsSet());
    TestFalse(TEXT("Empty placement is denied"),DescribeSectionObject(*Table,Row,TEXT(""),Actor,Placement).IsSet());
    TestFalse(TEXT("Scaled placement is denied"),DescribeSectionObject(*Table,Row,TEXT("valid"),Actor,FTransform(FQuat::Identity,FVector::ZeroVector,FVector(2))).IsSet());
    return true;
}
#endif
