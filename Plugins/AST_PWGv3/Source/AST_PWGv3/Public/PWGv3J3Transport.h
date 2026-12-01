// Fixed J3 sandbox owner-channel messages. Not a second physics protocol.
#pragma once
#include "CoreMinimal.h"
#include "PWGv3J3Transport.generated.h"

USTRUCT()
struct FPWGv3J3Member
{
    GENERATED_BODY()
    UPROPERTY() int32 Player=0;
    UPROPERTY() int32 Generation=0;
    UPROPERTY() int64 Capsule=0;
    UPROPERTY() float Radius=0;
    UPROPERTY() float Half=0;
    UPROPERTY() float Mass=0;
    bool Valid()const{return Player>0&&Generation>0&&Capsule>0&&
        FMath::IsFinite(Radius)&&FMath::IsFinite(Half)&&FMath::IsFinite(Mass)&&
        Radius>=1&&Half>=Radius&&Half<=1000&&Mass>0&&Mass<=500;}
    bool operator==(const FPWGv3J3Member& O)const{return Player==O.Player&&Generation==O.Generation&&Capsule==O.Capsule&&Radius==O.Radius&&Half==O.Half&&Mass==O.Mass;}
};
USTRUCT()
struct FPWGv3J3Admission
{
    GENERATED_BODY()
    UPROPERTY() int32 World=0;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() int32 Recipient=0;
    UPROPERTY() int32 Seed=0;
    UPROPERTY() int32 Bottom=0;
    UPROPERTY() int32 Thickness=0;
    UPROPERTY() int32 Half=0;
    UPROPERTY() FPWGv3J3Member First;
    UPROPERTY() FPWGv3J3Member Second;
    bool Valid()const{return World>0&&Epoch>0&&First.Valid()&&Second.Valid()&&
        First.Player<Second.Player&&First.Capsule!=Second.Capsule&&
        (Recipient==First.Player||Recipient==Second.Player)&&
        Bottom>0&&Bottom<128&&Thickness>0&&Thickness<128&&Bottom+Thickness<128&&Half>=6&&Half<=122&&Half*2*Thickness<=512;}
    bool operator==(const FPWGv3J3Admission& O)const{return World==O.World&&Epoch==O.Epoch&&Recipient==O.Recipient&&Seed==O.Seed&&Bottom==O.Bottom&&Thickness==O.Thickness&&Half==O.Half&&First==O.First&&Second==O.Second;}
};
USTRUCT()
struct FPWGv3J3Part
{
    GENERATED_BODY()
    UPROPERTY() int32 World=0;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() int32 Recipient=0;
    UPROPERTY() int32 Generation=0;
    UPROPERTY() int64 Serial=0;
    UPROPERTY() int64 Transaction=0;
    UPROPERTY() int32 Total=0;
    UPROPERTY() uint16 Index=0;
    UPROPERTY() uint16 Count=0;
    UPROPERTY() TArray<uint8> Digest;
    UPROPERTY() TArray<uint8> Payload;
    static constexpr int32 MaxPart=16*1024,MaxMessage=1024*1024,MaxParts=64;
    bool HeaderValid(int32 N)const{
        return World>0&&Epoch>0&&Recipient>0&&Generation>0&&Serial>0&&Transaction>0&&
            Total>0&&Total<=MaxMessage&&Count>0&&Count<=MaxParts&&Index<Count&&
            Count==(Total+MaxPart-1)/MaxPart&&N==FMath::Min(MaxPart,Total-int32(Index)*MaxPart);
    }
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&(!HeaderValid(Payload.Num())||Digest.Num()!=32))return false;
        Ar<<World<<Epoch<<Recipient<<Generation<<Serial<<Transaction<<Total<<Index<<Count;
        uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0;Ar<<N;
        if(Ar.IsError()||!HeaderValid(N)){Ar.SetError();return false;}
        if(Ar.IsLoading()){Digest.SetNumUninitialized(32);Payload.SetNumUninitialized(N);}
        Ar.Serialize(Digest.GetData(),32);Ar.Serialize(Payload.GetData(),N);
        bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3Part>:TStructOpsTypeTraitsBase2<FPWGv3J3Part>{enum{WithNetSerializer=true,WithCopy=true};};
