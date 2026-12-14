#include "Physics2D/PWGv3ProxyAnimationFloor.h"
#include "Physics2D/PWGv3ContinuousStepPresentation.h"
#include "Physics2D/PWGv3ProxyAnimationFloorMath.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FVector UPWGv3ProxyAnimationFloor::ResolveProxyGroundNormal(APawn* Pawn, FVector OriginalNormal)
{
    // Candidate remains explicitly opt-in until a scoped runtime acceptance.
#if UE_BUILD_DEVELOPMENT
    if(!FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050ProxyGroundNormal")))return OriginalNormal;
#else
    return OriginalNormal;
#endif
    // Do not change any original AST movement/stance, physics or terrain
    // state. Leave unsupported, airborne and locally owned paths untouched.
    if(!IsInGameThread()||!IsValid(Pawn)||!PWGv3ContinuousStep::NetworkRequested()||
       Pawn->GetLocalRole()!=ROLE_SimulatedProxy||Pawn->IsLocallyControlled())return OriginalNormal;
    FPWGv3ContinuousStepRead Sample;
    if(!PWGv3ContinuousStep::Read(*Pawn,Sample)||!Sample.bFloorOnly||Sample.bClearanceOnly)return OriginalNormal;
    const auto* Capsule=Pawn->FindComponentByClass<UCapsuleComponent>();
    const FVector Center=Pawn->GetActorLocation();
    if(!Capsule||Center.ContainsNaN()||!Center.Equals(Capsule->GetComponentLocation(),.1))return OriginalNormal;
    // Query a single exact installed native surface. At a cell edge or
    // discontinuity we retain the authored input rather than invent a slope.
    constexpr double DX=1.;
    double L=0.,C=0.,R=0.;
    uint64 LK=0,CK=0,RK=0;
    if(!PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Center.X-DX,L,LK)||
       !PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Center.X,C,CK)||
       !PWGv3ContinuousStep::ReadStaticFloor(*Pawn,Sample.Frame,Center.X+DX,R,RK))return OriginalNormal;
    double NX=0.,NZ=0.;
    if(!PWGProxyAnimationFloor::Resolve(L,C,R,LK,CK,RK,Center.Z-Capsule->GetScaledCapsuleHalfHeight(),NX,NZ))return OriginalNormal;
    const FVector Normal(NX,0.,NZ);
    if(Normal.ContainsNaN()||!Normal.IsNormalized()||Normal.Z<=0.)return OriginalNormal;
#if UE_BUILD_DEVELOPMENT
    if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050StepCourse"))&&GFrameCounter%10==0)
    {
        const auto* PS=Pawn->GetPlayerState();
        UE_LOG(LogTemp,Display,TEXT("GP050_PROXY_ANIM_GROUND render=%llu frame=%llu player=%d key=%llu input=%s resolved=%s"),
            GFrameCounter,Sample.Frame,PS?PS->GetPlayerId():INDEX_NONE,CK,*OriginalNormal.ToString(),*Normal.ToString());
    }
#endif
    return Normal;
}
