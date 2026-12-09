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
};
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
    // Require a direct child or spline root and reject non-linear
    // authored curves instead of reducing a curve to its endpoint chord.
    if(S!=Edge->GetRootComponent()&&S->GetAttachParent()!=Edge->GetRootComponent())return Deny(TEXT("spline_parent"));
    if(S->GetSplinePointType(0)!=ESplinePointType::Linear||
       S->GetSplinePointType(1)!=ESplinePointType::Linear)return Deny(TEXT("spline_curve"));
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
    if(!Object||Object->GetAttachParentActor()||!Object->GetActorTransform().IsValid()||
       !Object->GetActorScale3D().Equals(FVector::OneVector,.0001))return Deny(TEXT("source_actor"));
    const auto* Root=Cast<UStaticMeshComponent>(Object->GetRootComponent());
    if(!Root||Root->GetFName()!=TEXT("PullPushObject")||!Root->GetStaticMesh()||
       Root->Mobility!=EComponentMobility::Movable)return Deny(TEXT("root_mesh"));
    FObject Out{InstanceId,Path,LocalId,FSoftClassPath(Object->GetClass()),Object->GetActorTransform()*Placement,
        FSoftObjectPath(Root->GetStaticMesh()),{}};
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
}
