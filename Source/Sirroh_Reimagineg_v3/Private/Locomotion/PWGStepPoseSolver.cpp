#include "PWGStepPoseSolver.h"
#include "DragonIK_Library.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include "Misc/AutomationTest.h"

namespace PWGStepPose
{
static bool Below(const FBinding& B,int32 Index,int32 Ancestor)
{
    for(int32 I=Index;I!=INDEX_NONE;I=B.Parents[I])if(I==Ancestor)return true;
    return false;
}
static bool ValidPose(const FBinding& B,const TArray<FTransform>& P)
{
    if(B.Parents.Num()!=P.Num()||!P.IsValidIndex(B.Pelvis))return false;
    for(int32 I=0;I<P.Num();++I)
        if(B.Parents[I]<INDEX_NONE||B.Parents[I]>=I||P[I].ContainsNaN())return false;
    for(const FLeg& L:B.Legs)
        if(!P.IsValidIndex(L.Thigh)||!P.IsValidIndex(L.Calf)||!P.IsValidIndex(L.Foot)||
           !Below(B,L.Thigh,B.Pelvis)||B.Parents[L.Calf]!=L.Thigh||B.Parents[L.Foot]!=L.Calf||
           !FMath::IsFinite(L.AnkleHeightCm)||L.AnkleHeightCm<1||L.AnkleHeightCm>25)return false;
    return B.Legs[0].Thigh!=B.Legs[1].Thigh;
}
bool Solve(const FBinding& B,const FRequest& R,TArray<FTransform>& ComponentPose,FResult& Out)
{
    Out=FResult{};
    if(!ValidPose(B,ComponentPose)||R.MeshToWorld.ContainsNaN()||
       !R.MeshToWorld.GetScale3D().Equals(FVector::OneVector,0.001)||
       R.SourceLeg<0||R.SourceLeg>1||!FMath::IsFinite(R.Progress)||R.Progress<0||R.Progress>1||
       !FMath::IsFinite(R.TransferProgress)||R.TransferProgress<0||R.TransferProgress>1||
       (R.bTargetStance&&R.TransferProgress>R.Progress+.0001)||
       R.SourceXZ.ContainsNaN()||R.TargetXZ.ContainsNaN()||
       (R.bHasPreviousPelvis&&(R.PreviousPelvisRelativeXZ.ContainsNaN()||
       !FMath::IsFinite(R.MaxRelativeAxisDeltaCm)||R.MaxRelativeAxisDeltaCm<=0.||R.MaxRelativeAxisDeltaCm>24.)))return false;
    TArray<FTransform> Pose=ComponentPose; // fail atomically, no partial solve
    FVector Goals[2],Hips[2],Anchors[2];double Lengths[2][2];double Weights[2];
    const int32 Stance=R.bTargetStance?1-R.SourceLeg:R.SourceLeg;
    for(int32 Side=0;Side<2;++Side)
    {
        const auto& L=B.Legs[Side];
        const FVector A=R.MeshToWorld.TransformPosition(Pose[L.Thigh].GetLocation());
        const FVector K=R.MeshToWorld.TransformPosition(Pose[L.Calf].GetLocation());
        const FVector F=R.MeshToWorld.TransformPosition(Pose[L.Foot].GetLocation());
        Lengths[Side][0]=FVector::Distance(A,K);Lengths[Side][1]=FVector::Distance(K,F);
        if(Lengths[Side][0]<1||Lengths[Side][1]<1)return false;
        const FVector2D Anchor=Side==R.SourceLeg?R.SourceXZ:R.TargetXZ;
        if(!FMath::IsFinite(R.FootWorldY[Side])||R.FootWorldRotation[Side].ContainsNaN()||
           !R.FootWorldRotation[Side].IsNormalized())return false;
        const FVector Target(Anchor.X,R.FootWorldY[Side],Anchor.Y+L.AnkleHeightCm);
        Hips[Side]=A;Anchors[Side]=Target;
        // Keep the stance foot fully locked. Prepare the next plant
        // before switching; release the old plant back to authored pose.
        double Weight=1.0;
        if(Side!=Stance)
            Weight=R.bTargetStance?1.0-FMath::Clamp((R.Progress-R.TransferProgress)/FMath::Max(.15,1.0-R.TransferProgress),0.0,1.0):
                FMath::Clamp(R.Progress/.45,0.0,1.0);
        const double Smooth=Weight*Weight*(3.0-2.0*Weight);
        Weights[Side]=Smooth;
        Goals[Side]=FMath::Lerp(F,Target,Smooth);
        if(Side!=Stance&&!R.bTargetStance)
            Goals[Side].Z+=8.0*FMath::Sin(PI*FMath::Clamp(R.Progress/.45,0.0,1.0));
    }
    // Predict the transfer before it happens. Search the small bounded
    // visual pelvis offset, never the capsule or movement root. A planted
    // foot is a hard reach constraint; the approaching/releasing foot
    // gradually contributes the dip needed to reach its next/old anchor.
    // The correction remains in the XZ plane; no lateral skating.
    const auto Smooth=[](double A,double Z,double X){
        const double U=FMath::Clamp((X-A)/(Z-A),0.0,1.0);return U*U*(3.0-2.0*U);
    };
    const int32 Free=1-Stance;
    // The free foot is not yet a full-distance constraint at early
    // swing or late release. Move its reach target continuously toward
    // the anchor and back, instead of multiplying an enormous penalty.
    const double OtherWeight=R.bTargetStance?1.0-Smooth(FMath::Min(.999,R.TransferProgress),1.0,R.Progress):Smooth(.0,.40,R.Progress);
    // Convex reach disks in world XZ. The old capped penalty had a
    // discontinuity when the free anchor crossed the horizontal reach
    // boundary, switching the optimum directly from 0 to +/-12 cm.
    // Keep the stance disk hard and use continuous squared distance to
    // the other disk. The strictly convex objective has one minimizer.
    constexpr double MaxDip=24.,MaxShift=12.;
    const FVector A=Hips[Stance]-Anchors[Stance];
    const FVector F=Hips[Free]-FMath::Lerp(Goals[Free],Anchors[Free],OtherWeight);
    const double R0=(Lengths[Stance][0]+Lengths[Stance][1])*.979;
    const double R1=(Lengths[Free][0]+Lengths[Free][1])*.979;
    const FVector AuthoredPelvis=R.MeshToWorld.TransformVector(Pose[B.Pelvis].GetLocation());
    const double PreviousX=R.PreviousPelvisRelativeXZ.X-AuthoredPelvis.X;
    const double PreviousD=AuthoredPelvis.Z-R.PreviousPelvisRelativeXZ.Y;
    double MinX=-MaxShift,MaxX=MaxShift,MinD=0.,MaxD=MaxDip,Lo=0.,Hi=0.;
    auto Bounds=[&](){
        if(MinD>MaxD||MinX>MaxX)return false;
        const double Vert=A.Z-FMath::Clamp(A.Z,MinD,MaxD);
        const double WidthSq=R0*R0-A.Y*A.Y-Vert*Vert;
        if(WidthSq<0.)return false;
        const double Width=FMath::Sqrt(WidthSq);
        Lo=FMath::Max(MinX,-A.X-Width);Hi=FMath::Min(MaxX,-A.X+Width);
        return Lo<=Hi;
    };
    if(R.bHasPreviousPelvis){
        const double Limit=R.MaxRelativeAxisDeltaCm;
        MinX=FMath::Max(MinX,PreviousX-Limit);MaxX=FMath::Min(MaxX,PreviousX+Limit);
        MinD=FMath::Max(MinD,PreviousD-Limit);MaxD=FMath::Min(MaxD,PreviousD+Limit);
        Out.bContinuityLimited=true;
        if(!Bounds()){
            // Report the conflict. Do not silently fake stance or stretch
            // the leg. The caller/test must distinguish this fallback.
            Out.bContinuityInfeasible=true;
            MinX=-MaxShift;MaxX=MaxShift;MinD=0.;MaxD=MaxDip;
        }
    }
    if(!Bounds())return false;
    const double Weight=OtherWeight*8.;
    auto Evaluate=[&](double X,double& D){
        const double Sq=R0*R0-A.Y*A.Y-FMath::Square(A.X+X);
        const double Z=FMath::Sqrt(FMath::Max(0.,Sq));
        double L=FMath::Clamp(A.Z-Z,MinD,MaxD),H=FMath::Clamp(A.Z+Z,MinD,MaxD);
        // Minimize the convex cost in dip using its monotone derivative.
        const double XY=FMath::Square(F.X+X)+F.Y*F.Y;
        auto Derivative=[&](double Y){
            const double DZ=Y-F.Z;
            const double Dist=FMath::Sqrt(XY+DZ*DZ);
            return Y+(Dist>R1?Weight*(1.-R1/Dist)*DZ:0.)+(R.bHasPreviousPelvis?2.*(Y-PreviousD):0.);
        };
        if(Derivative(L)>=0.)D=L;
        else if(Derivative(H)<=0.)D=H;
        else {
            for(int32 I=0;I<24;++I){const double M=(L+H)*.5;if(Derivative(M)>0.)H=M;else L=M;}
            D=(L+H)*.5;
        }
        const double Excess=FMath::Max(0.,FMath::Sqrt(XY+FMath::Square(F.Z-D))-R1);
        return D*D+2.25*X*X+Weight*Excess*Excess+
            (R.bHasPreviousPelvis?2.*(FMath::Square(X-PreviousX)+FMath::Square(D-PreviousD)):0.);
    };
    for(int32 I=0;I<28;++I){
        const double X=Lo+(Hi-Lo)/3.,Y=Hi-(Hi-Lo)/3.;
        double DX,DY;
        if(Evaluate(X,DX)<=Evaluate(Y,DY))Hi=Y;else Lo=X;
    }
    const double Shift=(Lo+Hi)*.5;
    double Dip=0.;Evaluate(Shift,Dip);
    if(!FMath::IsFinite(Dip)||!FMath::IsFinite(Shift))return false;
    const FVector Offset=R.MeshToWorld.InverseTransformVectorNoScale(FVector(Shift,0,-Dip));
    for(int32 I=0;I<Pose.Num();++I)if(Below(B,I,B.Pelvis))Pose[I].AddToTranslation(Offset);
    for(int32 Side=0;Side<2;++Side)
    {
        const auto& L=B.Legs[Side];
        const FTransform OldA=Pose[L.Thigh],OldK=Pose[L.Calf],OldF=Pose[L.Foot];
        FVector Goal=R.MeshToWorld.InverseTransformPosition(Goals[Side]);
        const FVector Axis=(OldF.GetLocation()-OldA.GetLocation()).GetSafeNormal();
        FVector Bend=FVector::VectorPlaneProject(OldK.GetLocation()-OldA.GetLocation(),Axis);
        // Existing authored knee plane first; deterministic forward fallback
        // in world movement direction if the authored leg is straight.
        const double Dir=R.TargetXZ.X>=R.SourceXZ.X?1.0:-1.0;
        const FVector Forward=R.MeshToWorld.InverseTransformVectorNoScale(FVector(Dir,0,0));
        if(Bend.SizeSquared()<1)Bend=FVector::VectorPlaneProject(Forward,Axis);
        if(Bend.IsNearlyZero())return false;
        const double Total=Lengths[Side][0]+Lengths[Side][1];
        FVector Ray=Goal-OldA.GetLocation();
        const double Dist=Ray.Size();
        const double Minimum=FMath::Abs(Lengths[Side][0]-Lengths[Side][1])+.01;
        if(Side!=Stance)
        {
            // No sliding of the supporting foot. Only the free limb may
            // shorten its trajectory when the authored pose is too far.
            Goal=OldA.GetLocation()+Ray.GetSafeNormal(UE_SMALL_NUMBER,Axis)*
                FMath::Clamp(Dist,Minimum,Total*.979);
        }
        else if(Dist>Total*.9801||Dist<Minimum)return false;
        const FVector Pole=OldA.GetLocation()+Bend.GetSafeNormal()*Total;
        UDragonIK_Library::Solve_Modified_Direct_TwoBoneIK_3(FTransform::Identity,0,
            Pose[L.Thigh],Pose[L.Calf],Pose[L.Foot],Pole,Goal,Lengths[Side][0],Lengths[Side][1],false,1.f,1.f,.5f,false);
        const FQuat Ground=R.MeshToWorld.GetRotation().Inverse()*R.FootWorldRotation[Side];
        Pose[L.Foot].SetRotation(FQuat::Slerp(OldF.GetRotation(),Ground,Weights[Side]).GetNormalized());
        if(Pose[L.Thigh].ContainsNaN()||Pose[L.Calf].ContainsNaN()||Pose[L.Foot].ContainsNaN())return false;
        if(FMath::Abs(FVector::Distance(Pose[L.Thigh].GetLocation(),Pose[L.Calf].GetLocation())-Lengths[Side][0])>.1||
           FMath::Abs(FVector::Distance(Pose[L.Calf].GetLocation(),Pose[L.Foot].GetLocation())-Lengths[Side][1])>.1||
           FVector::Distance(Pose[L.Foot].GetLocation(),Goal)>.2)return false;
        for(int32 I=0;I<Pose.Num();++I)
        {
            if(I==L.Thigh||I==L.Calf||I==L.Foot)continue;
            int32 P=B.Parents[I];
            while(P!=INDEX_NONE&&P!=L.Thigh&&P!=L.Calf&&P!=L.Foot)P=B.Parents[P];
            if(P!=INDEX_NONE)Pose[I]=Pose[I].GetRelativeTransform(P==L.Thigh?OldA:P==L.Calf?OldK:OldF)*Pose[P];
        }
    }
    Out.PelvisDipCm=Dip;Out.PelvisShiftCm=Shift;Out.StanceLeg=Stance;Out.RequestedWorld=Goals[Stance];
    Out.PelvisRelativeXZ=FVector2D(AuthoredPelvis.X+Shift,AuthoredPelvis.Z-Dip);
    Out.SolvedWorld=R.MeshToWorld.TransformPosition(Pose[B.Legs[Stance].Foot].GetLocation());
    Out.StanceErrorCm=FVector::Distance(Out.RequestedWorld,Out.SolvedWorld);
    ComponentPose=MoveTemp(Pose);return true;
}
static bool ProjectLegBounded(const FBinding& B,const FTransform& MeshToWorld,int32 Side,
    const FVector& PreviousWorld,const FVector& AnchorWorld,double MaxTravelCm,
    TArray<FTransform>& ComponentPose,FContactProjection& Out,bool bVerticalClearance)
{
    Out=FContactProjection{};
    if(!ValidPose(B,ComponentPose)||Side<0||Side>1||PreviousWorld.ContainsNaN()||AnchorWorld.ContainsNaN()||
       MeshToWorld.ContainsNaN()||!MeshToWorld.GetScale3D().Equals(FVector::OneVector,.001)||
       !FMath::IsFinite(MaxTravelCm)||MaxTravelCm<0.||
       MaxTravelCm>(bVerticalClearance?40.:12.))return false;
    if(bVerticalClearance&&(!PreviousWorld.Equals(MeshToWorld.TransformPosition(ComponentPose[B.Legs[Side].Foot].GetLocation()),.001)||
       FMath::Abs(AnchorWorld.X-PreviousWorld.X)>.001||FMath::Abs(AnchorWorld.Y-PreviousWorld.Y)>.001||
       AnchorWorld.Z<PreviousWorld.Z||FMath::Abs(AnchorWorld.Z-PreviousWorld.Z-MaxTravelCm)>.001))return false;
    const auto& L=B.Legs[Side];
    const FTransform OldA=ComponentPose[L.Thigh],OldK=ComponentPose[L.Calf],OldF=ComponentPose[L.Foot];
    const double Upper=FVector::Distance(OldA.GetLocation(),OldK.GetLocation());
    const double Lower=FVector::Distance(OldK.GetLocation(),OldF.GetLocation());
    if(Upper<1.||Lower<1.)return false;
    Out.BeforeWorld=MeshToWorld.TransformPosition(OldF.GetLocation());
    const FVector Difference=AnchorWorld-PreviousWorld;
    Out.GoalWorld=PreviousWorld+Difference.GetClampedToMaxSize(MaxTravelCm);
    FVector Goal=MeshToWorld.InverseTransformPosition(Out.GoalWorld);
    const FVector Axis=(OldF.GetLocation()-OldA.GetLocation()).GetSafeNormal();
    const FVector Bend=FVector::VectorPlaneProject(OldK.GetLocation()-OldA.GetLocation(),Axis);
    if(Axis.IsNearlyZero()||Bend.IsNearlyZero())return false;
    const FVector Ray=Goal-OldA.GetLocation();
    const double Dist=Ray.Size(),Min=FMath::Abs(Upper-Lower)+.01,Max=(Upper+Lower)*.979;
    if(Min>Max)return false;
    const double Reach=FMath::Clamp(Dist,Min,Max);
    Out.bReachLimited=FMath::Abs(Reach-Dist)>.001;
    Goal=OldA.GetLocation()+Ray.GetSafeNormal(UE_SMALL_NUMBER,Axis)*Reach;
    TArray<FTransform> Pose=ComponentPose;
    const FVector Pole=OldA.GetLocation()+Bend.GetSafeNormal()*(Upper+Lower);
    UDragonIK_Library::Solve_Modified_Direct_TwoBoneIK_3(FTransform::Identity,0,
        Pose[L.Thigh],Pose[L.Calf],Pose[L.Foot],Pole,Goal,Upper,Lower,false,1.f,1.f,.5f,false);
    Pose[L.Foot].SetRotation(OldF.GetRotation());
    if(Pose[L.Thigh].ContainsNaN()||Pose[L.Calf].ContainsNaN()||Pose[L.Foot].ContainsNaN()||
       FVector::Distance(Pose[L.Thigh].GetLocation(),OldA.GetLocation())>.01||
       FMath::Abs(FVector::Distance(Pose[L.Thigh].GetLocation(),Pose[L.Calf].GetLocation())-Upper)>.1||
       FMath::Abs(FVector::Distance(Pose[L.Calf].GetLocation(),Pose[L.Foot].GetLocation())-Lower)>.1||
       FVector::Distance(Pose[L.Foot].GetLocation(),Goal)>.2)return false;
    for(int32 I=0;I<Pose.Num();++I)
    {
        if(I==L.Thigh||I==L.Calf||I==L.Foot)continue;
        int32 P=B.Parents[I];
        while(P!=INDEX_NONE&&P!=L.Thigh&&P!=L.Calf&&P!=L.Foot)P=B.Parents[P];
        if(P!=INDEX_NONE)Pose[I]=ComponentPose[I].GetRelativeTransform(P==L.Thigh?OldA:P==L.Calf?OldK:OldF)*Pose[P];
    }
    Out.SolvedWorld=MeshToWorld.TransformPosition(Pose[L.Foot].GetLocation());
    // Do not turn a clearance request into a horizontal slide or a lower
    // foot when reach is infeasible. Commit only an actual vertical gain.
    if(bVerticalClearance&&(!FMath::IsNearlyEqual(Out.SolvedWorld.X,PreviousWorld.X,.2)||
       !FMath::IsNearlyEqual(Out.SolvedWorld.Y,PreviousWorld.Y,.2)||
       Out.SolvedWorld.Z<=PreviousWorld.Z||Out.SolvedWorld.Z>AnchorWorld.Z+.2))return false;
    ComponentPose=MoveTemp(Pose);return true;
}
bool ProjectStance(const FBinding& B,const FTransform& MeshToWorld,int32 Side,
    const FVector& PreviousWorld,const FVector& AnchorWorld,double MaxTravelCm,
    TArray<FTransform>& ComponentPose,FContactProjection& Out)
{
    return ProjectLegBounded(B,MeshToWorld,Side,PreviousWorld,AnchorWorld,MaxTravelCm,ComponentPose,Out,false);
}
bool ProjectClearance(const FBinding& B,const FTransform& MeshToWorld,int32 Side,
    double LiftCm,TArray<FTransform>& ComponentPose,FContactProjection& Out)
{
    Out={};
    if(Side<0||Side>1||!ValidPose(B,ComponentPose)||!FMath::IsFinite(LiftCm)||LiftCm<=0.||LiftCm>40.)return false;
    const FVector F=MeshToWorld.TransformPosition(ComponentPose[B.Legs[Side].Foot].GetLocation());
    return ProjectLegBounded(B,MeshToWorld,Side,F,F+FVector(0,0,LiftCm),LiftCm,ComponentPose,Out,true);
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGStepPoseSolverTest,"PWG.GP050.ContinuousStep.DragonDirectPose",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::EngineFilter)
bool FPWGStepPoseSolverTest::RunTest(const FString&)
{
    using namespace PWGStepPose;
    USkeleton* Skeleton=LoadObject<USkeleton>(nullptr,TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin.SK_UEFN_Mannequin"));
    if(!TestNotNull(TEXT("Authored UEFN skeleton"),Skeleton))return false;
    const auto& Ref=Skeleton->GetReferenceSkeleton();
    FBinding B;B.Pelvis=Ref.FindBoneIndex(TEXT("pelvis"));
    TArray<FTransform> Reference;
    for(int32 I=0;I<Ref.GetNum();++I){
        const int32 Parent=Ref.GetParentIndex(I);B.Parents.Add(Parent);
        const auto& Local=Ref.GetRefBonePose()[I];
        Reference.Add(Parent==INDEX_NONE?Local:Local*Reference[Parent]);
    }
    for(int32 Side=0;Side<2;++Side){
        auto& L=B.Legs[Side];
        L.Thigh=Ref.FindBoneIndex(Side==0?TEXT("thigh_l"):TEXT("thigh_r"));
        L.Calf=Ref.FindBoneIndex(Side==0?TEXT("calf_l"):TEXT("calf_r"));
        L.Foot=Ref.FindBoneIndex(Side==0?TEXT("foot_l"):TEXT("foot_r"));
        if(!Reference.IsValidIndex(L.Foot))return false;
        L.AnkleHeightCm=Reference[L.Foot].GetLocation().Z;
    }
    int32 Passed=0,Total=0;double MaxError=0,MaxDip=0;
    for(int32 Dir:{-1,1})for(int32 SourceLeg:{0,1})for(double Rise:{10.,20.,30.,40.})
    for(double U:{.15,.30,.45,.60,.85}){
        ++Total;
        FRequest R;
        R.MeshToWorld=FTransform(FRotator(0,Dir>0?-90.:90.,0),FVector(Dir*60.*U,0,Rise*U));
        R.SourceXZ=FVector2D(0,0);R.TargetXZ=FVector2D(Dir*60.,Rise);
        R.Progress=U;R.SourceLeg=SourceLeg;R.bTargetStance=U>=.45;
        for(int32 Side=0;Side<2;++Side)
        {
            const auto World=Reference[B.Legs[Side].Foot]*R.MeshToWorld;
            R.FootWorldY[Side]=World.GetLocation().Y;
            R.FootWorldRotation[Side]=World.GetRotation();
        }
        auto Pose=Reference;FResult Result;
        const bool Ok=Solve(B,R,Pose,Result);
        if(TestTrue(FString::Printf(TEXT("Actual bone solve dir=%d leg=%d rise=%.0f progress=%.2f"),Dir,SourceLeg,Rise,U),Ok)){
            ++Passed;MaxError=FMath::Max(MaxError,Result.StanceErrorCm);MaxDip=FMath::Max(MaxDip,Result.PelvisDipCm);
            TestTrue(TEXT("Stance anchored"),Result.StanceErrorCm<.2);
            TestTrue(TEXT("Frozen lateral stance"),FMath::Abs(Result.SolvedWorld.Y-R.FootWorldY[Result.StanceLeg])<.2);
            const auto Actual=Pose[B.Legs[Result.StanceLeg].Foot]*R.MeshToWorld;
            TestTrue(TEXT("Frozen stance rotation"),Actual.GetRotation().Equals(R.FootWorldRotation[Result.StanceLeg],.001));
        }
    }
    FRequest Bad;Bad.TargetXZ=FVector2D(500,100);Bad.Progress=.6;Bad.bTargetStance=true;
    auto Pose=Reference;FResult Result;
    TestFalse(TEXT("Unreachable target rejected"),Solve(B,Bad,Pose,Result));
    TestTrue(TEXT("No partial pose mutation"),Pose[B.Pelvis].Equals(Reference[B.Pelvis]));
    AddInfo(FString::Printf(TEXT("GP050_DRAGON_DIRECT_POSE %d/%d maxError=%.4f maxDip=%.3f"),Passed,Total,MaxError,MaxDip));
    return Passed==Total;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGPostBlendStanceTest,"PWG.GP050.ContinuousStep.PostBlendStance",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::EngineFilter)
bool FPWGPostBlendStanceTest::RunTest(const FString&)
{
    using namespace PWGStepPose;
    auto* Skeleton=LoadObject<USkeleton>(nullptr,TEXT("/Game/Characters/UEFN_Mannequin/Meshes/SK_UEFN_Mannequin.SK_UEFN_Mannequin"));
    if(!TestNotNull(TEXT("Authored skeleton"),Skeleton))return false;
    const auto& Ref=Skeleton->GetReferenceSkeleton();
    FBinding B;B.Pelvis=Ref.FindBoneIndex(TEXT("pelvis"));
    TArray<FTransform> Pose;
    for(int32 I=0;I<Ref.GetNum();++I){
        const int32 P=Ref.GetParentIndex(I);B.Parents.Add(P);
        const auto& R=Ref.GetRefBonePose()[I];Pose.Add(P==INDEX_NONE?R:R*Pose[P]);
    }
    for(int32 Side=0;Side<2;++Side){
        auto& L=B.Legs[Side];
        L.Thigh=Ref.FindBoneIndex(Side==0?TEXT("thigh_l"):TEXT("thigh_r"));
        L.Calf=Ref.FindBoneIndex(Side==0?TEXT("calf_l"):TEXT("calf_r"));
        L.Foot=Ref.FindBoneIndex(Side==0?TEXT("foot_l"):TEXT("foot_r"));
        if(!Pose.IsValidIndex(L.Foot))return false;
        L.AnkleHeightCm=Pose[L.Foot].GetLocation().Z;
    }
    bool Ok=true;
    for(int32 Side=0;Side<2;++Side)for(int32 Dir:{-1,1}){
        const FTransform Mesh(FRotator(0,Dir*90.,0),FVector(250,0,20));
        const auto& L=B.Legs[Side];const auto& Swing=B.Legs[1-Side];
        auto P=Pose;const FVector Start=Mesh.TransformPosition(P[L.Foot].GetLocation());
        const FVector Anchor=Start+FVector(Dir*12.,0,8.);
        FContactProjection C;
        const bool Solved=ProjectStance(B,Mesh,Side,Start,Anchor,4.,P,C);
        Ok&=TestTrue(TEXT("Projected valid pose"),Solved);
        if(!Solved)continue;
        Ok&=TestTrue(TEXT("Goal transition bounded"),FVector::Distance(Start,C.GoalWorld)<=4.0001);
        Ok&=TestTrue(TEXT("Hip and pelvis unchanged"),P[B.Pelvis].Equals(Pose[B.Pelvis])&&P[L.Thigh].GetLocation().Equals(Pose[L.Thigh].GetLocation(),.01));
        Ok&=TestTrue(TEXT("Swing and root unchanged"),P[Swing.Foot].Equals(Pose[Swing.Foot])&&P[0].Equals(Pose[0]));
        Ok&=TestTrue(TEXT("No length change"),FMath::Abs(FVector::Distance(P[L.Thigh].GetLocation(),P[L.Calf].GetLocation())-FVector::Distance(Pose[L.Thigh].GetLocation(),Pose[L.Calf].GetLocation()))<.1);
        const auto Before=P;
        Ok&=TestFalse(TEXT("Reject invalid travel without mutation"),ProjectStance(B,Mesh,Side,Start,Anchor,13.,P,C));
        Ok&=TestTrue(TEXT("Atomic failure"),P[L.Foot].Equals(Before[L.Foot]));
        for(double Lift:{13.,25.,39.}){
            auto V=Before;const FVector Foot=Mesh.TransformPosition(V[L.Foot].GetLocation());
            FContactProjection C2;
            const bool bClearanceSolved=ProjectClearance(B,Mesh,Side,Lift,V,C2);
            Ok&=TestTrue(TEXT("Separate vertical clearance beyond 12cm"),bClearanceSolved);
            if(bClearanceSolved){
                Ok&=TestTrue(TEXT("Vertical-only target reached"),FVector::Distance(C2.SolvedWorld,Foot+FVector(0,0,Lift))<.2);
                Ok&=TestTrue(TEXT("Root and other foot preserved"),V[0].Equals(Before[0])&&V[B.Pelvis].Equals(Before[B.Pelvis])&&V[Swing.Foot].Equals(Before[Swing.Foot]));
            }
            const auto Stable=V;
            Ok&=TestFalse(TEXT("Reject lift beyond continuous-step envelope"),ProjectClearance(B,Mesh,Side,41.,V,C2));
            Ok&=TestTrue(TEXT("Atomic rejected clearance"),V[L.Foot].Equals(Stable[L.Foot]));
        }
    }
    return Ok;
}
#endif
