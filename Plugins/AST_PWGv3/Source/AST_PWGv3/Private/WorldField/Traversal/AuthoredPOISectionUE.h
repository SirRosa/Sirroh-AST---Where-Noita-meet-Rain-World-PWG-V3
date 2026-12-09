// Read-only bridge to the actual published POI catalogue and original AST
// child splines. This is authoring metadata, not a second solver or live
// actor owner. A generator placement must be supplied independently.
#pragma once
#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Components/ChildActorComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"
#include "Physics2D/GP020Native/AuthoredCrateReview.h"
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"

namespace pwg::field::traversal32::authored {
enum class EFeatureKind:uint8 { Ledge=0,Vault=1,Mantle=2 };
struct FEdge {
    FName ComponentId;
    EFeatureKind Kind=EFeatureKind::Ledge;
    uint8 ClimbStyle=0;
    FVector LocalA,LocalB;
    // The existing NP10 air Catch is only a Ledge action. Mantle and
    // Vault have separate original AST semantics; do not promote them.
    bool SupportsAirCatch()const{return Kind==EFeatureKind::Ledge;}
};
struct FObject {
    FString InstanceId; // caller's independently minted placement identity
    FSoftObjectPath Section;
    FName LocalId; // original top-level actor name in immutable published map
    FSoftClassPath SourceClass;
    FTransform PlacedTransform;
    FSoftObjectPath Mesh;
    TArray<FEdge> Edges;
    TOptional<PWGv3NativeReview::FAuthoredCrate> CrateCollision;
};
// A crossing of a transverse source spline with the actual movement lane
// is a point, not an XZ segment of arbitrary width. Preserve original
// component ID, kind, style and body-local position. No synthetic ledges.
struct FLaneAnchor {
    FName ComponentId;
    EFeatureKind Kind;
    uint8 ClimbStyle;
    FVector LocalPoint;
    FVector WorldPoint;
};
inline TOptional<FLaneAnchor> IntersectLane(const FEdge& Edge,const FTransform& Placed,double LaneY){
    if(Edge.ComponentId.IsNone()||!Placed.IsValid()||
       !Placed.GetScale3D().Equals(FVector::OneVector,1.e-7)||
       !FMath::IsFinite(LaneY)||Edge.LocalA.ContainsNaN()||Edge.LocalB.ContainsNaN())return {};
    const FVector A=Placed.TransformPosition(Edge.LocalA),B=Placed.TransformPosition(Edge.LocalB);
    if(A.ContainsNaN()||B.ContainsNaN())return {};
    const double Dy=B.Y-A.Y;
    // Coplanar or parallel spans are not unique transverse crossings.
    if(!FMath::IsFinite(Dy)||FMath::Abs(Dy)<1.e-7)return {};
    const double U=(LaneY-A.Y)/Dy;
    if(!FMath::IsFinite(U)||U<0.||U>1.)return {};
    const FVector P=FMath::Lerp(Edge.LocalA,Edge.LocalB,U);
    const FVector W=Placed.TransformPosition(P);
    if(P.ContainsNaN()||W.ContainsNaN()||!FMath::IsNearlyEqual(W.Y,LaneY,1.e-6))return {};
    return FLaneAnchor{Edge.ComponentId,Edge.Kind,Edge.ClimbStyle,P,W};
}
// This validates against authored projected collision, not live mass,
// COM or inertia. A mismatch is unavailable rather than snapped.
inline bool OnProjectedTop(const FLaneAnchor& A,const d32::native::Projection& P){
    const auto& V=A.LocalPoint;const auto& H=P.half;const auto& C=P.center;
    constexpr double E=.001;
    return !V.ContainsNaN()&&d32::native::finite(H)&&d32::native::finite(C)&&
        H.x>0&&H.y>0&&H.z>0&&
        FMath::Abs(V.X-C.x)<=H.x+E&&FMath::Abs(V.Y-C.y)<=H.y+E&&
        FMath::Abs(V.Z-C.z-H.z)<E;
}
inline TOptional<uint8> EnumByte(const UObject& Object,const TCHAR* Name,const TCHAR* EnumName){
    const auto* P=Object.GetClass()->FindPropertyByName(FName(Name));
    const UEnum* Enum=nullptr;int64 Value=-1;
    if(const auto* B=CastField<FByteProperty>(P)){
        Enum=B->Enum;Value=B->GetPropertyValue_InContainer(&Object);
    }else if(const auto* E=CastField<FEnumProperty>(P)){
        Enum=E->GetEnum();Value=E->GetUnderlyingProperty()->GetSignedIntPropertyValue(E->ContainerPtrToValuePtr<void>(&Object));
    }
    if(!Enum||Enum->GetName()!=EnumName||Value<0||Value>255||!Enum->IsValidEnumValue(Value))return {};
    return uint8(Value);
}
// A two-knot cubic Hermite can be exactly straight even when authored
// as Curve. Admit only if both Bezier controls lie on the chord in
// monotone order. The convex-hull/derivative proof covers the complete
// interval, not a few samples or a guessed line approximation.
inline bool StraightSplineChord(const FVector& A,const FVector& B,const FVector& Leave,
        const FVector& Arrive,double KeySpan,ESplinePointType::Type Type){
    const FVector D=B-A;const double L2=D.SizeSquared();
    if(A.ContainsNaN()||B.ContainsNaN()||!FMath::IsFinite(L2)||L2<1.||
       !FMath::IsFinite(KeySpan)||KeySpan<=0.)return false;
    if(Type==ESplinePointType::Linear)return true;
    if(Type!=ESplinePointType::Curve&&Type!=ESplinePointType::CurveClamped&&
       Type!=ESplinePointType::CurveCustomTangent)return false;
    if(Leave.ContainsNaN()||Arrive.ContainsNaN())return false;
    const FVector C1=Leave*(KeySpan/3.),C2=D-Arrive*(KeySpan/3.);
    const double U=FVector::DotProduct(C1,D)/L2,V=FVector::DotProduct(C2,D)/L2;
    constexpr double RoundoffCm=1.e-7;
    return FMath::IsFinite(U)&&FMath::IsFinite(V)&&U>=0.&&U<=V&&V<=1.&&
        (C1-D*U).SizeSquared()<=RoundoffCm*RoundoffCm&&
        (C2-D*V).SizeSquared()<=RoundoffCm*RoundoffCm;
}
inline TOptional<FEdge> ReadEdge(const AActor& Object,const UChildActorComponent& C){
    auto Deny=[&](const TCHAR* Gate)->TOptional<FEdge>{UE_LOG(LogTemp,Display,TEXT("GP040_POI_EDGE_DENY component=%s gate=%s"),*C.GetName(),Gate);return {};};
    static const FString ParkourClass=TEXT("/AST_ParkourSystem/Blueprints/Actor/ParkourActor.ParkourActor_C");
    if(!C.GetChildActorClass()||C.GetChildActorClass()->GetPathName()!=ParkourClass||
       C.GetOwner()!=&Object||C.GetAttachParent()!=Object.GetRootComponent()||
       C.IsUsingAbsoluteLocation()||C.IsUsingAbsoluteRotation()||C.IsUsingAbsoluteScale())return Deny(TEXT("component_binding"));
    // The published level may contain the actual child instance. Where
    // only its authored template is serialized, use that exact template.
    const AActor* Edge=C.GetChildActor();
    if(Edge&&Edge->GetParentActor()!=&Object)return Deny(TEXT("parent_actor"));
    if(!Edge)Edge=C.GetChildActorTemplate();
    if(!Edge||Edge->GetClass()->GetPathName()!=ParkourClass)return Deny(TEXT("child_template"));
    const auto Type=EnumByte(*Edge,TEXT("LedgeType"),TEXT("E_LedgeType"));
    const auto Style=EnumByte(*Edge,TEXT("ClimbStyle"),TEXT("E_ClimbStyle"));
    if(!Type||*Type>2||!Style||*Style>1)return Deny(TEXT("enum"));
    TArray<USplineComponent*> Splines;Edge->GetComponents(Splines);
    if(Splines.Num()!=1||!Splines[0]||Splines[0]->GetNumberOfSplinePoints()!=2||
       Splines[0]->IsClosedLoop())return Deny(TEXT("spline_count"));
    const auto* S=Splines[0];
    // Require a direct child or spline root. Prove the entire authored
    // segment is straight; its interpolation mode alone is not geometry.
    if(S!=Edge->GetRootComponent()&&S->GetAttachParent()!=Edge->GetRootComponent())return Deny(TEXT("spline_parent"));
    const auto P0=S->GetSplinePointAt(0,ESplineCoordinateSpace::Local);
    const auto P1=S->GetSplinePointAt(1,ESplineCoordinateSpace::Local);
    // Unit knot span avoids different legacy/tangent-spline derivative
    // conventions. Preserve unsupported non-unit spans fail-closed.
    if(P0.InputKey!=0.f||P1.InputKey!=1.f||
       !StraightSplineChord(P0.Position,P1.Position,P0.LeaveTangent,P1.ArriveTangent,1.,P0.Type)){
        UE_LOG(LogTemp,Display,TEXT("GP040_POI_SPLINE type=%d key=(%.6f,%.6f) a=%s b=%s leave=%s arrive=%s"),
            int32(P0.Type),P0.InputKey,P1.InputKey,*P0.Position.ToString(),*P1.Position.ToString(),*P0.LeaveTangent.ToString(),*P1.ArriveTangent.ToString());
        return Deny(TEXT("spline_curve"));
    }
    auto Local=[&](int32 I){
        const auto P=S->GetLocationAtSplinePoint(I,ESplineCoordinateSpace::Local);
        return C.GetRelativeTransform().TransformPosition(S==Edge->GetRootComponent()?P:S->GetRelativeTransform().TransformPosition(P));
    };
    FEdge Out{C.GetFName(),EFeatureKind(*Type),*Style,Local(0),Local(1)};
    if(Out.LocalA.ContainsNaN()||Out.LocalB.ContainsNaN()||FVector::Dist(Out.LocalA,Out.LocalB)<1.)return Deny(TEXT("spline_points"));
    return Out;
}
inline TOptional<FObject> DescribeSectionObject(const UDataTable& Table,FName RowName,
        const FString& InstanceId,FName LocalId,const FTransform& Placement){
    auto Deny=[&](const TCHAR* Gate)->TOptional<FObject>{UE_LOG(LogTemp,Display,TEXT("GP040_POI_OBJECT_DENY row=%s local=%s gate=%s"),*RowName.ToString(),*LocalId.ToString(),Gate);return {};};
    if(!IsInGameThread()||RowName.IsNone()||LocalId.IsNone()||InstanceId.IsEmpty()||
       InstanceId.Len()>128||!Placement.IsValid()||!Placement.GetScale3D().Equals(FVector::OneVector,.0001)||
       !Placement.GetRotation().IsIdentity(.0001))return Deny(TEXT("placement"));
    const auto* Struct=Table.GetRowStruct();
    if(!Struct||Struct->GetPathName()!=TEXT("/Script/Sirroh_Reimagineg_v3.POIShaftRow"))return Deny(TEXT("row_schema"));
    const auto* Row=Table.FindRowUnchecked(RowName);
    const auto* Level=FindFProperty<FSoftObjectProperty>(Struct,TEXT("SectionLevel"));
    const auto* Custom=FindFProperty<FBoolProperty>(Struct,TEXT("bUseCustomSection"));
    const auto* Weight=FindFProperty<FFloatProperty>(Struct,TEXT("Weight"));
    if(!Row||!Level||!Custom||!Weight||!Custom->GetPropertyValue_InContainer(Row)||
       !FMath::IsFinite(Weight->GetPropertyValue_InContainer(Row))||Weight->GetPropertyValue_InContainer(Row)<=0)return Deny(TEXT("row_fields"));
    const FSoftObjectPtr Source=Level->GetPropertyValue_InContainer(Row);
    const auto Path=Source.ToSoftObjectPath();
    if(!Path.IsValid()||!Path.GetLongPackageName().StartsWith(TEXT("/Game/POIKit/Published/")))return Deny(TEXT("source_path"));
    // Never stream or initialize the level or spawn an actor in the live
    // world. Read the immutable source package only.
    auto* World=Cast<UWorld>(Path.TryLoad());
    if(!World||!World->PersistentLevel||World->GetWorldSettings()==nullptr)return Deny(TEXT("source_world"));
    const AActor* Object=nullptr;
    for(const auto& A:World->PersistentLevel->Actors){
        if(!IsValid(A)||A->GetFName()!=LocalId||A->IsChildActor())continue;
        if(Object)return Deny(TEXT("duplicate_actor"));Object=A;
    }
    if(!Object||Object->GetAttachParentActor())return Deny(TEXT("source_actor"));
    const auto* Root=Cast<UStaticMeshComponent>(Object->GetRootComponent());
    if(!Root||Root->GetFName()!=TEXT("PullPushObject")||!Root->GetStaticMesh()||
       Root->Mobility!=EComponentMobility::Movable||Root->GetAttachParent())return Deny(TEXT("root_mesh"));
    // A package loaded read-only in a running game has no registered
    // component-to-world cache. For an unattached authored root the
    // serialized relative transform IS the section-local placement.
    const FTransform Local=Root->GetRelativeTransform();
    if(!Local.IsValid()||!Local.GetScale3D().Equals(FVector::OneVector,.0001))
        return Deny(TEXT("source_transform"));
    UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_SERIALIZED_ROOT local=%s cached=%s registered=%d"),
        *Local.GetLocation().ToString(),*Root->GetComponentLocation().ToString(),int32(Root->IsRegistered()));
    FObject Out{InstanceId,Path,LocalId,FSoftClassPath(Object->GetClass()),Local*Placement,
        FSoftObjectPath(Root->GetStaticMesh()),{}};
    Out.CrateCollision=PWGv3NativeReview::DescribeAuthoredCrate(*Object);
    TArray<UChildActorComponent*> Children;Object->GetComponents(Children);
    TSet<FName> Names;
    for(const auto* C:Children){
        if(!C||!C->GetChildActorClass())continue;
        if(C->GetChildActorClass()->GetPathName()!=TEXT("/AST_ParkourSystem/Blueprints/Actor/ParkourActor.ParkourActor_C"))continue;
        if(Names.Contains(C->GetFName()))return Deny(TEXT("duplicate_component"));
        const auto Edge=ReadEdge(*Object,*C);if(!Edge)return Deny(TEXT("edge"));
        Names.Add(C->GetFName());Out.Edges.Add(*Edge);
    }
    if(Out.Edges.IsEmpty()||Out.Edges.Num()>16)return Deny(TEXT("edge_count"));
    Out.Edges.Sort([](const FEdge& A,const FEdge& B){return A.ComponentId.LexicalLess(B.ComponentId);});
    return Out;
}
// Independently placed actual published crate; domain retains all native
// spawn, receipt, mutation and simulation authority. Showcase scope only.
inline std::optional<d32::terrain::j3::ObjectAdmission> AuthoredCrateContract(
    uint64_t WorldId,uint64_t Epoch,const d32::terrain::j3::Roster& Roster){
    namespace C=d32::terrain::j3;namespace T=pwg::traversal;
    auto Deny=[](const TCHAR* Gate)->std::optional<C::ObjectAdmission>{
        UE_LOG(LogTemp,Error,TEXT("GP040_CRATE_CONTRACT_DENY gate=%s"),Gate);return {};
    };
    auto Out=C::authoredNativeBodyAdmission32(WorldId,Epoch,Roster);
    if(!Out||!IsInGameThread())return Deny(TEXT("base_admission"));
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/POIKit/Catalog/DT_UserUndergroundPOIs.DT_UserUndergroundPOIs"));
    if(!Table)return Deny(TEXT("table"));
    const FString Instance=FString::Printf(TEXT("GP040/Showcase/%llu/%llu/Crate02"),
        (unsigned long long)WorldId,(unsigned long long)Epoch);
    // Independent showcase placement. Source actor is at (-180,0,100).
    // Put the actual crate partly over the removable seam while leaving
    // room for the authenticated host at x=80 and remote pawn at x=280.
    // This is a fixed test layout, not a change to the published asset.
    const FTransform Placement(FQuat::Identity,FVector(70,0,50));
    const auto Source=DescribeSectionObject(*Table,TEXT("L_Pushable_U_247625_Pushable_U_02_Background_Layer1"),
        Instance,TEXT("BP_Pushable_U_Crate_C_0"),Placement);
    if(!Source)return Deny(TEXT("source"));
    if(!Source->CrateCollision)return Deny(TEXT("collision_projection"));
    UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_CONTRACT_SOURCE package=%s placement=%s rotation=%s edges=%d"),
        *Source->Section.GetLongPackageName(),*Source->PlacedTransform.GetLocation().ToString(),
        *Source->PlacedTransform.GetRotation().ToString(),Source->Edges.Num());
    if(Source->Section.GetLongPackageName()!=TEXT("/Game/POIKit/Published/L_Pushable_U_247625_Pushable_U_02_Background_e32138287ef6"))
        return Deny(TEXT("package"));
    if(!Source->PlacedTransform.GetLocation().Equals(FVector(-110,0,150),1.e-6))return Deny(TEXT("location"));
    if(!Source->PlacedTransform.GetRotation().IsIdentity(1.e-6))return Deny(TEXT("rotation"));
    const auto& P=Source->CrateCollision->Projection;
    const auto Half=d32::cm(d32::meters({float(P.half.x),float(P.half.z)}));
    const d32::Key BodyKey{Epoch,5};
    d32::topology::Body Body;Body.key=BodyKey;Body.shape=d32::topology::Shape::Box;
    Body.half=Half;Body.mass=float(P.authoredMass);Body.friction=.25f;Body.lock=false;
    const auto Center=Source->PlacedTransform.GetLocation();
    Body.pose.p=d32::cm(d32::meters({float(Center.X),float(Center.Z)}));
    // Do not grant the crate a generic Body Catch capability.
    Out->objects.push_back({{BodyKey,Body.shape,Half,1,0},Body});
    for(const auto& E:Source->Edges){
        const auto A=IntersectLane(E,Source->PlacedTransform,0.);
        if(!A){
            UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_CONTRACT_NO_LANE component=%s a=%s b=%s"),
                *E.ComponentId.ToString(),*E.LocalA.ToString(),*E.LocalB.ToString());
            continue;
        }
        UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_CONTRACT_POINT component=%s kind=%d style=%d point=(%.9f,%.9f,%.9f) half=(%.9f,%.9f)"),
            *E.ComponentId.ToString(),int32(A->Kind),int32(A->ClimbStyle),A->LocalPoint.X,A->LocalPoint.Y,A->LocalPoint.Z,Half.x,Half.z);
        // Exact source component names map to stable feature IDs; the POI
        // owner is assigned by the placement, not inferred from body ID.
        const uint64_t Id=E.ComponentId==TEXT("ParkourActor2")?1:E.ComponentId==TEXT("ParkourActor3")?2:0;
        if(!Id||A->Kind!=EFeatureKind::Mantle||A->ClimbStyle!=0||
           FMath::Abs(A->LocalPoint.Y)>1.e-6||
           FMath::Abs(A->LocalPoint.X)>Half.x||
           double(Half.z)-A->LocalPoint.Z<0.||double(Half.z)-A->LocalPoint.Z>.25)return Deny(TEXT("lane_feature"));
        const T::Vec2 Physical{A->LocalPoint.X,Half.z},Authored{A->LocalPoint.X,A->LocalPoint.Z};
        C::ObjectAdmission::POIFeature Feature{TCHAR_TO_UTF8(*Instance),TCHAR_TO_UTF8(*Source->LocalId.ToString()),
            {T::Source::POI,0x4750343043524154ULL,Epoch,Id,0xe32138287ef6ULL,0},
            BodyKey,1,uint64_t(1)<<uint8(A->Kind),Physical,Physical,{0,1}};
        Feature.lane=C::ObjectAdmission::POIFeature::LaneSource{TCHAR_TO_UTF8(*E.ComponentId.ToString()),
            uint8(A->Kind),A->ClimbStyle,Authored};
        Out->poiFeatures.push_back(std::move(Feature));
    }
    if(Out->poiFeatures.size()!=2)return Deny(TEXT("point_count"));
    if(!Out->valid())return Deny(TEXT("immutable_contract"));
    return Out;
}

}
