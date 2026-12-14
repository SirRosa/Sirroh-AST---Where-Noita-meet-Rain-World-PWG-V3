#pragma once
#include "CoreMinimal.h"
#include "PWGv3CosmeticPhase.generated.h"
class APawn;

// Cosmetic data only, deliberately independent of the protected J3 transport.
USTRUCT()
struct FPWGv3CosmeticPhase
{
    GENERATED_BODY()
    UPROPERTY() uint32 Serial=0;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() FName Asset=NAME_None;
    UPROPERTY() float ServerTime=0;
    UPROPERTY() float Time=0;
    UPROPERTY() float Rate=0;
    UPROPERTY() float X=0;
    UPROPERTY() float VX=0;
    UPROPERTY() uint8 Mirror=0;
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess)
    {
        Ar<<Serial<<Epoch<<Asset<<ServerTime<<Time<<Rate<<X<<VX<<Mirror;
        bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3CosmeticPhase>:TStructOpsTypeTraitsBase2<FPWGv3CosmeticPhase>{enum{WithNetSerializer=true,WithCopy=true};};

namespace PWGv3CosmeticPhase
{
    // Game-thread, owner-bound snapshot. Reject missing or stale pawn epoch.
    AST_PWGV3_API bool Read(const APawn& Pawn,FPWGv3CosmeticPhase& Out);
    // Server-only, game-thread, explicitly opted-in. No client RPC.
    AST_PWGV3_API bool Publish(APawn& Pawn,FPWGv3CosmeticPhase& Sample);
}
