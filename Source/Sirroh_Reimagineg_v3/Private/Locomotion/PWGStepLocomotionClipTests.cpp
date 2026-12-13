#include "PWGStepLocomotionClip.h"
#include "PWGStepPoseSolver.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "ReferenceSkeleton.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPWGStepAnimatedTraceTest,"PWG.GP050.ContinuousStep.AnimatedNativeTrace",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::EngineFilter)
bool FPWGStepAnimatedTraceTest::RunTest(const FString&)
{
    using namespace PWGStepPose;
    FString Path;
    if(!FParse::Value(FCommandLine::Get(),TEXT("PWGStepPoseTrace="),Path)){
        AddError(TEXT("Missing native pose trace"));return false;
    }
    TArray<FString> Lines;
    if(!FFileHelper::LoadFileToStringArray(Lines,*Path)||Lines.Num()<2||
       Lines[0]!=TEXT("case,dir,speed,fixture,rise,tick,x,z,vx,vz,sourceX,sourceZ,targetX,targetZ,progress,targetStance,grounded,kind")){
        AddError(TEXT("Invalid native trace"));return false;
    }
    FLocomotionClip Clips[2];
    UAnimSequence* Anim[2];
    for(int32 I=0;I<2;++I){
        Anim[I]=LoadObject<UAnimSequence>(nullptr,AuthoredLocomotionPath(I==1));
        if(!TestNotNull(TEXT("Authored locomotion sequence"),Anim[I])||
           !TestTrue(TEXT("Valid sampled clip"),Clips[I].Build(*Anim[I])))return false;
        AddInfo(FString::Printf(TEXT("GP050_CLIP %s length=%.4f phases=%d,%d spans=%d,%d"),*Anim[I]->GetPathName(),
            Anim[I]->GetPlayLength(),Clips[I].PhaseStart[0],Clips[I].PhaseStart[1],Clips[I].PhaseSpan[0],Clips[I].PhaseSpan[1]));
    }
    if(!TestTrue(TEXT("Same authored skeleton"),Anim[0]->GetSkeleton()==Anim[1]->GetSkeleton()))return false;
    const auto& Ref=Anim[0]->GetSkeleton()->GetReferenceSkeleton();
    FBinding Binding;Binding.Pelvis=Ref.FindBoneIndex(TEXT("pelvis"));
    TArray<FTransform> Rest=Ref.GetRefBonePose(),Reference;
    auto Component=[&](const TArray<FTransform>& Locals){
        TArray<FTransform> Result;
        for(int32 I=0;I<Locals.Num();++I){
            const int32 P=Ref.GetParentIndex(I);Result.Add(P==INDEX_NONE?Locals[I]:Locals[I]*Result[P]);
        }
        return Result;
    };
    Reference=Component(Rest);
    for(int32 I=0;I<Ref.GetNum();++I)Binding.Parents.Add(Ref.GetParentIndex(I));
    for(int32 Side=0;Side<2;++Side){
        auto& L=Binding.Legs[Side];
        L.Thigh=Ref.FindBoneIndex(Side==0?TEXT("thigh_l"):TEXT("thigh_r"));
        L.Calf=Ref.FindBoneIndex(Side==0?TEXT("calf_l"):TEXT("calf_r"));
        L.Foot=Ref.FindBoneIndex(Side==0?TEXT("foot_l"):TEXT("foot_r"));
        if(!Reference.IsValidIndex(L.Foot))return false;
        L.AnkleHeightCm=Reference[L.Foot].GetLocation().Z;
    }
    int32 Total=0,Passed=0,Case=0,CasePass=0,CaseTotal=0,Cases=0,NativeAir=0;
    double MaxError=0,MaxDip=0,MaxDrift=0,MaxDipChange=0,MaxShiftChange=0,MaxPelvisDelta=0,Transfer=.45;
    bool bTransferred=false;
    int32 ContinuityConflicts=0;double MaxRelativeAxisDelta=0.;
    struct FHistory {int32 Stance=INDEX_NONE;FVector Foot=FVector::ZeroVector,Pelvis=FVector::ZeroVector;double Dip=0,Shift=0;bool bValid=false;FVector2D RelativeXZ=FVector2D::ZeroVector;};
    FHistory Hist[2];FFrameHistory Temporal[2];
    int32 Repeated=0;
    auto Flush=[&](){
        if(Case)AddInfo(FString::Printf(TEXT("GP050_ANIMATED_CASE %d %d/%d"),Case,CasePass,CaseTotal));
        CasePass=CaseTotal=0;for(auto& H:Hist)H=FHistory{};for(auto& H:Temporal)H.Reset();Transfer=.45;bTransferred=false;
    };
    int64 LastTick=-1;
    for(int32 Index=1;Index<Lines.Num();++Index){
        TArray<FString> Cells;
        Lines[Index].ParseIntoArray(Cells,TEXT(","),false);
        if(Cells.Num()!=18){AddError(TEXT("Malformed trace row"));return false;}
        double V[18];for(int32 I=0;I<18;++I)if(!LexTryParseString(V[I],*Cells[I])||!FMath::IsFinite(V[I])){
            AddError(TEXT("Non-finite trace row"));return false;
        }
        if(int32(V[0])!=Case){
            Flush();if(int32(V[0])!=Case+1)return false;
            Case=int32(V[0]);++Cases;LastTick=-1;
        }
        const int64 Tick=int64(V[5]);
        if(Tick<=LastTick||(V[1]!=-1&&V[1]!=1)||V[14]<0||V[14]>1||(V[15]!=0&&V[15]!=1))return false;
        const bool bConsecutive=Tick==LastTick+1;LastTick=Tick;
        const bool bRun=V[2]>200,bTarget=V[15]!=0;const double U=V[14];
        NativeAir+=V[16]==0;
        if(bTarget&&!bTransferred){Transfer=U;bTransferred=true;}
        const FTransform MeshToWorld(FRotator(0,V[1]>0?-90.:90.,0),FVector(V[6],0,V[7]-86.));
        for(int32 Side=0;Side<2;++Side){
            ++Total;++CaseTotal;
            auto Locals=Rest;
            if(!Clips[bRun?1:0].Apply(Ref,Side,U,1.,Locals))return false;
            auto Pose=Component(Locals);FRequest R;
            R.MeshToWorld=MeshToWorld;R.SourceXZ=FVector2D(V[10],V[11]);R.TargetXZ=FVector2D(V[12],V[13]);
            R.Progress=U;R.SourceLeg=Side;R.bTargetStance=bTarget;R.TransferProgress=Transfer;
            for(int32 F=0;F<2;++F){
                const auto World=Reference[Binding.Legs[F].Foot]*MeshToWorld;
                R.FootWorldY[F]=World.GetLocation().Y;R.FootWorldRotation[F]=World.GetRotation();
            }
            FResult Result;
            if(!Temporal[Side].Prepare(uint64(Tick),R))return false;
            const auto Old=Pose;
            const bool Ok=Solve(Binding,R,Pose,Result);
            bool Valid=Ok&&Result.StanceErrorCm<.2&&Pose[0].Equals(Old[0],.0001);
            if(Valid){
                Temporal[Side].Commit(uint64(Tick),Result);
                // Re-evaluate the exact native tick as a repeated render.
                // Its predecessor and budget must remain identical.
                auto RepeatPose=Old;FResult RepeatResult;FRequest Repeat=R;
                if(!Temporal[Side].Prepare(uint64(Tick),Repeat)||
                    Repeat.bHasPreviousPelvis!=R.bHasPreviousPelvis||
                    !Repeat.PreviousPelvisRelativeXZ.Equals(R.PreviousPelvisRelativeXZ,.0001)||
                    Repeat.MaxRelativeAxisDeltaCm!=R.MaxRelativeAxisDeltaCm||
                    !Solve(Binding,Repeat,RepeatPose,RepeatResult)||
                    !RepeatResult.PelvisRelativeXZ.Equals(Result.PelvisRelativeXZ,.0001))return false;
                Temporal[Side].Commit(uint64(Tick),RepeatResult);++Repeated;
                const auto& L=Binding.Legs[Result.StanceLeg];
                const auto World=Pose[L.Foot]*MeshToWorld;
                Valid=World.GetRotation().Equals(R.FootWorldRotation[Result.StanceLeg],.001);
                auto& H=Hist[Side];
                if(Result.bContinuityInfeasible){
                    ++ContinuityConflicts;
                    if(ContinuityConflicts<=20)AddInfo(FString::Printf(TEXT("GP050_CONTINUITY_CONFLICT case=%d tick=%lld side=%d phase=%.4f target=%d"),Case,Tick,Side,U,int32(bTarget)));
                }
                if(R.bHasPreviousPelvis){
                    const FVector2D D=Result.PelvisRelativeXZ-H.RelativeXZ;
                    MaxRelativeAxisDelta=FMath::Max(MaxRelativeAxisDelta,FMath::Max(FMath::Abs(D.X),FMath::Abs(D.Y)));
                }
                if(H.bValid&&bConsecutive){
                    MaxDipChange=FMath::Max(MaxDipChange,FMath::Abs(Result.PelvisDipCm-H.Dip));
                    MaxShiftChange=FMath::Max(MaxShiftChange,FMath::Abs(Result.PelvisShiftCm-H.Shift));
                    const FVector Pelvis=MeshToWorld.TransformPosition(Pose[Binding.Pelvis].GetLocation());
                    const double Delta=FVector::Distance(H.Pelvis,Pelvis);
                    if(Delta>MaxPelvisDelta){
                        MaxPelvisDelta=Delta;
                        if(Delta>5.)AddInfo(FString::Printf(TEXT("GP050_PELVIS_PEAK case=%d tick=%lld side=%d phase=%.4f nativeStance=%d previous=%d delta=%.3f dip=%.3f->%.3f shift=%.3f->%.3f previousPelvis=%s pelvis=%s"),
                            Case,Tick,Side,U,Result.StanceLeg,H.Stance,Delta,H.Dip,Result.PelvisDipCm,H.Shift,Result.PelvisShiftCm,*H.Pelvis.ToString(),*Pelvis.ToString()));
                    }
                    if(H.Stance==Result.StanceLeg){
                        const double Drift=FVector::Distance(H.Foot,World.GetLocation());
                        MaxDrift=FMath::Max(MaxDrift,Drift);Valid&=Drift<.2;
                    }
                }
                H={Result.StanceLeg,World.GetLocation(),MeshToWorld.TransformPosition(Pose[Binding.Pelvis].GetLocation()),Result.PelvisDipCm,Result.PelvisShiftCm,true,Result.PelvisRelativeXZ};
            }else Hist[Side]=FHistory{};
            if(Valid){
                ++Passed;++CasePass;MaxError=FMath::Max(MaxError,Result.StanceErrorCm);MaxDip=FMath::Max(MaxDip,Result.PelvisDipCm);
            }else if(CaseTotal<=4||CaseTotal-CasePass<=3)
                AddInfo(FString::Printf(TEXT("GP050_ANIMATED_REJECT case=%d tick=%lld side=%d kind=%.0f phase=%.3f x=%.3f z=%.3f"),
                    Case,Tick,Side,V[17],U,V[6],V[7]));
        }
    }
    Flush();
    AddInfo(FString::Printf(TEXT("GP050_ANIMATED_NATIVE_TRACE %d/%d cases=%d nativeAirSamples=%d error=%.5f drift=%.5f dip=%.3f maxDipDelta=%.3f maxShiftDelta=%.3f maxPelvisDelta=%.3f"),
        Passed,Total,Cases,NativeAir,MaxError,MaxDrift,MaxDip,MaxDipChange,MaxShiftChange,MaxPelvisDelta));
    AddInfo(FString::Printf(TEXT("GP050_TEMPORAL_CONTINUITY conflicts=%d maxRelativeAxisDelta=%.4f"),ContinuityConflicts,MaxRelativeAxisDelta));
    FFrameHistory Probe;FRequest P;FResult V;V.PelvisRelativeXZ=FVector2D(1.,90.);
    bool HistoryOK=Probe.Prepare(10,P)&&!P.bHasPreviousPelvis;
    Probe.Commit(10,V);HistoryOK&=Probe.Prepare(10,P)&&!P.bHasPreviousPelvis;
    HistoryOK&=Probe.Prepare(12,P)&&P.bHasPreviousPelvis&&P.MaxRelativeAxisDeltaCm==6.;
    V.PelvisRelativeXZ=FVector2D(2.,91.);Probe.Commit(12,V);
    HistoryOK&=Probe.Prepare(12,P)&&P.PreviousPelvisRelativeXZ.Equals(FVector2D(1.,90.))&&P.MaxRelativeAxisDeltaCm==6.;
    HistoryOK&=!Probe.Prepare(11,P);
    HistoryOK&=Probe.Prepare(20,P)&&P.MaxRelativeAxisDeltaCm==12.;
    Probe.Reset();HistoryOK&=Probe.Prepare(1,P)&&!P.bHasPreviousPelvis;
    AddInfo(FString::Printf(TEXT("GP050_FRAME_HISTORY repeated=%d lifecycle=%d"),Repeated,int32(HistoryOK)));
    const bool IK=TestTrue(TEXT("All actual native samples solve both authored leg variants"),Cases==40&&Total==2872&&Passed==Total);
    const bool Continuous=TestTrue(TEXT("Temporal feasibility and bounded relative displacement"),ContinuityConflicts==0&&MaxRelativeAxisDelta<=3.001&&MaxPelvisDelta<=9.);
    return IK&&Continuous&&TestTrue(TEXT("Repeated evaluation and history lifecycle"),HistoryOK&&Repeated==Total);
}
#endif
