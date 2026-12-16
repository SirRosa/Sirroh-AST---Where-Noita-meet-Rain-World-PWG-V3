// Fixed J3 sandbox owner-channel messages. Not a second physics protocol.
#pragma once
#include "CoreMinimal.h"
#include "WorldField/J3InitialPacing32.h"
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
// R3 startup agreement on the authenticated owning controller. The
// independently pinned archive receipt is NOT transmitted as an authority
// claim here. Separate actual fixture and fresh physics-domain identities.
USTRUCT()
struct FPWGv3J3R3Offer
{
    GENERATED_BODY()
    UPROPERTY() FPWGv3J3Admission Admission;
    UPROPERTY() FGuid Session;
    UPROPERTY() int32 FixtureEpoch=INDEX_NONE;
    UPROPERTY() int32 FieldEpoch=0;
    UPROPERTY() int32 ArchiveEpoch=0;
    UPROPERTY() int64 ArchiveTick=0;
    UPROPERTY() int64 Transaction=0;
    UPROPERTY() int32 NativeBase=INDEX_NONE;
    UPROPERTY() int64 Serial=1;
    UPROPERTY() uint8 Version=1;
    bool Valid()const{return Version==1&&Admission.Valid()&&Session.IsValid()&&FixtureEpoch>=0&&
        FieldEpoch>0&&ArchiveEpoch>0&&int64(ArchiveEpoch)+1==Admission.Epoch&&
        ArchiveTick>0&&ArchiveTick<MAX_int64-MAX_int32&&Transaction>2&&Transaction<=MAX_int32&&
        NativeBase>=0&&NativeBase<MAX_int32&&Serial==1;}
    bool operator==(const FPWGv3J3R3Offer& O)const{return Admission==O.Admission&&Session==O.Session&&
        FixtureEpoch==O.FixtureEpoch&&FieldEpoch==O.FieldEpoch&&ArchiveEpoch==O.ArchiveEpoch&&
        ArchiveTick==O.ArchiveTick&&Transaction==O.Transaction&&NativeBase==O.NativeBase&&Serial==O.Serial&&Version==O.Version;}
};
// Bounded 32-byte agreement; legacy RPC and part serialization unchanged.
USTRUCT()
struct FPWGv3J3AttachedOffer
{
    GENERATED_BODY()
    UPROPERTY() FPWGv3J3Admission Admission;
    UPROPERTY() uint8 Protocol=5;
    UPROPERTY() uint64 D0=0;
    UPROPERTY() uint64 D1=0;
    UPROPERTY() uint64 D2=0;
    UPROPERTY() uint64 D3=0;
    bool Valid()const{return Admission.Valid()&&Protocol==5&&(D0||D1||D2||D3);}
    bool operator==(const FPWGv3J3AttachedOffer& O)const{return Admission==O.Admission&&Protocol==O.Protocol&&D0==O.D0&&D1==O.D1&&D2==O.D2&&D3==O.D3;}
};
// GP050 J2 READY/Barrier/PartAck control envelope only. No connection or
// principal in payload; the existing owning controller resolves the pin.
// Size is checked before allocation; the portable codec checks kind/scope.
USTRUCT()
struct FPWGv3J3J2Control
{
    GENERATED_BODY()
    UPROPERTY() TArray<uint8> Payload;
    static constexpr uint16 MaxBytes=4096;
    bool Valid()const{return Payload.Num()>0&&Payload.Num()<=MaxBytes;}
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&!Valid())return false;
        uint32 Magic=Ar.IsSaving()?0x434a3250u:0;uint8 Version=Ar.IsSaving()?1:0;Ar<<Magic<<Version;
        uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0;Ar<<N;
        if(Ar.IsError()||Magic!=0x434a3250u||Version!=1||!N||N>MaxBytes){Ar.SetError();return false;}
        if(Ar.IsLoading())Payload.SetNumUninitialized(N);
        Ar.Serialize(Payload.GetData(),N);bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3J2Control>:TStructOpsTypeTraitsBase2<FPWGv3J3J2Control>{enum{WithNetSerializer=true,WithCopy=true};};
// J2-only paced data fragment, distinct from ordinary J3/R3 parts.
// Session and native connection remain independently observed by caller.
// Logical header/digest are checked again by the existing B receiver.
USTRUCT()
struct FPWGv3J3J2Fragment
{
    GENERATED_BODY()
    UPROPERTY() int32 World=0;
    UPROPERTY() int32 DomainEpoch=0;
    UPROPERTY() int32 FieldEpoch=0;
    UPROPERTY() int32 Recipient=0;
    UPROPERTY() int32 PawnGeneration=0;
    UPROPERTY() uint64 TransferGeneration=0;
    UPROPERTY() uint64 TransferSerial=0;
    UPROPERTY() int64 WireSerial=0;
    UPROPERTY() int64 Transaction=0;
    UPROPERTY() int32 Total=0;
    UPROPERTY() uint16 Index=0;
    UPROPERTY() int32 Offset=0;
    UPROPERTY() TArray<uint8> Digest;
    UPROPERTY() TArray<uint8> Payload;
    static constexpr int32 MaxPart=16*1024;
    int32 LogicalTotal()const{
        return Total>0&&int64(Index)*MaxPart<Total?
            pwg::j3pace::LogicalHeader+FMath::Min(MaxPart,Total-int32(Index)*MaxPart):0;
    }
    bool HeaderValid(int32 N)const{
        constexpr auto Profile=pwg::j3transport::Profile::Scaled;
        return World>0&&DomainEpoch>0&&FieldEpoch>0&&Recipient>0&&PawnGeneration>0&&
            TransferGeneration>0&&TransferGeneration<=MAX_int64&&TransferSerial>0&&TransferSerial<=MAX_int64&&
            WireSerial>0&&Transaction>0&&Total>0&&size_t(Total)<=pwg::j3transport::field(Profile)&&
            Index<pwg::j3transport::parts(Profile)&&
            pwg::j3pace::shape(LogicalTotal(),Offset,N,Profile);
    }
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;const bool Save=Ar.IsSaving();
        if(Save&&(!HeaderValid(Payload.Num())||Digest.Num()!=32))return false;
        uint32 Magic=Save?0x4654324au:0;uint8 Version=Save?1:0;Ar<<Magic<<Version;
        if(Ar.IsError()||Magic!=0x4654324au||Version!=1){Ar.SetError();return false;}
        uint32 W=Save?uint32(World):0,D=Save?uint32(DomainEpoch):0,E=Save?uint32(FieldEpoch):0,
            P=Save?uint32(Recipient):0,G=Save?uint32(PawnGeneration):0,T=Save?uint32(Total):0,
            I=Save?uint32(Index):0,O=Save?uint32(Offset):0;
        Ar.SerializeIntPacked(W);Ar.SerializeIntPacked(D);Ar.SerializeIntPacked(E);
        Ar.SerializeIntPacked(P);Ar.SerializeIntPacked(G);Ar.SerializeIntPacked(T);
        Ar.SerializeIntPacked(I);Ar.SerializeIntPacked(O);
        Ar<<TransferGeneration<<TransferSerial<<WireSerial<<Transaction;
        uint16 N=Save?uint16(Payload.Num()):0;Ar<<N;
        if(Ar.IsError()||!W||W>MAX_int32||!D||D>MAX_int32||!E||E>MAX_int32||
           !P||P>MAX_int32||!G||G>MAX_int32||T>MAX_int32||I>MAX_uint16||O>MAX_int32){
            Ar.SetError();return false;
        }
        if(!Save){World=int32(W);DomainEpoch=int32(D);FieldEpoch=int32(E);Recipient=int32(P);
            PawnGeneration=int32(G);Total=int32(T);Index=uint16(I);Offset=int32(O);}
        if(!HeaderValid(N)){Ar.SetError();return false;}
        if(!Save){Digest.SetNumUninitialized(32);Payload.SetNumUninitialized(N);}
        Ar.Serialize(Digest.GetData(),32);Ar.Serialize(Payload.GetData(),N);
        bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3J2Fragment>:TStructOpsTypeTraitsBase2<FPWGv3J3J2Fragment>{enum{WithNetSerializer=true,WithCopy=true};};
// Once-per-action dependency, same authenticated J3 owning channel.
// Explicit bounded serializer; no TArray allocation from an unchecked count.
USTRUCT()
struct FPWGv3J3TraversalDependencyOffer
{
    GENERATED_BODY()
    UPROPERTY() TArray<uint8> Payload;
    static constexpr uint16 MaxBytes=2048;
    bool Valid()const{return Payload.Num()>0&&Payload.Num()<=MaxBytes;}
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&!Valid())return false;
        uint32 Magic=Ar.IsSaving()?0x3144544au:0;uint8 Version=Ar.IsSaving()?1:0;Ar<<Magic<<Version;
        uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0;Ar<<N;
        if(Ar.IsError()||Magic!=0x3144544au||Version!=1||!N||N>MaxBytes){Ar.SetError();return false;}
        if(Ar.IsLoading())Payload.SetNumUninitialized(N);
        Ar.Serialize(Payload.GetData(),N);bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3TraversalDependencyOffer>:TStructOpsTypeTraitsBase2<FPWGv3J3TraversalDependencyOffer>{enum{WithNetSerializer=true,WithCopy=true};};
USTRUCT()
struct FPWGv3J3TraversalDependencyAck
{
    GENERATED_BODY()
    UPROPERTY() uint64 Epoch=0;
    UPROPERTY() uint64 Player=0;
    UPROPERTY() uint64 Generation=0;
    UPROPERTY() uint64 Sequence=0;
    UPROPERTY() uint64 Transaction=0;
    UPROPERTY() uint64 D0=0;
    UPROPERTY() uint64 D1=0;
    UPROPERTY() uint64 D2=0;
    UPROPERTY() uint64 D3=0;
    bool Valid()const{return Epoch&&Player&&Generation&&Sequence&&Transaction&&(D0||D1||D2||D3);}
    bool operator==(const FPWGv3J3TraversalDependencyAck& O)const{
        return Epoch==O.Epoch&&Player==O.Player&&Generation==O.Generation&&Sequence==O.Sequence&&
            Transaction==O.Transaction&&D0==O.D0&&D1==O.D1&&D2==O.D2&&D3==O.D3;
    }
};
// Reset-only control message. The frozen receipt's native origin remains
// immutable; the proposed physical NP boundary is distinct from it.
// This is an agreement to prepare, NOT permission to run either solver.
USTRUCT()
struct FPWGv3J3ResetResumePoint
{
    GENERATED_BODY()
    UPROPERTY() FGuid ResetId;
    UPROPERTY() FPWGv3J3AttachedOffer Offer;
    UPROPERTY() int64 Serial=0;
    UPROPERTY() int64 Transaction=0;
    UPROPERTY() int32 SnapshotOrigin=INDEX_NONE;
    UPROPERTY() int32 FirstCommonFrame=0;
    UPROPERTY() int32 FirstServerFrame=INDEX_NONE;
    UPROPERTY() TArray<uint8> Field;
    UPROPERTY() TArray<uint8> Receipt;
    bool Valid()const{return ResetId.IsValid()&&Offer.Valid()&&Serial==1&&Transaction==1&&
        SnapshotOrigin>=0&&FirstCommonFrame==2&&int64(FirstServerFrame)>int64(SnapshotOrigin)+1&&
        Field.Num()==32&&Receipt.Num()==32;}
    bool operator==(const FPWGv3J3ResetResumePoint& O)const{return ResetId==O.ResetId&&Offer==O.Offer&&
        Serial==O.Serial&&Transaction==O.Transaction&&SnapshotOrigin==O.SnapshotOrigin&&
        FirstCommonFrame==O.FirstCommonFrame&&FirstServerFrame==O.FirstServerFrame&&Field==O.Field&&Receipt==O.Receipt;}
};
USTRUCT()
struct FPWGv3J3Part
{
    GENERATED_BODY()
    UPROPERTY() uint8 FieldProtocol=1;
    UPROPERTY() bool bR3Checkpoint=false;
    pwg::j3transport::Profile TransportProfile()const{return static_cast<pwg::j3transport::Profile>(FieldProtocol);}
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
    // Transfer-local copy of the exact committed authority topology receipt.
    // Only index zero carries it; never interpreted as an NP correction.
    UPROPERTY() TArray<uint8> Cutover;
    static constexpr int32 MaxPart=16*1024,MaxMessage=1024*1024,MaxParts=64,MaxCutover=8192;
    // Incompatible header extension: reject old builds before allocation.
    static constexpr uint32 PartMagic=0x33574350u;
    static constexpr uint8 PartVersion=3, InitialFragmentVersion=6, ScaledPartVersion=7, ScaledFragmentVersion=8,
        R3PartVersion=9,R3FragmentVersion=10;
    // v6 compacts repeated bounded identity/length fields of initial TX1 only. No new field/NP schema.
    UPROPERTY() int32 FragmentTotal=0;
    UPROPERTY() int32 FragmentOffset=0;
    bool IsInitialFragment()const{return FragmentTotal!=0;}
    bool CutoverValid(int32 N)const{return bR3Checkpoint?N==0:Index==0?(N>=180&&N<=int32(pwg::j3transport::cutover(TransportProfile()))):N==0;}
    bool HeaderValid(int32 N)const{
        return pwg::j3transport::valid(TransportProfile())&&(!bR3Checkpoint||(FieldProtocol==2&&Serial==1&&Transaction>2))&&
            World>0&&Epoch>0&&Recipient>0&&Generation>0&&Serial>0&&Transaction>0&&
            Total>0&&Total<=int32(pwg::j3transport::field(TransportProfile()))&&Count>0&&Count<=pwg::j3transport::parts(TransportProfile())&&Index<Count&&
            Count==(Total+MaxPart-1)/MaxPart&&N==FMath::Min(MaxPart,Total-int32(Index)*MaxPart);
    }
    bool FragmentValid(int32 N)const{
        using namespace pwg::j3pace;
        if((FieldProtocol==1?(Serial!=1||Transaction!=1):(Serial<=0||Transaction<=0))||Total<=0||Total>int32(pwg::j3transport::field(TransportProfile()))||Index>=Count||
           !shape(FragmentTotal,FragmentOffset,N,TransportProfile()))return false;
        const int32 Logical=FMath::Min(MaxPart,Total-int32(Index)*MaxPart);
        if(Logical<=0||!HeaderValid(Logical))return false;
        const int32 K=FragmentTotal-LogicalHeader-Logical;
        return CutoverValid(K);
    }
    pwg::j3pace::Key FragmentKey()const{
        pwg::j3pace::Key K;K.world=World;K.epoch=Epoch;K.recipient=Recipient;K.generation=Generation;
        K.profile=TransportProfile();K.serial=Serial;K.tx=Transaction;K.total=Total;K.index=Index;K.count=Count;
        if(Digest.Num()==32)std::copy_n(Digest.GetData(),32,K.digest.begin());return K;
    }
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&(Digest.Num()!=32||(IsInitialFragment()?
            (!FragmentValid(Payload.Num())||!Cutover.IsEmpty()):
            (FragmentOffset!=0||!HeaderValid(Payload.Num())||!CutoverValid(Cutover.Num())))))return false;
        uint32 Magic=Ar.IsSaving()?PartMagic:0;uint8 Version=Ar.IsSaving()?(bR3Checkpoint?(IsInitialFragment()?R3FragmentVersion:R3PartVersion):
            FieldProtocol==2?(IsInitialFragment()?ScaledFragmentVersion:ScaledPartVersion):(IsInitialFragment()?InitialFragmentVersion:PartVersion)):0;
        Ar<<Magic<<Version;
        if(Ar.IsError()||Magic!=PartMagic||(Version!=PartVersion&&Version!=InitialFragmentVersion&&Version!=ScaledPartVersion&&Version!=ScaledFragmentVersion&&Version!=R3PartVersion&&Version!=R3FragmentVersion)){Ar.SetError();return false;}
        if(Ar.IsLoading()){
            bR3Checkpoint=Version==R3PartVersion||Version==R3FragmentVersion;
            FieldProtocol=(bR3Checkpoint||Version==ScaledPartVersion||Version==ScaledFragmentVersion)?2:1;
        }
        if(Version==InitialFragmentVersion||Version==ScaledFragmentVersion||Version==R3FragmentVersion){
            // Serial and transaction are exactly 1 by the initial-only
            // profile, Count is derived from Total. Retain every identity
            // and the full digest on each fragment; bound before allocation.
            const bool Save=Ar.IsSaving();
            uint32 W=Save?uint32(World):0,E=Save?uint32(Epoch):0,R=Save?uint32(Recipient):0,
                G=Save?uint32(Generation):0,T=Save?uint32(Total):0,I=Save?uint32(Index):0,
                L=Save?uint32(FragmentTotal):0,O=Save?uint32(FragmentOffset):0;
            Ar.SerializeIntPacked(W);Ar.SerializeIntPacked(E);Ar.SerializeIntPacked(R);Ar.SerializeIntPacked(G);
            Ar.SerializeIntPacked(T);Ar.SerializeIntPacked(I);Ar.SerializeIntPacked(L);Ar.SerializeIntPacked(O);
            if(FieldProtocol==2){Ar<<Serial<<Transaction;}
            uint16 N=Save?uint16(Payload.Num()):0;Ar<<N;
            if(Ar.IsError()||!W||W>MAX_int32||!E||E>MAX_int32||!R||R>MAX_int32||
               !G||G>MAX_int32||!T||T>pwg::j3transport::field(TransportProfile())||I>=pwg::j3transport::parts(TransportProfile())||
               L>uint32(pwg::j3transport::logical(TransportProfile()))||O>=L){Ar.SetError();return false;}
            if(!Save){
                World=int32(W);Epoch=int32(E);Recipient=int32(R);Generation=int32(G);
                Total=int32(T);Index=uint16(I);Count=uint16((Total+MaxPart-1)/MaxPart);
                FragmentTotal=int32(L);FragmentOffset=int32(O);if(FieldProtocol==1){Serial=1;Transaction=1;}
            }
            if(!FragmentValid(N)){Ar.SetError();return false;}
            if(!Save){Digest.SetNumUninitialized(32);Payload.SetNumUninitialized(N);Cutover.Reset();}
            Ar.Serialize(Digest.GetData(),32);Ar.Serialize(Payload.GetData(),N);
            bOutSuccess=!Ar.IsError();return bOutSuccess;
        }
        Ar<<World<<Epoch<<Recipient<<Generation<<Serial<<Transaction<<Total<<Index<<Count;
        if(Ar.IsLoading()){FragmentTotal=0;FragmentOffset=0;}
        uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0,K=Ar.IsSaving()?uint16(Cutover.Num()):0;Ar<<N<<K;
        if(Ar.IsError()||!HeaderValid(N)||!CutoverValid(K)){Ar.SetError();return false;}
        if(Ar.IsLoading()){Digest.SetNumUninitialized(32);Payload.SetNumUninitialized(N);Cutover.SetNumUninitialized(K);}
        Ar.Serialize(Digest.GetData(),32);Ar.Serialize(Payload.GetData(),N);if(K)Ar.Serialize(Cutover.GetData(),K);
        bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3Part>:TStructOpsTypeTraitsBase2<FPWGv3J3Part>{enum{WithNetSerializer=true,WithCopy=true};};

// Field-only PREPARED phase. No Cutover member, no NP5 or install ACK.
// Distinct serializer, never accepted by the ordinary J3 part receiver.
USTRUCT()
struct FPWGv3J3PreparedPart
{
    GENERATED_BODY()
    UPROPERTY() int32 World=0;
    UPROPERTY() int32 FieldEpoch=0;
    UPROPERTY() int32 DomainEpoch=0;
    UPROPERTY() int32 Recipient=0;
    UPROPERTY() int32 Generation=0;
    UPROPERTY() int64 Capsule=0;
    UPROPERTY() int64 Revision=0;
    UPROPERTY() int64 Serial=0;
    UPROPERTY() int64 Transaction=0;
    UPROPERTY() int32 Total=0;
    UPROPERTY() uint16 Index=0;
    UPROPERTY() uint16 Count=0;
    UPROPERTY() TArray<uint8> Digest;
    UPROPERTY() TArray<uint8> Payload;
    static constexpr uint32 Magic=0x31525050u;
    static constexpr uint8 Version=1;
    bool HeaderValid(int32 N)const{
        return World>0&&FieldEpoch>0&&DomainEpoch>0&&Recipient>0&&Generation>0&&
            Capsule>0&&Capsule<=MAX_int32&&Revision>0&&Revision<=MAX_int32&&Serial>0&&Transaction==1&&
            Total>0&&Total<=FPWGv3J3Part::MaxMessage&&Count>0&&Count<=FPWGv3J3Part::MaxParts&&Index<Count&&
            Count==(Total+FPWGv3J3Part::MaxPart-1)/FPWGv3J3Part::MaxPart&&
            N==FMath::Min(FPWGv3J3Part::MaxPart,Total-int32(Index)*FPWGv3J3Part::MaxPart);
    }
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&(!HeaderValid(Payload.Num())||Digest.Num()!=32))return false;
        uint32 M=Ar.IsSaving()?Magic:0;uint8 V=Ar.IsSaving()?Version:0;Ar<<M<<V;
        if(Ar.IsError()||M!=Magic||V!=Version){Ar.SetError();return false;}
        Ar<<World<<FieldEpoch<<DomainEpoch<<Recipient<<Generation<<Capsule<<Revision<<Serial<<Transaction<<Total<<Index<<Count;
        uint16 N=Ar.IsSaving()?uint16(Payload.Num()):0;Ar<<N;
        if(Ar.IsError()||!HeaderValid(N)){Ar.SetError();return false;}
        if(Ar.IsLoading()){Digest.SetNumUninitialized(32);Payload.SetNumUninitialized(N);}
        Ar.Serialize(Digest.GetData(),32);Ar.Serialize(Payload.GetData(),N);
        bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3PreparedPart>:TStructOpsTypeTraitsBase2<FPWGv3J3PreparedPart>{enum{WithNetSerializer=true,WithCopy=true};};

// Distinct bounded owner RPC: original immutable assembly + field pin,
// never a topology receipt. Expiry is server world time, not a new budget.
USTRUCT()
struct FPWGv3J3PreparedContractOffer
{
    GENERATED_BODY()
    UPROPERTY() double ExpiresAt=0;
    UPROPERTY() TArray<uint8> Contract;
    static constexpr uint16 MaxContract=2048;
    bool Valid()const{return FMath::IsFinite(ExpiresAt)&&ExpiresAt>0&&Contract.Num()>0&&Contract.Num()<=MaxContract;}
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&!Valid())return false;
        uint32 Magic=Ar.IsSaving()?0x3150434au:0;uint8 Version=Ar.IsSaving()?1:0;
        Ar<<Magic<<Version<<ExpiresAt;
        uint16 N=Ar.IsSaving()?uint16(Contract.Num()):0;Ar<<N;
        if(Ar.IsError()||Magic!=0x3150434au||Version!=1||!FMath::IsFinite(ExpiresAt)||ExpiresAt<=0||!N||N>MaxContract){
            Ar.SetError();return false;
        }
        if(Ar.IsLoading())Contract.SetNumUninitialized(N);
        Ar.Serialize(Contract.GetData(),N);bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3PreparedContractOffer>:TStructOpsTypeTraitsBase2<FPWGv3J3PreparedContractOffer>{enum{WithNetSerializer=true,WithCopy=true};};

// One immutable full paired receipt for a PREPARED reservation. No field
// transfer repetition, no new seed encoding, no ordinary Cutover relaxation.
USTRUCT()
struct FPWGv3J3PreparedPairOffer
{
    GENERATED_BODY()
    UPROPERTY() int64 Serial=0;
    UPROPERTY() int32 Frame=0;
    UPROPERTY() TArray<uint8> Receipt;
    bool Valid()const{return Serial>0&&Frame>0&&Receipt.Num()>=180&&Receipt.Num()<=8192;}
    bool NetSerialize(FArchive& Ar,UPackageMap*,bool& bOutSuccess){
        bOutSuccess=false;
        if(Ar.IsSaving()&&!Valid())return false;
        uint32 Magic=Ar.IsSaving()?0x3150504au:0;uint8 Version=Ar.IsSaving()?1:0;
        Ar<<Magic<<Version<<Serial<<Frame;
        uint16 N=Ar.IsSaving()?uint16(Receipt.Num()):0;Ar<<N;
        if(Ar.IsError()||Magic!=0x3150504au||Version!=1||Serial<=0||Frame<=0||N<180||N>8192){
            Ar.SetError();return false;
        }
        if(Ar.IsLoading())Receipt.SetNumUninitialized(N);
        Ar.Serialize(Receipt.GetData(),N);bOutSuccess=!Ar.IsError();return bOutSuccess;
    }
};
template<> struct TStructOpsTypeTraits<FPWGv3J3PreparedPairOffer>:TStructOpsTypeTraitsBase2<FPWGv3J3PreparedPairOffer>{enum{WithNetSerializer=true,WithCopy=true};};

// Fixed-size echo of the exact full packet bytes, not a proof of peer
// identity, authorization, movement or cryptographic client attestation.
USTRUCT()
struct FPWGv3J3PreparedPairTag
{
    GENERATED_BODY()
    UPROPERTY() int64 Serial=0;
    UPROPERTY() int32 Frame=0;
    UPROPERTY() FGuid DigestA;
    UPROPERTY() FGuid DigestB;
    bool Valid()const{return Serial>0&&Frame>0;}
    bool operator==(const FPWGv3J3PreparedPairTag& Other)const{
        return Serial==Other.Serial&&Frame==Other.Frame&&DigestA==Other.DigestA&&DigestB==Other.DigestB;
    }
};

// Distinct final cooperative NP alignment report. Authority is an exact
// echo of the server's observed live NP bytes; Output identifies the actual
// client's neutral committed prediction, not a second authority receipt.
USTRUCT()
struct FPWGv3J3PreparedAlignedReceipt
{
    GENERATED_BODY()
    UPROPERTY() FPWGv3J3PreparedPairTag Offer;
    UPROPERTY() FPWGv3J3PreparedPairTag Authority;
    UPROPERTY() FPWGv3J3PreparedPairTag Output;
    UPROPERTY() int32 Epoch=0;
    UPROPERTY() int32 Generation=0;
    UPROPERTY() int32 Revision=0;
    UPROPERTY() int32 NativeOrigin=0;
    UPROPERTY() int64 Capsule=0;
    UPROPERTY() int64 Transaction=0;
    bool Valid()const{
        return Offer.Valid()&&Authority.Valid()&&Output.Valid()&&Offer.Serial==Authority.Serial&&
            Offer.Serial==Output.Serial&&Authority.Frame>=Offer.Frame&&Authority.Frame<MAX_int32&&
            Output.Frame==Authority.Frame+1&&Epoch>0&&Generation>0&&Revision>0&&NativeOrigin>=0&&
            Capsule>0&&Capsule<=MAX_int32&&Transaction>0;
    }
    bool operator==(const FPWGv3J3PreparedAlignedReceipt& X)const{
        return Offer==X.Offer&&Authority==X.Authority&&Output==X.Output&&Epoch==X.Epoch&&
            Generation==X.Generation&&Revision==X.Revision&&NativeOrigin==X.NativeOrigin&&
            Capsule==X.Capsule&&Transaction==X.Transaction;
    }
};
