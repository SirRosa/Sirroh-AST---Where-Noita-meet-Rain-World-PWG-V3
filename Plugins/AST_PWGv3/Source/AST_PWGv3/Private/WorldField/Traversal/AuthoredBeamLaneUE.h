// C10: exact read-only descriptor of the original authored beam.
// No actor spawn, movement base replacement, collision writer, or RPC.
#pragma once
#include "WorldField/Traversal/AuthoredPOISectionUE.h"
#include "Components/SplineMeshComponent.h"

namespace pwg::field::traversal32::authored {
struct FBeamLane {
    FString InstanceId;
    FSoftObjectPath Section;
    FName LocalId,ComponentId;
    FVector A,B;
    TArray<FName> CollisionComponents;
    // The original Get Movement Value uses strict +/-0.25 thresholds.
    // Movement X/Y here are the arguments of that authored function, not
    // raw key codes or a replacement for the BPC's input mapping.
    TOptional<int32> MovementValue(double X,double Y,double CameraYawDegrees) const {
        if(!FMath::IsFinite(X)||!FMath::IsFinite(Y)||!FMath::IsFinite(CameraYawDegrees)||
           FMath::Abs(X)>1.||FMath::Abs(Y)>1.)return {};
        const FVector D=B-A;const double Length=D.Size();
        if(!FMath::IsFinite(Length)||Length<1.||FMath::Abs(D.Y)>1.e-6||FMath::Abs(D.Z)>1.e-6)return {};
        const double Yaw=FMath::DegreesToRadians(CameraYawDegrees);
        const double Dot=(D.X/Length)*(Y*FMath::Cos(Yaw)-X*FMath::Sin(Yaw));
        if(!FMath::IsFinite(Dot))return {};
        return Dot>.25?1:Dot<-.25?-1:0;
    }
    struct FWalkIntent { double AxisX=0.; bool bEndOfBeam=false; };
    // Original Event BeamWalk: closest distance + signed MovementValue
    // (one cm used only to select the normalized input vector), strict
    // out-of-range termination. Do NOT turn the one-cm probe into physical
    // movement or synthesize a lateral correction. The actual native
    // contact owner must separately prove the current/next support.
    TOptional<FWalkIntent> WalkInput(const FVector& Pawn,int32 Value) const {
        if(Pawn.ContainsNaN()||Value<-1||Value>1)return {};
        const FVector D=B-A;const double L=D.Size();
        if(!FMath::IsFinite(L)||L<1.||FMath::Abs(D.Y)>1.e-6||FMath::Abs(D.Z)>1.e-6||
           FMath::Abs(Pawn.Y-A.Y)>1.e-6)return {};
        const FVector Forward=D/L;
        const double Distance=FMath::Clamp(FVector::DotProduct(Pawn-A,Forward),0.,L);
        const double Next=Distance+Value;
        if(Next<0.||Next>L)return FWalkIntent{0.,true};
        return FWalkIntent{double(Value)*Forward.X,false};
    }
    // Read-only directional probe position of CheckDesiredDirectionOnBeam:
    // closest spline point + forward * MovementValue * 5; trace Z+15/-20.
    // The actual tagged support and clearance still need native witnesses.
    TOptional<FVector> DesiredProbe(const FVector& Pawn,int32 Value) const {
        if(Pawn.ContainsNaN()||Value<-1||Value>1)return {};
        const FVector D=B-A;const double L=D.Size();
        if(!FMath::IsFinite(L)||L<1.||FMath::Abs(D.Y)>1.e-6||FMath::Abs(D.Z)>1.e-6||
           FMath::Abs(Pawn.Y-A.Y)>1.e-6)return {};
        const FVector Forward=D/L;
        const double Distance=FMath::Clamp(FVector::DotProduct(Pawn-A,Forward),0.,L);
        return A+Forward*(Distance+Value*5.);
    }
};
// Require an independently supplied placement, exact source actor and
// complete straight horizontal chord. The original source is not snapped
// onto the lane; a transverse or laterally offset asset is unavailable.
inline TOptional<FBeamLane> DescribeSectionBeam(const UDataTable& Table,FName RowName,
        const FString& InstanceId,FName LocalId,const FTransform& Placement,double LaneY){
    auto Deny=[&](const TCHAR* Gate)->TOptional<FBeamLane>{
        UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_SOURCE_DENY local=%s gate=%s"),*LocalId.ToString(),Gate);return {};
    };
    if(!IsInGameThread()||RowName.IsNone()||LocalId.IsNone()||InstanceId.IsEmpty()||
       InstanceId.Len()>128||!Placement.IsValid()||!FMath::IsFinite(LaneY)||
       !Placement.GetScale3D().Equals(FVector::OneVector,1.e-7))return Deny(TEXT("placement"));
    const auto* Struct=Table.GetRowStruct();
    if(!Struct||Struct->GetPathName()!=TEXT("/Script/Sirroh_Reimagineg_v3.POIShaftRow"))return Deny(TEXT("schema"));
    const auto* Row=Table.FindRowUnchecked(RowName);
    const auto* Level=FindFProperty<FSoftObjectProperty>(Struct,TEXT("SectionLevel"));
    const auto* Custom=FindFProperty<FBoolProperty>(Struct,TEXT("bUseCustomSection"));
    const auto* Weight=FindFProperty<FFloatProperty>(Struct,TEXT("Weight"));
    if(!Row||!Level||!Custom||!Weight||!Custom->GetPropertyValue_InContainer(Row)||
       !FMath::IsFinite(Weight->GetPropertyValue_InContainer(Row))||Weight->GetPropertyValue_InContainer(Row)<=0)
        return Deny(TEXT("row"));
    const auto Path=Level->GetPropertyValue_InContainer(Row).ToSoftObjectPath();
    if(!Path.IsValid()||!Path.GetLongPackageName().StartsWith(TEXT("/Game/POIKit/Published/")))return Deny(TEXT("path"));
    const auto* World=Cast<UWorld>(Path.TryLoad());
    if(!World||!World->PersistentLevel)return Deny(TEXT("world"));
    const AActor* Actor=nullptr;
    for(const auto& Item:World->PersistentLevel->Actors){
        if(!IsValid(Item)||Item->GetFName()!=LocalId||Item->IsChildActor())continue;
        if(Actor)return Deny(TEXT("duplicate"));Actor=Item;
    }
    if(!Actor||Actor->GetClass()->GetPathName()!=TEXT("/AST_ParkourSystem/Blueprints/Actor/BeamActor.BeamActor_C")||
       Actor->GetAttachParentActor())return Deny(TEXT("actor"));
    const auto* Root=Actor->GetRootComponent();
    if(!Root||Root->GetAttachParent()||!Root->GetRelativeTransform().IsValid()||
       !Root->GetRelativeScale3D().Equals(FVector::OneVector,1.e-7))return Deny(TEXT("root"));
    TArray<USplineComponent*> Splines;Actor->GetComponents(Splines);
    if(Splines.Num()!=1||!Splines[0])return Deny(TEXT("spline_count"));
    const auto* S=Splines[0];
    if(S->GetFName()!=TEXT("Spline")||S->IsClosedLoop()||S->GetNumberOfSplinePoints()!=2||
       (S!=Root&&S->GetAttachParent()!=Root)||S->IsUsingAbsoluteLocation()||S->IsUsingAbsoluteRotation()||
       S->IsUsingAbsoluteScale()||!S->GetRelativeScale3D().Equals(FVector::OneVector,1.e-7))
        return Deny(TEXT("spline_binding"));
    const auto P0=S->GetSplinePointAt(0,ESplineCoordinateSpace::Local);
    const auto P1=S->GetSplinePointAt(1,ESplineCoordinateSpace::Local);
    if(P0.InputKey!=0.f||P1.InputKey!=1.f||
       !StraightSplineChord(P0.Position,P1.Position,P0.LeaveTangent,P1.ArriveTangent,1.,P0.Type)||
       !P0.Rotation.IsNearlyZero(1.e-6)||!P1.Rotation.IsNearlyZero(1.e-6))
        return Deny(TEXT("chord_or_roll"));
    const FTransform R=Root->GetRelativeTransform()*Placement;
    const FTransform T=S==Root?R:S->GetRelativeTransform()*R;
    if(!T.IsValid()||!T.GetScale3D().Equals(FVector::OneVector,1.e-7)||
       !T.TransformVectorNoScale(FVector::UpVector).Equals(FVector::UpVector,1.e-6))
        return Deny(TEXT("transform"));
    const FVector A=T.TransformPosition(P0.Position),B=T.TransformPosition(P1.Position);
    const double L=FVector::Dist(A,B);
    if(A.ContainsNaN()||B.ContainsNaN()||!FMath::IsFinite(L)||L<1.||
       FMath::Abs(A.Y-LaneY)>1.e-6||FMath::Abs(B.Y-LaneY)>1.e-6||
       FMath::Abs(A.Z-B.Z)>1.e-6||!FMath::IsNearlyEqual(L,double(S->GetSplineLength()),.01))
        return Deny(TEXT("planar_lane"));
    FBeamLane Out{InstanceId,Path,LocalId,S->GetFName(),A,B,{}};
    TArray<USplineMeshComponent*> Meshes;Actor->GetComponents(Meshes);
    TSet<FName> Seen;
    for(const auto* M:Meshes){
        if(!M||!M->ComponentHasTag(TEXT("Beam")))continue;
        if(M->GetOwner()!=Actor||!M->GetStaticMesh()||
           M->GetStaticMesh()->GetPathName()!=TEXT("/AST_ParkourSystem/Meshes/BeamMesh.BeamMesh")||
           M->GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||
           M->IsAnySimulatingPhysics()||Seen.Contains(M->GetFName()))return Deny(TEXT("tagged_support"));
        Seen.Add(M->GetFName());Out.CollisionComponents.Add(M->GetFName());
    }
    if(Out.CollisionComponents.IsEmpty()||Out.CollisionComponents.Num()>128)return Deny(TEXT("support_count"));
    Out.CollisionComponents.Sort([](FName A,FName B){return A.LexicalLess(B);});
    return Out;
}
}
