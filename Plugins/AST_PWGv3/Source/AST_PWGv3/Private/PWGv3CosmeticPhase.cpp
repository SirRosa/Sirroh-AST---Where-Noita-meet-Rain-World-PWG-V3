#include "PWGv3CosmeticPhase.h"
#include "PWGv3SandboxGameMode.h"
#include "GameFramework/Pawn.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
bool ValidSample(const FPWGv3CosmeticPhase& S)
{
    return !S.Asset.IsNone() && S.Mirror<=1 &&
        FMath::IsFinite(S.ServerTime) && FMath::IsFinite(S.Time) &&
        FMath::IsFinite(S.Rate) && FMath::IsFinite(S.X) && FMath::IsFinite(S.VX) &&
        S.Time>=0 && S.Rate>=.25f && S.Rate<=3.f;
}
bool Enabled()
{
#if UE_BUILD_DEVELOPMENT
    return IsInGameThread() && FParse::Param(FCommandLine::Get(),TEXT("PWGv3GP050PhaseSync"));
#else
    return false;
#endif
}
}

bool PWGv3CosmeticPhase::Read(const APawn& Pawn,FPWGv3CosmeticPhase& Out)
{
    if(!Enabled()||Pawn.GetNetMode()==NM_Standalone||
       Pawn.GetLocalRole()!=ROLE_SimulatedProxy||Pawn.IsLocallyControlled())return false;
    const auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    if(!IsValid(PS)||PS->GetPawn()!=&Pawn)return false;
    const auto& S=PS->CosmeticPhase;
    if(!S.Serial||S.Epoch!=PS->PawnEpoch||!ValidSample(S))return false;
    Out=S;return true;
}

bool PWGv3CosmeticPhase::Publish(APawn& Pawn,FPWGv3CosmeticPhase& Sample)
{
    if(!Enabled()||!Pawn.HasAuthority()||Pawn.GetNetMode()==NM_Standalone||!ValidSample(Sample))return false;
    auto* PS=Pawn.GetPlayerState<APWGv3SandboxPlayerState>();
    if(!IsValid(PS)||!PS->HasAuthority()||PS->GetPawn()!=&Pawn)return false;
    const auto& Previous=PS->CosmeticPhase;
    if(Previous.Serial==MAX_uint32||
       (Previous.Serial&&Sample.ServerTime-Previous.ServerTime<.125f))return false;
    Sample.Serial=Previous.Serial+1;
    Sample.Epoch=PS->PawnEpoch;
    PS->CosmeticPhase=Sample;
    PS->ForceNetUpdate();
    return true;
}
