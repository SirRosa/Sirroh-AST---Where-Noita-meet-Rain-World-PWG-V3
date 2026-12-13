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
       R.SourceXZ.ContainsNaN()||R.TargetXZ.ContainsNaN())return false;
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
    const double OtherWeight=R.bTargetStance?1.0-Smooth(FMath::Min(.85,FMath::Max(.70,R.TransferProgress)),1.0,R.Progress):Smooth(.0,.30,R.Progress);
    auto Needed=[&](int32 Side,double Shift){
        const FVector Delta=Hips[Side]+FVector(Shift,0,0)-Anchors[Side];
        const double Reach=(Lengths[Side][0]+Lengths[Side][1])*.979;
        const double H=FVector2D(Delta.X,Delta.Y).Size();
        if(H>=Reach)return MAX_dbl;
        return FMath::Max(0.0,Delta.Z-FMath::Sqrt(FMath::Max(0.0,Reach*Reach-H*H)));
    };
    double Dip=0,Shift=0,Best=MAX_dbl;
    auto Consider=[&](double X){
        const double Required=Needed(Stance,X);
        if(Required>24.0)return;
        // Never demand an impossible second lock. Only anticipate a
        // reachable alternative and cap its contribution continuously.
        const double Other=Needed(Free,X);
        const double Wanted=FMath::Max(Required,OtherWeight*FMath::Min(24.0,Other));
        const double Excess=FMath::Max(0.,FMath::Min(60.,Other)-24.);
        const double Cost=Wanted*Wanted+2.25*X*X+OtherWeight*4.*Excess*Excess;
        if(Cost<Best){Best=Cost;Dip=Wanted;Shift=X;}
    };
    for(int32 I=-24;I<=24;++I)Consider(I*.5);
    if(Best==MAX_dbl||!FMath::IsFinite(Dip)||!FMath::IsFinite(Shift))return false;
    const double Coarse=Shift;
    for(int32 I=-5;I<=5;++I)Consider(FMath::Clamp(Coarse+I*.05,-12.0,12.0));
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
    Out.SolvedWorld=R.MeshToWorld.TransformPosition(Pose[B.Legs[Stance].Foot].GetLocation());
    Out.StanceErrorCm=FVector::Distance(Out.RequestedWorld,Out.SolvedWorld);
    ComponentPose=MoveTemp(Pose);return true;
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
#endif
