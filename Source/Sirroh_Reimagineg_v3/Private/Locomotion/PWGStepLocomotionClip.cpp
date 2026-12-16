#include "PWGStepLocomotionClip.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimTypes.h"
#include "ReferenceSkeleton.h"
#include "BonePose.h"

namespace PWGStepPose
{
const TCHAR* AuthoredLocomotionPath(bool bRun)
{
    return bRun?
        TEXT("/Game/Characters/UEFN_Mannequin/Animations/Run/M_Relaxed_Run_Loop_F.M_Relaxed_Run_Loop_F"):
        TEXT("/Game/Characters/UEFN_Mannequin/Animations/Walk/M_Relaxed_Walk_Loop_F.M_Relaxed_Walk_Loop_F");
}
bool FLocomotionClip::Build(UAnimSequence& Sequence)
{
    Frames.Reset();
    if(!IsInGameThread()||!Sequence.GetSkeleton()||Sequence.IsValidAdditive()||Sequence.GetPlayLength()<=0)return false;
    const auto& Ref=Sequence.GetSkeleton()->GetReferenceSkeleton();
    static const TCHAR* JointNames[JointCount]={TEXT("pelvis"),TEXT("thigh_l"),TEXT("calf_l"),TEXT("foot_l"),TEXT("ball_l"),
        TEXT("thigh_r"),TEXT("calf_r"),TEXT("foot_r"),TEXT("ball_r")};
    int32 Indices[JointCount];
    for(int32 J=0;J<JointCount;++J){
        Names[J]=FName(JointNames[J]);Indices[J]=Ref.FindBoneIndex(Names[J]);
        if(Indices[J]==INDEX_NONE)return false;
    }
    for(int32 Side=0;Side<2;++Side){
        const int32 J=1+4*Side;
        if(Ref.GetParentIndex(Indices[J])!=Indices[0])return false;
        for(int32 I=J+1;I<J+4;++I)if(Ref.GetParentIndex(Indices[I])!=Indices[I-1])return false;
    }
    const int32 Parent=Ref.GetParentIndex(Indices[0]);
    if(Parent==INDEX_NONE)return false;
    // The animation's root motion is excluded. Sample only authored
    // bone-local motion; preserve the reference parent orientation.
    TArray<FTransform> Rest;
    for(int32 I=0;I<Ref.GetNum();++I){
        const int32 P=Ref.GetParentIndex(I);const auto& Local=Ref.GetRefBonePose()[I];
        Rest.Add(P==INDEX_NONE?Local:Local*Rest[P]);
    }
    for(int32 I=0;I<SampleCount;++I){
        FFrame F;
        const FAnimExtractContext C(double(Sequence.GetPlayLength())*I/SampleCount,false);
        for(int32 J=0;J<JointCount;++J){
            auto& L=F.Local[J];L=Ref.GetRefBonePose()[Indices[J]];
            Sequence.GetBoneTransform(L,FSkeletonPoseBoneIndex(Indices[J]),C,false);
            if(L.ContainsNaN()||L.GetRotation().SizeSquared()<UE_SMALL_NUMBER||
               !L.GetScale3D().Equals(FVector::OneVector,.05)){Frames.Reset();return false;}
            L.NormalizeRotation();
        }
        const FTransform Pelvis=F.Local[0]*Rest[Parent];
        for(int32 Side=0;Side<2;++Side){
            const int32 J=1+4*Side;
            const auto A=F.Local[J]*Pelvis;
            const auto K=F.Local[J+1]*A;
            const auto Foot=F.Local[J+2]*K;
            if(FVector::Distance(A.GetLocation(),K.GetLocation())<1||FVector::Distance(K.GetLocation(),Foot.GetLocation())<1){
                Frames.Reset();return false;
            }
            F.Feet[Side]=Foot.GetLocation();
        }
        Frames.Add(F);
    }
    // Locate a low stance foot near the root (midstance) in each
    // authored cycle. Use phase continuity rather than arbitrary time.
    // The clips contain several gait cycles. Detect a genuine adjacent
    // left/right midstance pair, not half of the full asset duration.
    double MinZ[2]={MAX_dbl,MAX_dbl};
    for(const auto& F:Frames)for(int32 S=0;S<2;++S)MinZ[S]=FMath::Min(MinZ[S],F.Feet[S].Z);
    auto Score=[&](int32 Frame,int32 S){
        const auto& F=Frames[Frame%SampleCount];const auto& Foot=F.Feet[S];
        return FMath::Abs(Foot.Y)+2.0*(Foot.Z-MinZ[S])+.25*FMath::Max(0.,Foot.Z-F.Feet[1-S].Z);
    };
    const bool bRun=Sequence.GetName().Contains(TEXT("_Run_"));
    const double Dt=double(Sequence.GetPlayLength())/SampleCount;
    const int32 Lo=FMath::Max(2,FMath::CeilToInt((bRun?.15:.25)/Dt));
    const int32 Hi=FMath::Min(SampleCount/2,FMath::FloorToInt((bRun?.55:.85)/Dt));
    if(Lo>Hi){Frames.Reset();return false;}
    for(int32 Side=0;Side<2;++Side){
        double Best=MAX_dbl;
        for(int32 I=0;I<SampleCount;++I)for(int32 Span=Lo;Span<=Hi;++Span){
            const double Cost=Score(I,Side)+Score(I+Span,1-Side)+12.*FMath::Abs(Span*Dt-(bRun?.30:.50));
            if(Cost<Best){Best=Cost;PhaseStart[Side]=I;PhaseSpan[Side]=Span;}
        }
    }
    Source=Sequence.GetPathName();
    return Frames.Num()==SampleCount;
}
bool FLocomotionClip::Apply(const FReferenceSkeleton& Target,int32 SourceLeg,double Progress,double Alpha,TArray<FTransform>& Locals)const
{
    if(Frames.Num()!=SampleCount||SourceLeg<0||SourceLeg>1||!FMath::IsFinite(Progress)||Progress<0||Progress>1||
       !FMath::IsFinite(Alpha)||Alpha<0||Alpha>1||Locals.Num()!=Target.GetNum())return false;
    int32 Indices[JointCount];
    for(int32 J=0;J<JointCount;++J){Indices[J]=Target.FindBoneIndex(Names[J]);if(!Locals.IsValidIndex(Indices[J]))return false;}
    for(int32 Side=0;Side<2;++Side){
        const int32 J=1+4*Side;
        if(Target.GetParentIndex(Indices[J])!=Indices[0])return false;
        for(int32 I=J+1;I<J+4;++I)if(Target.GetParentIndex(Indices[I])!=Indices[I-1])return false;
    }
    // One planned stride passes from one midstance to the other.
    // The solver, not the clip, controls the exact stance transition.
    if(PhaseSpan[SourceLeg]<=0)return false;
    const double Cursor=PhaseStart[SourceLeg]+Progress*PhaseSpan[SourceLeg];
    const int32 K=FMath::FloorToInt(Cursor);
    const double Blend=Cursor-K;
    const auto& A=Frames[K%SampleCount];
    const auto& B=Frames[(K+1)%SampleCount];
    FTransform Candidate[JointCount];
    for(int32 J=0;J<JointCount;++J){
        FTransform V;V.Blend(A.Local[J],B.Local[J],float(Blend));
        Candidate[J].Blend(Locals[Indices[J]],V,float(Alpha));
        Candidate[J].NormalizeRotation();
        if(Candidate[J].ContainsNaN())return false;
    }
    for(int32 J=0;J<JointCount;++J)Locals[Indices[J]]=Candidate[J];
    return true;
}
}
