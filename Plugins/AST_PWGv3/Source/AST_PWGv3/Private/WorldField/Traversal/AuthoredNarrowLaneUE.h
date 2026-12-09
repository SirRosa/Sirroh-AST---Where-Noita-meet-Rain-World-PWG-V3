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
// Read actual simple geometry of the independently audited four static
// neighboring actors. Bounds may identify candidates, never provide the
// physical section. Each convex is proved separately by all four corners.
struct FNarrowSolid {
    FName Actor;
    int32 Shape=INDEX_NONE;
    FVector Min,Max;
    bool bIntersectsLane=false;
    bool bRectangle=false;
    double MinX=0.,MaxX=0.,BottomZ=0.,TopZ=0.;
    TArray<FVector> Hull;
};
inline TOptional<TArray<FNarrowSolid>> ReadNarrowSolids(const FNarrowLane& Lane,const FTransform& Placement){
    auto Deny=[&](FName Name,const TCHAR* Gate)->TOptional<TArray<FNarrowSolid>>{
        UE_LOG(LogTemp,Display,TEXT("GP040_NARROW_SOLID_DENY actor=%s gate=%s"),*Name.ToString(),Gate);return {};
    };
    if(!IsInGameThread()||!Placement.IsValid()||!Placement.GetScale3D().Equals(FVector::OneVector,1.e-7))return {};
    const auto* World=Cast<UWorld>(Lane.Section.TryLoad());
    if(!World||!World->PersistentLevel)return {};
    TArray<FNarrowSolid> Out;
    for(const FName Name:{FName(TEXT("StaticMeshActor_67")),FName(TEXT("StaticMeshActor_68")),
                          FName(TEXT("StaticMeshActor_69")),FName(TEXT("StaticMeshActor_76"))}){
        const AActor* Actor=nullptr;
        for(const auto& Item:World->PersistentLevel->Actors){
            if(!IsValid(Item)||Item->GetFName()!=Name||Item->IsChildActor())continue;
            if(Actor)return Deny(Name,TEXT("duplicate"));Actor=Item;
        }
        const auto* C=Actor?Cast<UStaticMeshComponent>(Actor->GetRootComponent()):nullptr;
        if(!C||Actor->GetAttachParentActor()||C->GetAttachParent()||!C->GetRelativeTransform().IsValid()||
           C->Mobility!=EComponentMobility::Static||C->GetFName()!=TEXT("StaticMeshComponent0")||
           !C->GetStaticMesh()||C->GetStaticMesh()->GetPathName()!=TEXT("/AST_StateManager/Maps/LevelPrototyping/Meshes/SM_Cube.SM_Cube")||
           C->GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||
           C->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block||C->IsAnySimulatingPhysics())
            return Deny(Name,TEXT("source"));
        const auto* Setup=C->GetStaticMesh()->GetBodySetup();
        if(!Setup||Setup->GetCollisionTraceFlag()==CTF_UseComplexAsSimple)return Deny(Name,TEXT("setup"));
        const auto& G=Setup->AggGeom;
        const int32 Count=G.GetElementCount();
        UE_LOG(LogTemp,Display,TEXT("GP040_NARROW_SOLID_SOURCE actor=%s trace=%d elements=%d boxes=%d convex=%d scale=%s"),
            *Name.ToString(),int32(Setup->GetCollisionTraceFlag()),Count,G.BoxElems.Num(),G.ConvexElems.Num(),*C->GetRelativeScale3D().ToString());
        if(Count<1||Count>16||Count!=G.BoxElems.Num()+G.ConvexElems.Num())return Deny(Name,TEXT("shape_types"));
        const auto Root=C->GetRelativeTransform();
        int32 Index=0;
        auto Shape=[&](const TArray<FVector>& Vertices)->bool{
            if(Vertices.Num()<4||Vertices.Num()>128)return false;
            TArray<FVector> P;
            for(const auto& V:Vertices){
                // Sequential transform preserves actual nonuniform scale
                // and rotation, including the source floor reflection.
                const auto W=Placement.TransformPosition(Root.TransformPosition(V));
                if(W.ContainsNaN()||(W-Lane.A).GetAbsMax()>4096.)return false;
                P.Add(W);
            }
            FNarrowSolid R;R.Actor=Name;R.Shape=Index++;R.Min=P[0];R.Max=P[0];
            for(const auto& V:P){R.Min=R.Min.ComponentMin(V);R.Max=R.Max.ComponentMax(V);}
            if(R.Min.X>=R.Max.X||R.Min.Y>=R.Max.Y||R.Min.Z>=R.Max.Z)return false;
            const double Y=Lane.A.Y;
            if(Y<R.Min.Y||Y>R.Max.Y){Out.Add(R);return true;}
            R.bIntersectsLane=true;
            TArray<FVector> Section;
            for(int32 I=0;I<P.Num();++I){
                const auto A=P[I];if(A.Y==Y)Section.Add(A);
                for(int32 J=I+1;J<P.Num();++J){
                    const auto B=P[J];
                    if((A.Y<Y&&B.Y>Y)||(A.Y>Y&&B.Y<Y)){
                        const double U=(Y-A.Y)/(B.Y-A.Y);
                        Section.Add(FMath::Lerp(A,B,U));
                    }
                }
            }
            if(Section.Num()<4)return false;
            R.MinX=R.MaxX=Section[0].X;R.BottomZ=R.TopZ=Section[0].Z;
            for(const auto& V:Section){R.MinX=FMath::Min(R.MinX,V.X);R.MaxX=FMath::Max(R.MaxX,V.X);
                R.BottomZ=FMath::Min(R.BottomZ,V.Z);R.TopZ=FMath::Max(R.TopZ,V.Z);}
            if(R.MinX>=R.MaxX||R.BottomZ>=R.TopZ)return false;
            R.bRectangle=true;
            for(double X:{R.MinX,R.MaxX})for(double Z:{R.BottomZ,R.TopZ}){
                bool Corner=false;
                for(const auto& V:Section)if(FMath::Abs(V.X-X)<=1.e-6&&FMath::Abs(V.Z-Z)<=1.e-6){Corner=true;break;}
                if(!Corner)R.bRectangle=false;
            }
            // Exact section of the convex hull, rather than forcing a
            // bounding rectangle. Every true edge-plane intersection is
            // included by all pairs. Remove only duplicate and collinear
            // interior points (double precision; no geometric snapping).
            Section.Sort([](const FVector& A,const FVector& B){return A.X!=B.X?A.X<B.X:A.Z<B.Z;});
            TArray<FVector> Unique;
            for(const auto& V:Section)if(Unique.IsEmpty()||!V.Equals(Unique.Last(),1.e-9))Unique.Add(V);
            if(Unique.Num()<3)return false;
            auto Cross=[](const FVector& A,const FVector& B,const FVector& C){
                return (B.X-A.X)*(C.Z-A.Z)-(B.Z-A.Z)*(C.X-A.X);
            };
            TArray<FVector> Low,High;
            auto Push=[&](TArray<FVector>& H,const FVector& V){
                while(H.Num()>=2&&Cross(H[H.Num()-2],H.Last(),V)<=0.)H.Pop();
                H.Add(V);
            };
            for(const auto& V:Unique)Push(Low,V);
            for(int32 I=Unique.Num()-1;I>=0;--I)Push(High,Unique[I]);
            Low.Pop();High.Pop();Low.Append(High);
            if(Low.Num()<3||Low.Num()>128)return false;
            R.Hull=MoveTemp(Low);
            for(const auto& V:R.Hull)UE_LOG(LogTemp,Display,TEXT("GP040_NARROW_HULL actor=%s shape=%d x=%.12f y=%.12f z=%.12f"),
                *Name.ToString(),R.Shape,V.X,V.Y,V.Z);
            Out.Add(R);return true;
        };
        for(const auto& B:G.BoxElems){
            if(B.GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||!B.GetTransform().IsValid()||
               B.X<=0||B.Y<=0||B.Z<=0)return Deny(Name,TEXT("box"));
            TArray<FVector> P;
            const FVector H=FVector(B.X/2.,B.Y/2.,B.Z/2.).ComponentMax(FVector(1.));
            for(double X:{-1.,1.})for(double Y:{-1.,1.})for(double Z:{-1.,1.})
                P.Add(B.GetTransform().TransformPosition(H*FVector(X,Y,Z)));
            if(!Shape(P))return Deny(Name,TEXT("box_section"));
        }
        for(const auto& B:G.ConvexElems){
            if(B.GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics||!B.GetTransform().IsValid())return Deny(Name,TEXT("convex"));
            TArray<FVector> P;for(const auto& V:B.VertexData)P.Add(B.GetTransform().TransformPosition(V));
            if(!Shape(P))return Deny(Name,TEXT("convex_section"));
        }
    }
    return Out;
}
// Exact cold admission of the original contour using the existing native
// Segment format. The same source is loaded independently by each role.
// Explicit elevated placement avoids overlap with the canonical z<=30 floor.
struct FNarrowNativeSection {
    FNarrowLane Lane;
    std::vector<d32::topology::Segment> Segments;
};
inline TOptional<FNarrowNativeSection> AuthoredNarrowSection(uint64_t WorldId,uint64_t Epoch,
                    const d32::terrain::j3::Roster& Roster,bool bRequireResident=false){
    namespace C=d32::terrain::j3;
    if(!WorldId||!Epoch||Roster[0].capsule!=d32::Key{Epoch,1}||Roster[1].capsule!=d32::Key{Epoch,2}||
       !Roster[0].player||!Roster[1].player||Roster[0].player==Roster[1].player||
       !Roster[0].generation||!Roster[1].generation)return {};
    const FSoftObjectPath Path(TEXT("/Game/POIKit/L_AST_Showcase_PWG.L_AST_Showcase_PWG"));
    // Live admission must never trigger a synchronous map load after NP
    // starts. The module pins the independently loaded source before net.
    if(bRequireResident&&!Cast<UWorld>(Path.ResolveObject())){
        UE_LOG(LogTemp,Error,TEXT("GP040_NARROW_SOURCE_DENY gate=not_prewarmed"));
        return {};
    }
    const FString Instance=FString::Printf(TEXT("GP040/Showcase/%llu/%llu/Narrow"),
        (unsigned long long)WorldId,(unsigned long long)Epoch);
    const FName Local(TEXT("NarrowPassageActor_C_0"));
    const auto Raw=DescribeNarrowSource(Path,Instance,Local,FTransform::Identity,3549.461433);
    if(!Raw)return {};
    const FTransform Placement(FQuat::Identity,FVector(100,0,110)-Raw->A);
    const auto Lane=DescribeNarrowSource(Path,Instance,Local,Placement,0.);
    if(!Lane)return {};
    const auto Solids=ReadNarrowSolids(*Lane,Placement);
    if(!Solids)return {};
    FNarrowNativeSection Out{*Lane,{}};
    uint64_t Next=3;
    int32 Floor=0,Roof=0;
    for(const auto& S:*Solids){
        if(!S.bIntersectsLane)continue;
        if(S.Actor==TEXT("StaticMeshActor_76"))++Floor;
        else if(S.Actor==TEXT("StaticMeshActor_69"))++Roof;
        else return {};
        const int32 Count=S.Hull.Num();
        if(Count<3||S.BottomZ<=30.)return {};
        std::vector<d32::XZ> V;
        for(const auto& P:S.Hull){
            d32::XZ Q{float(P.X),float(P.Z)};
            // Round-trip to the existing native float representation.
            // Require a stable cm->m->cm value before putting it on wire.
            for(int32 I=0;I<4;++I)Q=d32::cm(d32::meters(Q));
            if(!d32::wire::eq(Q,d32::cm(d32::meters(Q)))||
               FMath::Abs(double(Q.x)-P.X)>.001||FMath::Abs(double(Q.z)-P.Z)>.001)return {};
            V.push_back(Q);
        }
        double Area=0.;
        for(int32 I=0;I<Count;++I){
            const auto A=V[I],B=V[(I+1)%Count];
            Area+=double(A.x)*B.z-double(A.z)*B.x;
            Out.Segments.push_back({{Epoch,Next++},A,B,true,V[(I+Count-1)%Count],V[(I+2)%Count],.7f});
        }
        if(!(Area>0.))return {};
    }
    if(Floor!=1||Roof!=1||!C::validAuthoredSegments(Out.Segments,Epoch))return {};
    UE_LOG(LogTemp,Display,TEXT("GP040_NARROW_CONTRACT instance=%s edges=%d lane=(%.6f,%.6f,%.6f)"),
        *Instance,int32(Out.Segments.size()),Lane->A.X,Lane->B.X,Lane->A.Z);
    return Out;
}
} // namespace pwg::field::traversal32::authored
