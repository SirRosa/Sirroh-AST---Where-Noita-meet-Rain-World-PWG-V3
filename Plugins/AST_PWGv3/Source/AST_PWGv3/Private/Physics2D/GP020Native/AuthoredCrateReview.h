// Read-only authored collision descriptor. No UFUNCTION hook or shared mutation.
// This describes the actual authored simple geometry and mass override only.
// Activation still requires live reference mass/COM/inertia and child closure.
#pragma once
#include "CrateProjection32.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BodyInstance.h"
#include "UObject/UnrealType.h"

namespace PWGv3NativeReview {
struct FAuthoredCrate {
    d32::native::Projection Projection;
    float LinearDamping=0,AngularDamping=0;
};
inline TOptional<FAuthoredCrate> DescribeAuthoredCrate(const AActor& Payload)
{
    auto* Root=Cast<UStaticMeshComponent>(Payload.GetRootComponent());
    if(!Root||Root->GetFName()!=TEXT("PullPushObject")||!Root->GetStaticMesh()||
       Root->GetStaticMesh()->GetPathName()!=TEXT("/Game/POIKit/Underground/Meshes/SM_Pushable_Crate.SM_Pushable_Crate")||
       !Payload.GetActorScale3D().Equals(FVector::OneVector,.0001)||
       !Root->GetComponentTransform().GetRelativeTransform(Payload.GetActorTransform()).Equals(FTransform::Identity,.0001))return {};
    auto* Setup=Root->GetStaticMesh()->GetBodySetup();
    if(!Setup||Setup->GetCollisionTraceFlag()==CTF_UseComplexAsSimple)return {};
    const auto& G=Setup->AggGeom;
    if(G.GetElementCount()!=2||G.BoxElems.Num()!=1||G.ConvexElems.Num()!=1)return {};
    const auto& B=G.BoxElems[0];const auto& C=G.ConvexElems[0];
    if(B.GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||C.GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||
       !B.GetContributeToMass()||!C.GetContributeToMass()||C.VertexData.Num()!=8||
       C.IndexData.Num()!=36||!FMath::IsFinite(B.X)||!FMath::IsFinite(B.Y)||!FMath::IsFinite(B.Z)||
       B.X<=0||B.Y<=0||B.Z<=0)return {};
    for(int32 I:C.IndexData)if(I<0||I>=C.VertexData.Num())return {};
    if(!B.GetTransform().IsValid()||!C.GetTransform().IsValid()||
       !B.GetTransform().GetScale3D().Equals(FVector::OneVector,.0001)||
       !C.GetTransform().GetScale3D().Equals(FVector::OneVector,.0001))return {};
    std::vector<d32::native::XYZ> Box,Convex;
    auto Put=[](auto& V,const FVector& P){V.push_back({P.X,P.Y,P.Z});};
    for(double X:{-.5,.5})for(double Y:{-.5,.5})for(double Z:{-.5,.5})
        Put(Box,B.GetTransform().TransformPosition(FVector(X*B.X,Y*B.Y,Z*B.Z)));
    for(const FVector& V:C.VertexData)Put(Convex,C.GetTransform().TransformPosition(V));
    // Use body instance authored values, not GetMass on an uninstantiated body.
    const auto* BI=Root->GetBodyInstance(NAME_None,false);
    const auto* Override=FindFProperty<FBoolProperty>(FBodyInstance::StaticStruct(),TEXT("bOverrideMass"));
    if(!BI||!Override||!Override->GetPropertyValue_InContainer(BI)||
       !FMath::IsNearlyEqual(BI->MassScale,1.f,.0001f)||!BI->COMNudge.IsNearlyZero(.001)||
       !FMath::IsFinite(BI->LinearDamping)||!FMath::IsFinite(BI->AngularDamping)||
       BI->LinearDamping<0||BI->AngularDamping<0)return {};
    const auto Section=d32::native::laneBounds(Convex);
    if(!Section)return {};
    UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_ACTUAL_LANE min=(%.9f,%.9f) max=(%.9f,%.9f)"),
        Section->min.x,Section->min.z,Section->max.x,Section->max.z);
    for(const auto& V:Convex)UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_CONVEX_VERTEX x=%.9f y=%.9f z=%.9f"),V.x,V.y,V.z);
    const auto P=d32::native::crate(Box,Convex,BI->GetMassOverride());
    if(!P){
        UE_LOG(LogTemp,Error,TEXT("GP040_CRATE_PROJECTION_DENY mass=%.9f"),BI->GetMassOverride());
        for(const auto& V:Box)UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_BOX_VERTEX x=%.9f y=%.9f z=%.9f"),V.x,V.y,V.z);
        return {};
    }
    UE_LOG(LogTemp,Display,TEXT("GP040_CRATE_PROJECTION mass=%.9f half=(%.9f,%.9f,%.9f)"),
        P->authoredMass,P->half.x,P->half.y,P->half.z);
    FAuthoredCrate Result;Result.Projection=*P;Result.LinearDamping=BI->LinearDamping;Result.AngularDamping=BI->AngularDamping;
    return Result;
}
} // namespace PWGv3NativeReview
