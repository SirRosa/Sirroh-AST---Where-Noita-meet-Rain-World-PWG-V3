#pragma once
#include "CoreMinimal.h"
#include "PWGStepCorrectionTiming.h"

namespace PWGStepPose
{
// Local-space corrections relative to the continuously evaluated animation.
// No movement root ownership. Losing/changing a native plan does not reset
// the visible pose, and a repeated evaluation cannot spend extra time.
struct FLocalCorrection
{
    FVector Translation=FVector::ZeroVector;
    FQuat Rotation=FQuat::Identity;

    void Approach(const FLocalCorrection& Goal,const FCorrectionBudget& Budget)
    {
        const FVector Delta=Goal.Translation-Translation;
        const double Dist=Delta.Size();
        if(Dist>UE_SMALL_NUMBER)
            Translation+=Delta*Budget.TranslationFraction(Dist);
        const double Angle=Rotation.AngularDistance(Goal.Rotation);
        if(Angle>UE_SMALL_NUMBER)
            Rotation=FQuat::Slerp(Rotation,Goal.Rotation,Budget.RotationFraction(FMath::RadiansToDegrees(Angle))).GetNormalized();
    }
    bool IsNeutral()const
    {
        return Translation.IsNearlyZero(.01)&&Rotation.AngularDistance(FQuat::Identity)<.0002;
    }
    static FLocalCorrection Between(const FTransform& Base,const FTransform& Target)
    {
        FLocalCorrection C;
        C.Translation=Target.GetTranslation()-Base.GetTranslation();
        C.Rotation=(Target.GetRotation()*Base.GetRotation().Inverse()).GetNormalized();
        return C;
    }
    FTransform Apply(const FTransform& Base)const
    {
        FTransform Out=Base;
        Out.AddToTranslation(Translation);
        Out.SetRotation((Rotation*Base.GetRotation()).GetNormalized());
        return Out;
    }
};
struct FPoseContinuity
{
    TArray<FLocalCorrection> Corrections;
    FRenderCorrectionClock Clock;
    TArray<FTransform> PreviousBase,PreviousOutput;
    double MaxBaseDegrees=0.,MaxOutputDegrees=0.,MaxOutputCm=0.,MaxCorrectionDegrees=0.,MaxCorrectionCm=0.;
    void Reset(){*this=FPoseContinuity{};}
    bool Apply(uint64 Now,double DeltaTime,const TArray<int32>& Joints,
        const TArray<FTransform>& Base,const TArray<FTransform>* Target,TArray<FTransform>& Out)
    {
        if(Target&&Target->Num()!=Base.Num())return false;
        for(int32 I:Joints)
            if(!Base.IsValidIndex(I)||Base[I].ContainsNaN()||(Target&&(*Target)[I].ContainsNaN()))return false;
        if(Corrections.Num()!=Joints.Num()){Reset();Corrections.SetNum(Joints.Num());}
        const bool bNewFrame=!Clock.HasFrame||Now>Clock.Frame;
        const bool bAdjacent=Clock.HasFrame&&Now>Clock.Frame&&Now-Clock.Frame==1;
        const auto Budget=Clock.Advance(Now,DeltaTime);
        if(bNewFrame)MaxBaseDegrees=MaxOutputDegrees=MaxOutputCm=MaxCorrectionDegrees=MaxCorrectionCm=0.;
        const bool bHavePrevious=PreviousBase.Num()==Joints.Num()&&PreviousOutput.Num()==Joints.Num();
        if(!bHavePrevious){PreviousBase.SetNum(Joints.Num());PreviousOutput.SetNum(Joints.Num());}
        Out=Base;
        for(int32 I=0;I<Joints.Num();++I)
        {
            const int32 J=Joints[I];
            const auto Goal=Target?FLocalCorrection::Between(Base[J],(*Target)[J]):FLocalCorrection{};
            const auto Old=Corrections[I];
            if(Budget.Seconds>0.)Corrections[I].Approach(Goal,Budget);
            Out[J]=Corrections[I].Apply(Base[J]);
            if(bNewFrame){
                MaxCorrectionCm=FMath::Max(MaxCorrectionCm,FVector::Distance(Old.Translation,Corrections[I].Translation));
                MaxCorrectionDegrees=FMath::Max(MaxCorrectionDegrees,FMath::RadiansToDegrees(Old.Rotation.AngularDistance(Corrections[I].Rotation)));
                if(bHavePrevious&&bAdjacent){
                    MaxBaseDegrees=FMath::Max(MaxBaseDegrees,FMath::RadiansToDegrees(PreviousBase[I].GetRotation().AngularDistance(Base[J].GetRotation())));
                    MaxOutputDegrees=FMath::Max(MaxOutputDegrees,FMath::RadiansToDegrees(PreviousOutput[I].GetRotation().AngularDistance(Out[J].GetRotation())));
                    MaxOutputCm=FMath::Max(MaxOutputCm,FVector::Distance(PreviousOutput[I].GetTranslation(),Out[J].GetTranslation()));
                }
                PreviousBase[I]=Base[J];PreviousOutput[I]=Out[J];
            }
        }
        return true;
    }
    // The final Cartesian constraint is part of this presentation layer.
    // Rebase release on what was actually applied, without spending another
    // interpolation budget or rewriting the native/render clocks.
    bool AdoptFinal(int32 Slot,const FTransform& Base,const FTransform& Final)
    {
        if(!Corrections.IsValidIndex(Slot)||!PreviousOutput.IsValidIndex(Slot)||
           Base.ContainsNaN()||Final.ContainsNaN())return false;
        Corrections[Slot]=FLocalCorrection::Between(Base,Final);
        PreviousOutput[Slot]=Final;
        return true;
    }
    bool IsNeutral()const
    {
        for(const auto& C:Corrections)if(!C.IsNeutral())return false;
        return true;
    }
};
}
