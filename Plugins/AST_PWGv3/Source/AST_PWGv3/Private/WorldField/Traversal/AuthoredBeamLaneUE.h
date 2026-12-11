// C10: exact read-only descriptor of the original authored beam.
// No actor spawn, movement base replacement, collision writer, or RPC.
#pragma once
#include "WorldField/Traversal/AuthoredPOISectionUE.h"
#include "Components/SplineMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "Traversal/NativeAstBlueprintBridge.h"

namespace pwg::field::traversal32::authored {
struct FBeamSupportSpan {
    FName Component;
    int32 ShapeIndex=INDEX_NONE;
    double MinX=0.,MaxX=0.,TopZ=0.;
    bool bCollapsedEndpoint=false;
    double BottomZ=0.;
    bool bRectangularSection=false;
};
// Reconstruct the simple convex collision exactly as UE's
// USplineMeshComponent::RecreateCollision: boxes become 8 vertices,
// convex transforms are baked before CalcSliceTransform. No mutation,
// trace call, mesh bounds substitution, or complex-as-simple fallback.
inline TOptional<TArray<FBeamSupportSpan>> ReadBeamSupportSpans(
        const USplineMeshComponent& M,const USceneComponent& Root,
        const FTransform& RootPlacement,const FVector& LanePoint,const FVector& LaneEnd){
    auto Deny=[&](const TCHAR* Gate)->TOptional<TArray<FBeamSupportSpan>>{
        UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_SHAPE_DENY component=%s gate=%s"),*M.GetName(),Gate);return {};
    };
    UStaticMesh* Mesh=M.GetStaticMesh();
    const auto* Setup=Mesh?Mesh->GetBodySetup():nullptr;
    if(!Setup||Setup->GetCollisionTraceFlag()==CTF_UseComplexAsSimple)return Deny(TEXT("setup"));
    const auto& G=Setup->AggGeom;
    const int32 Count=G.GetElementCount();
    if(Count<1||Count>32||Count!=G.BoxElems.Num()+G.ConvexElems.Num())return Deny(TEXT("element_types"));
    FTransform T=FTransform::Identity;const USceneComponent* C=&M;
    int32 Depth=0;
    for(;C&&C!=&Root;C=C->GetAttachParent()){
        if(++Depth>8||C->GetOwner()!=Root.GetOwner()||
           C->IsUsingAbsoluteLocation()||C->IsUsingAbsoluteRotation()||C->IsUsingAbsoluteScale()||
           !C->GetRelativeTransform().IsValid())return Deny(TEXT("component_chain"));
        T=T*C->GetRelativeTransform();
    }
    if(C!=&Root)return Deny(TEXT("root_chain"));
    T=T*RootPlacement;
    if(!T.IsValid())return Deny(TEXT("component_transform"));
    const int32 Axis=int32(M.GetForwardAxis());
    if(Axis<0||Axis>2)return Deny(TEXT("axis"));
    auto Deform=[&](FVector V)->TOptional<d32::native::XYZ>{
        if(V.ContainsNaN()||FMath::Abs(V[Axis])>100000.)return {};
        const auto Slice=M.CalcSliceTransform(float(V[Axis]));
        V[Axis]=0.;
        if(!Slice.IsValid())return {};
        const FVector P=T.TransformPosition(Slice.TransformPosition(V))-LanePoint;
        if(P.ContainsNaN())return {};
        return d32::native::XYZ{P.X,P.Y,P.Z};
    };
    TArray<FBeamSupportSpan> Out;
    auto Shape=[&](const TArray<FVector>& Vertices,int32 Index)->bool{
        auto Refuse=[&](const TCHAR* Gate){
            UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_SHAPE_DENY component=%s shape=%d gate=%s"),*M.GetName(),Index,Gate);
            return false;
        };
        if(Vertices.Num()<4||Vertices.Num()>128)return Refuse(TEXT("vertex_count"));
        std::vector<d32::native::XYZ> V;
        for(const auto& P:Vertices){auto X=Deform(P);if(!X)return Refuse(TEXT("deform"));V.push_back(*X);}
        // CrateProjection32::bounds imposes a crate-specific minimum
        // width/height of 2 cm. A short authored spline segment can be
        // thinner; prove the actual positive dimensions instead. Do not
        // expand, snap, or fabricate an edge for a collapsed convex.
        d32::native::XYZ Min=V.front(),Max=V.front();
        for(const auto& P:V){
            if(!d32::native::finite(P)||std::abs(P.x)>1000.||std::abs(P.y)>1000.||std::abs(P.z)>1000.)
                return Refuse(TEXT("vertex_bounds"));
            Min.x=std::min(Min.x,P.x);Min.y=std::min(Min.y,P.y);Min.z=std::min(Min.z,P.z);
            Max.x=std::max(Max.x,P.x);Max.y=std::max(Max.y,P.y);Max.z=std::max(Max.z,P.z);
        }
        if(Max.x-Min.x<=1.e-6||Max.y-Min.y<=1.e-6||Max.z-Min.z<=1.e-6){
            UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_SHAPE_SIZE component=%s shape=%d size=(%.9f,%.9f,%.9f)"),
                *M.GetName(),Index,Max.x-Min.x,Max.y-Min.y,Max.z-Min.z);
            // The authored construction loop runs inclusively to
            // trunc(SplineLength/Length). Its final segment may have
            // identical start/end exactly at the spline endpoint.
            // A zero-width plane contributes NO walk support. Record it
            // explicitly and require independent full-span coverage below.
            const auto Start=T.TransformPosition(M.GetStartPosition());
            const auto End=T.TransformPosition(M.GetEndPosition());
            const bool AtEndpoint=Start.Equals(End,1.e-6)&&Start.Equals(LaneEnd,1.e-6);
            const auto* Cooked=M.GetBodySetup();
            const int32 CookedConvex=Cooked?Cooked->AggGeom.ConvexElems.Num():0;
            int32 ValidConvex=0;
            if(Cooked)for(const auto& E:Cooked->AggGeom.ConvexElems)if(E.GetChaosConvexMesh())++ValidConvex;
            UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_ENDPOINT component=%s start=%s end=%s cooked_convex=%d valid=%d"),
                *M.GetName(),*Start.ToString(),*End.ToString(),CookedConvex,ValidConvex);
            if(AtEndpoint&&Count==1&&Setup->GetCollisionTraceFlag()==CTF_UseSimpleAsComplex&&
               Max.x==Min.x&&Max.y>Min.y&&Max.z>Min.z&&
               FMath::Abs(Min.x+LanePoint.X-LaneEnd.X)<=1.e-6){
                Out.Add({M.GetFName(),Index,Min.x+LanePoint.X,Max.x+LanePoint.X,Max.z+LanePoint.Z,true});
                return true;
            }
            return Refuse(TEXT("degenerate"));
        }
        // Every pair crossing is inside the convex hull; its edge
        // crossings are included, hence extrema of the actual section
        // are preserved. No dependence on source triangle ordering.
        if(Min.y>0.||Max.y<0.)return true;
        std::vector<d32::native::XYZ> Points;
        for(size_t I=0;I<V.size();++I){
            const auto A=V[I];if(A.y==0.)Points.push_back(A);
            for(size_t J=I+1;J<V.size();++J){
                const auto B=V[J];
                if((A.y<0.&&B.y>0.)||(A.y>0.&&B.y<0.)){
                    const double U=-A.y/(B.y-A.y);
                    Points.push_back({A.x+(B.x-A.x)*U,0.,A.z+(B.z-A.z)*U});
                }
            }
        }
        if(Points.size()<4)return Refuse(TEXT("lane_section"));
        double Top=Points.front().z,Bottom=Top,MinX=Points.front().x,MaxX=MinX;
        for(const auto& P:Points){
            Top=FMath::Max(Top,P.z);Bottom=FMath::Min(Bottom,P.z);
            MinX=FMath::Min(MinX,P.x);MaxX=FMath::Max(MaxX,P.x);
        }
        double Lo=DBL_MAX,Hi=-DBL_MAX;
        for(const auto& P:Points)if(FMath::Abs(P.z-Top)<=1.e-6){
            Lo=FMath::Min(Lo,P.x);Hi=FMath::Max(Hi,P.x);
        }
        // Only a genuinely horizontal finite top edge is representable by
        // this scoped adapter. Do not claim a sloped or point-top shape.
        if(!FMath::IsFinite(Lo)||!FMath::IsFinite(Hi)||Hi-Lo<=1.e-6)return Refuse(TEXT("no_horizontal_top"));
        // A convex section lies in its bounding rectangle. All four
        // actual corners must occur in that SAME section to prove the
        // reverse containment. Never infer a rectangle from bounds alone.
        bool Rectangular=Top>Bottom&&MaxX>MinX;
        for(double X:{MinX,MaxX})for(double Z:{Bottom,Top}){
            const auto Corner=std::find_if(Points.begin(),Points.end(),[&](const auto& P){
                return std::abs(P.x-X)<=1.e-6&&std::abs(P.z-Z)<=1.e-6;});
            if(Corner==Points.end())Rectangular=false;
        }
        Out.Add({M.GetFName(),Index,Lo+LanePoint.X,Hi+LanePoint.X,Top+LanePoint.Z,false,
            Bottom+LanePoint.Z,Rectangular});
        return true;
    };
    int32 Index=0;
    for(const auto& B:G.BoxElems){
        if(B.GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||
           !B.GetTransform().IsValid()||!FMath::IsFinite(B.X)||!FMath::IsFinite(B.Y)||!FMath::IsFinite(B.Z)||
           B.X<=0||B.Y<=0||B.Z<=0)return Deny(TEXT("box_properties"));
        const FVector H=FVector(B.X/2.,B.Y/2.,B.Z/2.).ComponentMax(FVector(1.));
        TArray<FVector> P;
        for(double X:{-1.,1.})for(double Y:{-1.,1.})for(double Z:{-1.,1.})
            P.Add(B.GetTransform().TransformPosition(H*FVector(X,Y,Z)));
        if(!Shape(P,Index++))return {};
    }
    for(const auto& B:G.ConvexElems){
        if(B.GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||!B.GetTransform().IsValid())return Deny(TEXT("convex_properties"));
        TArray<FVector> P;for(const auto& V:B.VertexData)P.Add(B.GetTransform().TransformPosition(V));
        if(!Shape(P,Index++))return {};
    }
    return Out;
}
struct FBeamLane {
    FString InstanceId;
    FSoftObjectPath Section;
    FName LocalId,ComponentId;
    FVector A,B;
    TArray<FName> CollisionComponents;
    TOptional<TArray<FBeamSupportSpan>> SupportSpans;
    struct FStaticSection { double MinX,MaxX,BottomZ,TopZ; };
    // Whole-volume rectangle projection for the existing static native
    // box primitive. This is a geometry descriptor, not a registration
    // or collision writer; activation still belongs to the field owner.
    TOptional<FStaticSection> ExactStaticSection()const{
        if(!SupportSpans)return {};
        TOptional<FStaticSection> R;
        for(const auto& S:*SupportSpans){
            if(S.bCollapsedEndpoint)continue;
            if(!S.bRectangularSection||!FMath::IsFinite(S.BottomZ)||!FMath::IsFinite(S.TopZ)||
               S.BottomZ>=S.TopZ||S.MinX>=S.MaxX)return {};
            if(!R)R=FStaticSection{S.MinX,S.MaxX,S.BottomZ,S.TopZ};
            else{
                // No internal holes, protrusions or variable thickness.
                if(S.BottomZ!=R->BottomZ||S.TopZ!=R->TopZ||S.MinX>R->MaxX+1.e-6)return {};
                R->MaxX=FMath::Max(R->MaxX,S.MaxX);
            }
        }
        if(!R||!FMath::IsNearlyEqual(R->MinX,FMath::Min(A.X,B.X),1.e-6)||
           !FMath::IsNearlyEqual(R->MaxX,FMath::Max(A.X,B.X),1.e-6))return {};
        return R;
    }
    // True only when the complete original directional trace intersects
    // an authored horizontal collision top, not merely the spline.
    bool HasAuthoredSupport(const FVector& Probe)const{
        if(!SupportSpans||Probe.ContainsNaN()||FMath::Abs(Probe.Y-A.Y)>1.e-6)return false;
        for(const auto& S:*SupportSpans)if(!S.bCollapsedEndpoint&&Probe.X>=S.MinX&&Probe.X<=S.MaxX&&
            S.TopZ>=Probe.Z-20.&&S.TopZ<=Probe.Z+15.)return true;
        return false;
    }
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
    // State transition ownership must agree between the original
    // automatic check and BeamMovement even if their authored axis
    // getters observe different values in the same engine frame.
    // Use the actual committed capsule centre, not the clamped spline
    // point. The 1cm original endpoint lookahead defines a symmetric
    // transition band. No new input, motor, contact or collision owner.
    bool IsNativeTransitionInterior(const FVector& Pawn)const{
        if(Pawn.ContainsNaN()||FMath::Abs(Pawn.Y-A.Y)>1.e-6)return false;
        const auto Bounds=ExactStaticSection();
        if(!Bounds)return false;
        return Pawn.X>Bounds->MinX+1.&&Pawn.X<Bounds->MaxX-1.;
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
// The admitted owner's existing contact/endpoint/ray policy. This is
// deliberately read-only; the supplied ray must query that same owner.
// Caller still checks live roster, frame, capsule and sync identity.
template<class Ray>
inline bool ReadBeamContact(const FBeamLane& Lane,const FVector& Center,int32 Value,
                            bool bNativeSupport,FPWGv3AstBeamRead& Out,Ray&& Query){
    Out={};Out.bReady=true;
    if(!bNativeSupport)return true;
    const auto Walk=Lane.WalkInput(Center,Value);
    const auto Probe=Lane.DesiredProbe(Center,0);
    if(!Walk||!Probe){Out={};return false;}
    Out.bSupported=true;Out.bAtEnd=!Lane.IsNativeTransitionInterior(Center);
    Out.Direction=Out.bAtEnd?FVector::ZeroVector:FVector(Walk->AxisX,0,0);
    if(!Out.bAtEnd&&Lane.HasAuthoredSupport(*Probe)){
        const d32::XZ Start{float(Probe->X),float(Probe->Z+15.)},Delta{0,-35.f};
        Out.bCanEnter=Query(Start,Delta);
    }
    return true;
}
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
    FBeamLane Out{InstanceId,Path,LocalId,S->GetFName(),A,B,{},TArray<FBeamSupportSpan>{}};
    TArray<USplineMeshComponent*> Meshes;Actor->GetComponents(Meshes);
    TSet<FName> Seen;
    for(const auto* M:Meshes){
        if(!M||!M->ComponentHasTag(TEXT("Beam")))continue;
        if(M->GetOwner()!=Actor||!M->GetStaticMesh()||
           M->GetStaticMesh()->GetPathName()!=TEXT("/AST_ParkourSystem/Meshes/BeamMesh.BeamMesh")||
           M->GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||
           M->IsAnySimulatingPhysics()||Seen.Contains(M->GetFName()))return Deny(TEXT("tagged_support"));
        Seen.Add(M->GetFName());Out.CollisionComponents.Add(M->GetFName());
        if(Out.SupportSpans){
            auto Spans=ReadBeamSupportSpans(*M,*Root,R,A,B);
            if(!Spans){
                const auto* BS=M->GetStaticMesh()->GetBodySetup();
                UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_COLLISION_UNAVAILABLE component=%s trace=%d elements=%d boxes=%d convex=%d"),
                    *M->GetName(),BS?int32(BS->GetCollisionTraceFlag()):-1,BS?BS->AggGeom.GetElementCount():-1,
                    BS?BS->AggGeom.BoxElems.Num():-1,BS?BS->AggGeom.ConvexElems.Num():-1);
                Out.SupportSpans.Reset();
            }else Out.SupportSpans->Append(*Spans);
        }
    }
    if(Out.CollisionComponents.IsEmpty()||Out.CollisionComponents.Num()>128)return Deny(TEXT("support_count"));
    Out.CollisionComponents.Sort([](FName A,FName B){return A.LexicalLess(B);});
    if(Out.SupportSpans){
        auto& Spans=*Out.SupportSpans;
        if(Spans.IsEmpty()||Spans.Num()>4096){Out.SupportSpans.Reset();return Out;}
        Spans.Sort([](const auto& X,const auto& Y){
            if(X.MinX!=Y.MinX)return X.MinX<Y.MinX;
            if(X.MaxX!=Y.MaxX)return X.MaxX<Y.MaxX;
            return X.Component.LexicalLess(Y.Component);
        });
        double Covered=FMath::Min(A.X,B.X),Goal=FMath::Max(A.X,B.X);
        for(const auto& Span:Spans){
            if(Span.bCollapsedEndpoint)continue;
            if(Span.TopZ<A.Z-20.||Span.TopZ>A.Z+15.||Span.MaxX<Covered)continue;
            if(Span.MinX>Covered+1.e-6)break;
            Covered=FMath::Max(Covered,Span.MaxX);
        }
        // Never bridge a real gap with the zero-volume endpoint.
        if(Covered+1.e-6<Goal){
            UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_SPAN_GAP covered=%.9f goal=%.9f"),Covered,Goal);
            Out.SupportSpans.Reset();
        }
    }
    return Out;
}
// Same exact published source, with an explicit walk-on harness placement.
inline TOptional<FBeamLane> AuthoredBeamLane(uint64_t WorldId,uint64_t Epoch,bool bWalkOn){
    if(!WorldId||!Epoch||!IsInGameThread())return {};
    const auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/POIKit/Catalog/DT_UserShaftModules.DT_UserShaftModules"));
    if(!Table)return {};
    const FString Instance=FString::Printf(TEXT("GP040/Showcase/%llu/%llu/Beam"),
        (unsigned long long)WorldId,(unsigned long long)Epoch);
    const auto Lane=DescribeSectionBeam(*Table,TEXT("L_POI_Shaft_S_U_6a1260_ENTRANCE_01_Background_Layer0"),
        Instance,TEXT("BeamActor_C_2"),FTransform(FQuat::Identity,FVector(0,20,bWalkOn?-255.:-160.)),0.);
    if(!Lane||Lane->Section.GetLongPackageName()!=TEXT("/Game/POIKit/Published/L_POI_Shaft_S_U_6a1260_ENTRANCE_01_Background_730d2f3f1b00"))
        return {};
    return Lane;
}
// Carve the actual canonical terrain under the exact projected beam only.
// Adjacent floor remains at z30; no overlapping floor or invented support
// inside the gap. Opt-in harness only, both cell sizes use identical bounds.
inline bool PrepareBeamWalkOnField(const Config& C,const Registry& Reg,uint64_t Epoch,
                                   Chunks& Field,const FBeamLane& Lane){
    const auto S=Lane.ExactStaticSection();
    const int N=C.side,Cell=C.cellCmNumerator;
    if(!S||!Epoch||C.cellCmDenominator!=1||
       !((N==128&&Cell==10)||(N==256&&Cell==5))||
       !FMath::IsNearlyEqual(S->MinX,300.,1.e-6)||!FMath::IsNearlyEqual(S->MaxX,400.,1.e-6)||
       !FMath::IsNearlyEqual(S->BottomZ,25.,1.e-6)||!FMath::IsNearlyEqual(S->TopZ,30.,1.e-6))return false;
    auto Next=Field;
    for(int KZ:{-1,0}){
        const Key K{0,KZ};const auto It=Field.find(K);
        if(It==Field.end()||!It->second||It->second->side()!=N||It->second->stamp()!=pwg::field::Stamp{K,Epoch,1})return false;
        const auto& Old=*It->second;
        std::vector<MaterialId> Cells(size_t(N)*N);
        for(int Z=0;Z<N;++Z)for(int X=0;X<N;++X){
            const int WX=X*Cell,WZ=KZ*1280+Z*Cell;
            const auto M=Old.at(X,Z);const auto* Mat=Reg.find(M);
            if(!Mat)return false;
            // The first-install safety gate uses actual Box2D body bounds,
            // including the native collision margin. Leave a physical
            // 10cm seam on either side (smaller than the standing capsule
            // radius) rather than disabling that guard.
            const bool bGap=WX>=290&&WX<410&&WZ>=-140&&WZ<30;
            if(WZ==30-Cell&&(bGap||WX==290-Cell||WX==410)&&!Mat->solid)return false;
            Cells[size_t(Z)*N+X]=bGap?MaterialId(0):M;
        }
        auto Ch=Chunk::create(Old.stamp(),C.side,std::move(Cells),Reg);
        if(!Ch)return false;Next[K]=std::move(Ch);
    }
    Field=std::move(Next);return true;
}
// Host and AP independently load the exact same immutable descriptor.
inline std::optional<d32::terrain::j3::ObjectAdmission> AuthoredBeamContract(
        uint64_t WorldId,uint64_t Epoch,const d32::terrain::j3::Roster& Roster,TOptional<FBeamLane>* OutLane=nullptr,bool bWalkOn=false){
    if(OutLane)OutLane->Reset();
    namespace C=d32::terrain::j3;
    auto Out=C::authoredNativeBodyAdmission32(WorldId,Epoch,Roster);
    if(!Out||!IsInGameThread())return {};
    const auto Lane=AuthoredBeamLane(WorldId,Epoch,bWalkOn);
    if(!Lane)return {};
    const auto Section=Lane->ExactStaticSection();
    if(!Section)return {};
    // The independently proved projection is the *entire* solid section,
    // not its top edge or a guessed box. No generic ledge capability.
    const d32::Key Key{Epoch,3};
    const auto Half=d32::cm(d32::meters({float((Section->MaxX-Section->MinX)*.5),float((Section->TopZ-Section->BottomZ)*.5)}));
    d32::topology::Body Body;Body.key=Key;Body.shape=d32::topology::Shape::StaticBox;
    Body.half=Half;Body.mass=0;Body.friction=.25f;Body.lock=true;
    Body.pose.p=d32::cm(d32::meters({float((Section->MinX+Section->MaxX)*.5),float((Section->TopZ+Section->BottomZ)*.5)}));
    Out->objects.clear();
    Out->objects.push_back({{Key,Body.shape,Half,1,0},Body});
    if(!Out->valid())return {};
    UE_LOG(LogTemp,Display,TEXT("GP040_BEAM_CONTRACT instance=%s local=%s component=%s key=%llu x=(%.6f,%.6f) z=(%.6f,%.6f)"),
        *Lane->InstanceId,*Lane->LocalId.ToString(),*Lane->ComponentId.ToString(),(unsigned long long)Key.id,
        Section->MinX,Section->MaxX,Section->BottomZ,Section->TopZ);
    if(OutLane)*OutLane=*Lane;
    return Out;
}

}
