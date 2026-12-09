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
    // Actual published side splines intersect the lane in exactly two
    // points. No projected front/back edges or invented top span.
    TArray<FLaneAnchor> Anchors;
    for(const auto& E:A->Edges){
        auto X=IntersectLane(E,A->PlacedTransform,0.);
        if(X)Anchors.Add(*X);
    }
    TestEqual(TEXT("Two transverse authored lane points"),Anchors.Num(),2);
    if(Anchors.Num()==2){
        TestEqual(TEXT("Negative X side component"),Anchors[0].ComponentId,FName(TEXT("ParkourActor2")));
        TestEqual(TEXT("Positive X side component"),Anchors[1].ComponentId,FName(TEXT("ParkourActor3")));
        TestTrue(TEXT("Preserve left actual XZ"),Anchors[0].LocalPoint.Equals(FVector(-100,0,100),.001));
        TestTrue(TEXT("Preserve right actual XZ without snapping"),Anchors[1].LocalPoint.Equals(FVector(99.6,0,100),.001));
        TestTrue(TEXT("Placed world point"),Anchors[0].WorldPoint.Equals(FVector(720,0,-400),.001));
        TestTrue(TEXT("Both retain original Mantle"),Anchors[0].Kind==EFeatureKind::Mantle&&Anchors[1].Kind==EFeatureKind::Mantle);
    }
    TestFalse(TEXT("Reject lane outside original spline"),IntersectLane(A->Edges[1],A->PlacedTransform,1000.).IsSet());
    pwg::field::traversal32::authored::FEdge Coplanar{TEXT("Coplanar"),EFeatureKind::Ledge,0,FVector(0,0,0),FVector(100,0,0)};
    TestFalse(TEXT("Coplanar segment is not a unique point"),IntersectLane(Coplanar,FTransform::Identity,0.).IsSet());
    pwg::field::traversal32::authored::FEdge Crossing{TEXT("Crossing"),EFeatureKind::Vault,1,FVector(0,-10,20),FVector(40,30,20)};
    auto Cross=IntersectLane(Crossing,FTransform(FQuat::Identity,FVector(10,5,0)),0.);
    TestTrue(TEXT("Translated lane intersection exact"),Cross&&Cross->LocalPoint.Equals(FVector(5,-5,20),.001)&&Cross->WorldPoint.Equals(FVector(15,0,20),.001));
    TestTrue(TEXT("Actual crate authored collision projection"),A->CrateCollision.IsSet());
    if(A->CrateCollision){
        const auto& P=A->CrateCollision->Projection;
        AddInfo(FString::Printf(TEXT("Authored collision half=(%.9f,%.9f,%.9f) center=(%.9f,%.9f,%.9f) mass=%.9f inertia=%.9f"),
            P.half.x,P.half.y,P.half.z,P.center.x,P.center.y,P.center.z,P.authoredMass,P.planarInertia));
        for(const auto& X:Anchors){
            const bool Top=OnProjectedTop(X,P);
            AddInfo(FString::Printf(TEXT("Authored lane point %s local=%s exact projected top=%d"),*X.ComponentId.ToString(),*X.LocalPoint.ToString(),int32(Top)));
        }
        // Verify bounds guard independently of the actual asset outcome.
        auto Outside=Anchors.Num()?Anchors[0]:FLaneAnchor{};
        Outside.LocalPoint=FVector(P.center.x+P.half.x+10,0,P.center.z+P.half.z);
        TestFalse(TEXT("Reject off-surface anchor"),OnProjectedTop(Outside,P));
    }
    const d32::terrain::j3::Roster Roster{{{1,1,{9,1},30,86,80},{2,1,{9,2},30,86,80}}};
    const auto Contract=AuthoredCrateContract(17,9,Roster);
    if(TestTrue(TEXT("Real crate and actual lane points form independent owner contract"),bool(Contract))){
        TestEqual(TEXT("Two Body pilots plus real crate"),int32(Contract->objects.size()),3);
        TestEqual(TEXT("Two authored semantic points"),int32(Contract->poiFeatures.size()),2);
        const auto& Crate=Contract->objects.back();
        TestEqual(TEXT("Real authored mass"),Crate.body.mass,60.f);
        TestTrue(TEXT("Independent seam placement preserves actual source transform"),FMath::IsNearlyEqual(Crate.body.pose.p.x,-110.f,.001f)&&FMath::IsNearlyEqual(Crate.body.pose.p.z,150.f,.001f));
        TestEqual(TEXT("No fabricated generic Body capability"),Crate.owner.ledgeCapabilities,uint64_t(0));
        for(const auto& F:Contract->poiFeatures){
            TestTrue(TEXT("Original Mantle only"),F.lane&&F.lane->kind==2&&F.capabilities==4);
            TestTrue(TEXT("Explicit contact and visual point differ only in Z"),F.lane&&F.a.x==F.lane->authoredPoint.x&&FMath::IsNearlyEqual(F.a.z-F.lane->authoredPoint.z,.125,.001));
            AddInfo(FString::Printf(TEXT("Real native POI contract body=%llu ref=%llu feature=%llu visual=(%.6f,%.6f) contact=(%.6f,%.6f)"),
                (unsigned long long)F.body.id,(unsigned long long)F.ref.owner,(unsigned long long)F.ref.feature,
                F.lane->authoredPoint.x,F.lane->authoredPoint.z,F.a.x,F.a.z));
        }
        auto Bad=*Contract;Bad.poiFeatures[0].lane->authoredPoint.z-=1.;
        TestFalse(TEXT("Reject unrelated visual anchor"),Bad.valid());
        Bad=*Contract;Bad.poiFeatures[0].capabilities=1;
        TestFalse(TEXT("Reject relabelled original Mantle as Catch"),Bad.valid());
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
