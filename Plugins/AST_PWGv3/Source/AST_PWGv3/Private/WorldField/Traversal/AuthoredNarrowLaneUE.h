// Read-only adaptation of actual original AST NarrowPassage metadata.
// Query boxes are selectors only, never native physical wall/support.
// Actual surrounding collision and traversal ownership remain separate.
#pragma once
#include "WorldField/Traversal/AuthoredPOISectionUE.h"
#include "Components/BoxComponent.h"

namespace pwg::field::traversal32::authored {
struct FNarrowEndpoint {
    FName Component;
    FVector Center,Half;
    bool bStart=false;
};
struct FNarrowLane {
    FSoftObjectPath Section;
    FString InstanceId;
    FName LocalId,Spline;
    FVector A,B;
    FNarrowEndpoint Start,End;
    double Length()const{return FVector::Dist(A,B);}
    TOptional<FVector> Entry(FName Component)const{
        if(Component.IsNone()||Length()<=60.)return {};
        const FVector D=(B-A)/Length();
        if(Component==Start.Component)return A+D*30.;
        if(Component==End.Component)return B-D*30.;
        return {};
    }
    // Original Get Movement Value: camera yaw, world-forward/right
    // input and strict +/- .25 dot thresholds. XZ placement is explicit.
    TOptional<int32> MovementValue(double X,double Y,double CameraYawDegrees)const{
        if(!FMath::IsFinite(X)||!FMath::IsFinite(Y)||!FMath::IsFinite(CameraYawDegrees)||
           FMath::Abs(X)>1.||FMath::Abs(Y)>1.||Length()<=60.||
           FMath::Abs(A.Y-B.Y)>1.e-6||FMath::Abs(A.Z-B.Z)>1.e-6)return {};
        const double Yaw=FMath::DegreesToRadians(CameraYawDegrees);
        // A proven X-aligned chord has exact signed planar direction.
        // Do not amplify floating reciprocal roundoff at the deadzone.
        const double Axis=B.X>A.X?1.:-1.;
        const double Dot=Axis*(Y*FMath::Cos(Yaw)-X*FMath::Sin(Yaw));
        return Dot>.25?1:Dot<-.25?-1:0;
    }
    struct FIntent {double AxisX=0.;bool bEnd=false;};
    // Original graph: exit only when the signed input points outward
    // AND d+MovementValue crosses 20 or length-20. Its normalized
    // movement vector is scaled by 0.6. Inputs here are the original
    // Get Movement Value function arguments (call-site swaps X/Y).
    // No animation/state, physical entry clearance or movement writer.
    TOptional<FIntent> EndpointIntent(const FVector& Pawn,int32 Value)const{
        if(Pawn.ContainsNaN()||Value<-1||Value>1||Length()<=60.||
           FMath::Abs(Pawn.Y-A.Y)>1.e-6)return {};
        const FVector D=(B-A)/Length();
        if(FMath::Abs(D.Y)>1.e-6||FMath::Abs(D.Z)>1.e-6)return {};
        const double Axis=B.X>A.X?1.:-1.;
        const double Dist=FMath::Clamp((Pawn.X-A.X)*Axis,0.,Length())+Value;
        if((Value<0&&Dist<20.)||(Value>0&&Dist>Length()-20.))return FIntent{0.,true};
        return FIntent{double(Value)*Axis*.6,false};
    }
};
inline TOptional<FNarrowLane> DescribeNarrowSource(const FSoftObjectPath& Path,
        const FString& Instance,FName Local,const FTransform& Placement,double LaneY){
    auto Deny=[&](const TCHAR* Gate)->TOptional<FNarrowLane>{
        UE_LOG(LogTemp,Display,TEXT("GP040_NARROW_SOURCE_DENY local=%s gate=%s"),*Local.ToString(),Gate);return {};
    };
    if(!IsInGameThread()||Instance.IsEmpty()||Instance.Len()>128||Local.IsNone()||
       !Placement.IsValid()||!Placement.GetScale3D().Equals(FVector::OneVector,1.e-7)||!FMath::IsFinite(LaneY))
        return Deny(TEXT("placement"));
    // The audited actual original sources, not an arbitrary untrusted
    // map or procedural query-marker imitation.
    const auto Package=Path.GetLongPackageName();
    if(Package!=TEXT("/Game/POIKit/L_AST_Showcase_PWG")&&Package!=TEXT("/AST_StateManager/Maps/ShowcaseMap"))
        return Deny(TEXT("source_package"));
    const auto* World=Cast<UWorld>(Path.TryLoad());
    if(!World||!World->PersistentLevel)return Deny(TEXT("world"));
    const AActor* Actor=nullptr;
    for(const auto& Item:World->PersistentLevel->Actors){
        if(!IsValid(Item)||Item->GetFName()!=Local||Item->IsChildActor())continue;
        if(Actor)return Deny(TEXT("duplicate"));Actor=Item;
    }
    if(!Actor||Actor->GetClass()->GetPathName()!=TEXT("/AST_ParkourSystem/Blueprints/Actor/NarrowPassageActor.NarrowPassageActor_C")||
       Actor->GetAttachParentActor())return Deny(TEXT("actor"));
    const auto* Root=Actor->GetRootComponent();
    if(!Root||Root->GetAttachParent()||!Root->GetRelativeTransform().IsValid()||
       !Root->GetRelativeScale3D().Equals(FVector::OneVector,1.e-7))return Deny(TEXT("root"));
    const FTransform R=Root->GetRelativeTransform()*Placement;
    auto ComponentTransform=[&](const USceneComponent& C)->TOptional<FTransform>{
        FTransform T=FTransform::Identity;const USceneComponent* P=&C;int32 Depth=0;
        for(;P&&P!=Root;P=P->GetAttachParent()){
            if(++Depth>8||P->GetOwner()!=Actor||P->IsUsingAbsoluteLocation()||P->IsUsingAbsoluteRotation()||
               P->IsUsingAbsoluteScale()||!P->GetRelativeTransform().IsValid()||
               !P->GetRelativeScale3D().Equals(FVector::OneVector,1.e-7))return {};
            T=T*P->GetRelativeTransform();
        }
        if(P!=Root)return {};
        T=T*R;
        if(!T.IsValid()||!T.GetScale3D().Equals(FVector::OneVector,1.e-7))return {};
        return T;
    };
    TArray<USplineComponent*> Splines;Actor->GetComponents(Splines);
    if(Splines.Num()!=1||!Splines[0]||Splines[0]->GetFName()!=TEXT("Spline")||
       Splines[0]->IsClosedLoop()||Splines[0]->GetNumberOfSplinePoints()!=2)return Deny(TEXT("spline"));
    const auto* S=Splines[0];
    const auto P0=S->GetSplinePointAt(0,ESplineCoordinateSpace::Local);
    const auto P1=S->GetSplinePointAt(1,ESplineCoordinateSpace::Local);
    if(P0.InputKey!=0.f||P1.InputKey!=1.f||
       !StraightSplineChord(P0.Position,P1.Position,P0.LeaveTangent,P1.ArriveTangent,1.,P0.Type)||
       !P0.Rotation.IsNearlyZero(1.e-6)||!P1.Rotation.IsNearlyZero(1.e-6))return Deny(TEXT("chord"));
    const auto T=ComponentTransform(*S);
    if(!T||!T->TransformVectorNoScale(FVector::UpVector).Equals(FVector::UpVector,1.e-6))return Deny(TEXT("spline_transform"));
    const FVector A=T->TransformPosition(P0.Position),B=T->TransformPosition(P1.Position);
    const double L=FVector::Dist(A,B);
    if(A.ContainsNaN()||B.ContainsNaN()||!FMath::IsFinite(L)||L<=60.||
       FMath::Abs(A.Y-LaneY)>1.e-6||FMath::Abs(B.Y-LaneY)>1.e-6||FMath::Abs(A.Z-B.Z)>1.e-6||
       !FMath::IsNearlyEqual(L,double(S->GetSplineLength()),.01))return Deny(TEXT("lane"));
    FNarrowLane Out{Path,Instance,Local,S->GetFName(),A,B,{},{}};
    TArray<UBoxComponent*> Boxes;Actor->GetComponents(Boxes);
    if(Boxes.Num()!=2)return Deny(TEXT("box_count"));
    for(const auto* Box:Boxes){
        if(!Box||Box->GetOwner()!=Actor||!Box->ComponentHasTag(TEXT("Narrow"))||
           Box->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly||Box->IsAnySimulatingPhysics()||
           Box->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Block)return Deny(TEXT("selector"));
        for(int32 I=0;I<int32(ECC_MAX);++I)if(I!=int32(ECC_Visibility)&&
           Box->GetCollisionResponseToChannel(ECollisionChannel(I))!=ECR_Ignore)return Deny(TEXT("selector_channel"));
        const bool Start=Box->ComponentHasTag(TEXT("NarrowStart")),End=Box->ComponentHasTag(TEXT("NarrowEnd"));
        if(Start==End)return Deny(TEXT("endpoint_tag"));
        auto& Endpoint=Start?Out.Start:Out.End;
        if(!Endpoint.Component.IsNone())return Deny(TEXT("duplicate_endpoint"));
        const auto BT=ComponentTransform(*Box);const auto H=Box->GetUnscaledBoxExtent();
        if(!BT||H.ContainsNaN()||H.X!=32.||H.Y!=20.||H.Z<=0.||
           !BT->TransformVectorNoScale(FVector::UpVector).Equals(FVector::UpVector,1.e-6)||
           FMath::Abs(BT->TransformVectorNoScale(FVector::ForwardVector).X)<1.-1.e-6||
           !BT->GetLocation().Equals((Start?A:B)+FVector(0,0,H.Z),1.e-5))
            return Deny(TEXT("endpoint_transform"));
        Endpoint={Box->GetFName(),BT->GetLocation(),H,Start};
    }
    if(Out.Start.Component.IsNone()||Out.End.Component.IsNone()||
       Out.Start.Component==Out.End.Component||!Out.Start.Half.Equals(Out.End.Half,1.e-6))return Deny(TEXT("endpoints"));
    return Out;
}
} // namespace pwg::field::traversal32::authored
