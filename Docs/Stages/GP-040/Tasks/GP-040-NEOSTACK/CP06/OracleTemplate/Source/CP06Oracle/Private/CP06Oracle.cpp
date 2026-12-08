// CP06 independent native oracle. No NeoStack code/permissions, no writes to assets.
#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Misc/AutomationTest.h"
#include "Rig/IKRigProcessor.h"
#include "Rig/IKRigDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimData/IAnimationDataModel.h"
IMPLEMENT_MODULE(FDefaultModuleImpl, CP06Oracle)

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCP06Solve, "CP06.IK.ActualSolve",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCP06Solve::RunTest(const FString& Parameters)
{
    const auto* Rig=LoadObject<UIKRigDefinition>(nullptr,TEXT("/Game/_CP06/IKR_Solve.IKR_Solve"));
    const auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/_CP06/SK_Tgt.SK_Tgt"));
    if (!TestNotNull(TEXT("NeoStack-authored saved rig"),Rig) ||
        !TestNotNull(TEXT("NeoStack-authored saved mesh"),Mesh)) return false;
    if (!TestTrue(TEXT("one solver in saved rig"),Rig->GetSolverStructs().Num()==1)) return false;
    FIKRigProcessor Proc;
    Proc.Initialize(Rig,Mesh,FIKRigGoalContainer());
    if (!TestTrue(TEXT("native solver initialized"),Proc.IsInitialized())) return false;
    const auto& Skel=Proc.GetSkeleton();
    const int32 Root=Skel.GetBoneIndexFromName(TEXT("upperarm_l"));
    const int32 Mid=Skel.GetBoneIndexFromName(TEXT("lowerarm_l"));
    const int32 Tip=Skel.GetBoneIndexFromName(TEXT("hand_l"));
    if (!TestTrue(TEXT("arm chain exists"),Root!=INDEX_NONE && Mid!=INDEX_NONE && Tip!=INDEX_NONE)) return false;
    const auto* GoalBone=Proc.GetGoalBone(TEXT("ProbeHand"));
    if (!TestTrue(TEXT("goal mapped to hand"),GoalBone && GoalBone->BoneIndex==Tip)) return false;
    const TArray<FTransform>& Ref=Skel.RefPoseGlobal;
    const FVector P0=Ref[Root].GetLocation(), P1=Ref[Mid].GetLocation(), P2=Ref[Tip].GetLocation();
    const double L1=FVector::Distance(P0,P1), L2=FVector::Distance(P1,P2), Reach=L1+L2;
    if (!TestTrue(TEXT("non-degenerate chain"),L1>1 && L2>1)) return false;
    FVector Axis=(P2-P0).GetSafeNormal();
    FVector Side=FVector::CrossProduct(Axis,FVector::UpVector).GetSafeNormal();
    if (Side.IsNearlyZero()) Side=FVector::CrossProduct(Axis,FVector::RightVector).GetSafeNormal();
    const FVector A=P0+Axis*(Reach*0.75)+Side*(Reach*0.15);
    const FVector B=P0+Axis*(Reach*0.75)-Side*(Reach*0.15);
    const double Tol=FMath::Max(1.0,Reach*0.035);
    auto Solve=[&](const FVector& Target,float Alpha,TArray<FTransform>& Pose)->bool {
        Proc.SetInputPoseToRefPose();
        FIKRigGoal Goal(TEXT("ProbeHand"),TEXT("hand_l"));
        Goal.Position=Target; Goal.PositionAlpha=Alpha; Goal.RotationAlpha=0.f;
        Goal.PositionSpace=EIKRigGoalSpace::Component;
        Goal.RotationSpace=EIKRigGoalSpace::Component;
        Proc.SetIKGoal(Goal); Proc.Solve(); Proc.GetOutputPoseGlobal(Pose);
        if(Pose.Num()!=Ref.Num()) return false;
        for(const auto& Transform:Pose) if(Transform.ContainsNaN()) return false;
        return true;
    };
    TArray<FTransform> Baseline,PoseA,PoseB;
    if(!TestTrue(TEXT("three finite native output poses"),Solve(A,0.f,Baseline)&&Solve(A,1.f,PoseA)&&Solve(B,1.f,PoseB))) return false;
    const double Err0=FVector::Distance(Baseline[Tip].GetLocation(),P2);
    const double ErrA=FVector::Distance(PoseA[Tip].GetLocation(),A);
    const double ErrB=FVector::Distance(PoseB[Tip].GetLocation(),B);
    const double Separation=FVector::Distance(PoseA[Tip].GetLocation(),PoseB[Tip].GetLocation());
    const double Motion=FVector::Distance(PoseA[Tip].GetLocation(),Baseline[Tip].GetLocation());
    AddInfo(FString::Printf(TEXT("CP06_SOLVE reach_cm=%.6f tol_cm=%.6f zero_alpha_err_cm=%.6f target_A_err_cm=%.6f target_B_err_cm=%.6f separation_cm=%.6f motion_cm=%.6f"),Reach,Tol,Err0,ErrA,ErrB,Separation,Motion));
    TestTrue(TEXT("zero alpha baseline"),Err0<=Tol);
    TestTrue(TEXT("target A solved"),ErrA<=Tol);
    TestTrue(TEXT("target B solved"),ErrB<=Tol);
    TestTrue(TEXT("nontrivial separate targets"),Separation>=Reach*0.20 && Motion>=Reach*0.05);
    for(const auto* Pose:{&PoseA,&PoseB})
    {
        TestTrue(TEXT("upper arm length preserved"),FMath::Abs(FVector::Distance((*Pose)[Root].GetLocation(),(*Pose)[Mid].GetLocation())-L1)<=Tol);
        TestTrue(TEXT("forearm length preserved"),FMath::Abs(FVector::Distance((*Pose)[Mid].GetLocation(),(*Pose)[Tip].GetLocation())-L2)<=Tol);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCP06Retarget, "CP06.IK.RetargetOutput",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCP06Retarget::RunTest(const FString& Parameters)
{
    const auto* Source=LoadObject<UAnimSequence>(nullptr,TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd"));
    const auto* Result=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/_CP06/AS_Walk_Tgt.AS_Walk_Tgt"));
    const auto* Target=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/_CP06/SK_Tgt.SK_Tgt"));
    if(!TestNotNull(TEXT("source animation"),Source)||!TestNotNull(TEXT("cold-loaded output animation"),Result)||!TestNotNull(TEXT("target mesh"),Target)) return false;
    TestTrue(TEXT("output is distinct asset"),Source!=Result);
    TestTrue(TEXT("output skeleton matches target"),Result->GetSkeleton()==Target->GetSkeleton());
    const auto* Src=Source->GetDataModel();
    const auto* Dst=Result->GetDataModel();
    if(!TestNotNull(TEXT("source data model"),Src)||!TestNotNull(TEXT("output data model"),Dst)) return false;
    const int32 Keys=Dst->GetNumberOfKeys();
    TestTrue(TEXT("nonempty multiframe output"),Keys>1 && Dst->GetNumBoneTracks()>0 && Dst->GetPlayLength()>0);
    TestTrue(TEXT("animation duration preserved"),FMath::Abs(Dst->GetPlayLength()-Src->GetPlayLength())<0.1);
    TArray<FName> Names; Dst->GetBoneTrackNames(Names);
    int32 Moving=0; double MaxTranslation=0.,MaxRotation=0.;
    for(FName Name:Names)
    {
        TArray<FTransform> Transforms; Dst->GetBoneTrackTransforms(Name,Transforms);
        if(Transforms.Num()<2) continue;
        const FTransform& First=Transforms[0];
        double T=0.,R=0.;
        for(const auto& X:Transforms)
        {
            if(!TestFalse(TEXT("finite output track transform"),X.ContainsNaN())) return false;
            T=FMath::Max(T,FVector::Distance(X.GetTranslation(),First.GetTranslation()));
            R=FMath::Max(R,X.GetRotation().AngularDistance(First.GetRotation()));
        }
        if(T>0.1 || R>0.01) ++Moving;
        MaxTranslation=FMath::Max(MaxTranslation,T); MaxRotation=FMath::Max(MaxRotation,R);
    }
    AddInfo(FString::Printf(TEXT("CP06_RETARGET source_seconds=%.6f output_seconds=%.6f keys=%d tracks=%d moving_tracks=%d max_translation_cm=%.6f max_rotation_rad=%.6f"),Src->GetPlayLength(),Dst->GetPlayLength(),Keys,Names.Num(),Moving,MaxTranslation,MaxRotation));
    TestTrue(TEXT("output contains nonconstant bone animation"),Moving>=3 && MaxRotation>0.01);
    return true;
}
#endif
