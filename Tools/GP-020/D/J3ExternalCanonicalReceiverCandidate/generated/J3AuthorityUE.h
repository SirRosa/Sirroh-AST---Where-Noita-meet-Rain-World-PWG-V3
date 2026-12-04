// Server-side owner-channel transfer, fixed single remote player J3 pilot.
// The canonical field and the common NP clock stay in JointRuntime.
#pragma once
#include "J3TransferWindow32.h"
#include "J3CutoverReceipt32.h"
#include "J3FixedProfile32.h"
#include "J3AttachedAgreement32.h"
#include "J3RepairPacking32.h"
#include "WorldField/J3FieldWireA.h"
#include "PWGv3SandboxGameMode.h"
#include "J3NativeRegistryUE.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include <intrin.h>
#include <cstring>
#include <string>
#include <string_view>
// DEC031 fixed Windows x64 pagefile mapping framing, version 1.
// Same text embedded in the native candidate and included by standalone receiver.
// All integers in immutable byte ranges are LE. No native struct padding/ABI.
namespace pwgj3ipc {
inline constexpr size_t HeaderMax=1024, PayloadMax=1048576, CutoverMax=8192, FooterBytes=72;
inline constexpr size_t BodyMax=HeaderMax+PayloadMax+CutoverMax, RecordMax=BodyMax+FooterBytes;
inline constexpr size_t Page=4096, Control=Page, SlotHeader=64;
inline constexpr size_t Stride=((SlotHeader+BodyMax+Page-1)/Page)*Page, Total=Control+2*Stride;
inline constexpr size_t Prepared=512, ProducerState=516, Invalid=520, ProducerPid=524;
inline constexpr size_t MapId=32, Run=64, Nonce=144, Source=224, Build=264;
inline constexpr size_t State=0, Length=4, Tx=8, Serial=12;
inline constexpr long Empty=0, Writing=1, Ready=2, Unbound=0, Bound=1, Released=2;
inline constexpr char Magic[]="PWGJ3SM1";
static_assert(sizeof(long)==4 && sizeof(void*)==8 && BodyMax==1057792 && RecordMax==1057864);
static_assert(Stride==1060864 && Total==2125824 && Total%Page==0);
static_assert(Prepared%4==0 && ProducerState%4==0 && Invalid%4==0 && ProducerPid%4==0 && State%4==0);
inline uint32_t get(const uint8_t* P,size_t O) noexcept {
    uint32_t V=0; for(unsigned I=0;I<4;++I)V|=uint32_t(P[O+I])<<(8*I);return V;
}
inline void put(uint8_t* P,size_t O,uint32_t V) noexcept {
    for(unsigned I=0;I<4;++I)P[O+I]=uint8_t(V>>(8*I));
}
inline volatile long* word(uint8_t* P,size_t O) noexcept {return reinterpret_cast<volatile long*>(P+O);}
inline long read(uint8_t* P,size_t O) noexcept {return _InterlockedCompareExchange(word(P,O),0,0);}
inline long cas(uint8_t* P,size_t O,long Desired,long Expected) noexcept {
    return _InterlockedCompareExchange(word(P,O),Desired,Expected);
}
inline void set(uint8_t* P,size_t O,long V) noexcept {(void)_InterlockedExchange(word(P,O),V);}
inline uint8_t* slot(uint8_t* P,unsigned I) noexcept {return P+Control+size_t(I)*Stride;}
inline bool fixed(const uint8_t* P,size_t O,size_t N,std::string_view S) noexcept {
    if(S.size()>N)return false;
    for(size_t I=0;I<N;++I)if(P[O+I]!=(I<S.size()?uint8_t(S[I]):0))return false;
    return true;
}
inline void fixedPut(uint8_t* P,size_t O,std::string_view S) noexcept {
    std::memcpy(P+O,S.data(),S.size()); // caller validated lengths, zero-initialized entire map
}
inline bool viewValid(uint8_t* P) noexcept {
    SYSTEM_INFO SI{};::GetSystemInfo(&SI);
    MEMORY_BASIC_INFORMATION M{};
    return P && SI.dwPageSize==Page && reinterpret_cast<uintptr_t>(P)%Page==0 &&
        ::VirtualQuery(P,&M,sizeof(M))==sizeof(M) && M.BaseAddress==P && M.AllocationBase==P &&
        M.RegionSize==Total && M.State==MEM_COMMIT && M.Type==MEM_MAPPED && M.Protect==PAGE_READWRITE;
}
inline bool header(uint8_t* P,uint32_t Session,std::string_view ID,std::string_view R,
                   std::string_view N,std::string_view S,std::string_view B) noexcept {
    return read(P,Prepared)==1 && std::memcmp(P,Magic,8)==0 && get(P,8)==1 &&
        get(P,12)==Total && get(P,16)==Stride && get(P,20)==BodyMax &&
        get(P,24)!=0 && get(P,28)==Session &&
        fixed(P,MapId,32,ID)&&fixed(P,Run,80,R)&&fixed(P,Nonce,80,N)&&
        fixed(P,Source,40,S)&&fixed(P,Build,64,B)&&
        std::all_of(P+328,P+Prepared,[](uint8_t V){return V==0;});
}
} // namespace pwgj3ipc
#endif
namespace PWGv3J3UE {
inline FPWGv3J3AttachedOffer MakeAttachedOffer(const FPWGv3J3Admission& A,const d32::terrain::j3::AttachedAgreement& G){
    FPWGv3J3AttachedOffer O;O.Admission=A;O.Protocol=G.protocol;
    uint64* Words[]={&O.D0,&O.D1,&O.D2,&O.D3};
    for(size_t i=0;i<32;++i)*Words[i/8]|=uint64(G.contract[i])<<((i%8)*8);
    return O;
}
// DEC031: synchronous bounded publication only. The receiver process owns
// storage and its own mapping reference. No writer task/thread or UE unload callback.
class FCanonicalExport final {
    bool bEnabled=false;
#if PLATFORM_WINDOWS
    using Kind=pwg::field::a2::j3wire::Kind;
    using Clock=std::chrono::steady_clock;
    using Writer=pwg::field::a2::j3wire::Writer;
    static_assert(FPWGv3J3Part::MaxMessage==pwgj3ipc::PayloadMax);
    static_assert(FPWGv3J3Part::MaxCutover==pwgj3ipc::CutoverMax);
    static_assert(FPWGv3J3Part::MaxPart==16*1024&&FPWGv3J3Part::MaxParts==64);
    struct FGate{bool Attempted=false,Invalid=false;};
    static FGate& Gate(){static FGate G;return G;} // sole game-thread owner
    HANDLE Mapping=nullptr;
    uint8_t* View=nullptr;
    bool bOwns=false;
    unsigned Attempts=0;
    FString Run,Nonce,Source,Build;
    static bool Token(const FString& S,int32 Min,int32 Max,bool Hex=false){
        if(S.Len()<Min||S.Len()>Max)return false;
        for(int32 I=0;I<S.Len();++I){
            const auto C=S[I];
            const bool digit=C>=TEXT('0')&&C<=TEXT('9');
            const bool lower=C>=TEXT('a')&&C<=TEXT('z');
            const bool upper=C>=TEXT('A')&&C<=TEXT('Z');
            if(Hex?!(digit||(C>=TEXT('a')&&C<=TEXT('f'))):!(digit||lower||upper||C==TEXT('_')||C==TEXT('-')))return false;
        }
        return true;
    }
    static void String(Writer& W,const FString& S){
        // Inputs already restricted to bounded ASCII tokens.
        W.u(uint16_t(S.Len()),2);
        for(int32 I=0;I<S.Len();++I)W.u(uint8_t(S[I]),1);
    }
    static bool Argument(const TCHAR* Key,FString& Out){
        return FParse::Value(FCommandLine::Get(),Key,Out)&&!Out.IsEmpty();
    }
    static bool SamePath(FString A,FString B){
        FPaths::NormalizeDirectoryName(A);FPaths::NormalizeDirectoryName(B);
        return A.Equals(B,ESearchCase::CaseSensitive);
    }
    static bool PrivateHostRoot(const FString& Run){
        FString User,Saved,Evidence;
        if(!Argument(TEXT("UserDir="),User)||!Argument(TEXT("PWGv3ExpectedSavedDir="),Saved)||
           !Argument(TEXT("PWGv3Evidence="),Evidence))return false;
        const FString Project=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
        const FString Root=FPaths::Combine(Project,TEXT("Saved/ChatGPT/PWGv3/GP-010"),Run,TEXT("GP-010-B/roles/host/1"));
        const FString PrivateSaved=FPaths::Combine(Root,TEXT("Saved"));
        return !FPaths::IsRelative(User)&&!FPaths::IsRelative(Saved)&&!FPaths::IsRelative(Evidence)&&
            SamePath(User,Root)&&SamePath(Saved,PrivateSaved)&&
            SamePath(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),PrivateSaved)&&
            SamePath(Evidence,FPaths::Combine(Root,TEXT("bridge")));
    }
    static std::string Narrow(const FString& S){
        std::string R;R.reserve(S.Len());
        for(int32 I=0;I<S.Len();++I)R.push_back(char(S[I]));return R;
    }
    void Fail(int64 Tx,const TCHAR* Why) noexcept {
        Gate().Invalid=true;
        if(bOwns&&View)pwgj3ipc::set(View,pwgj3ipc::Invalid,1);
        UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED tx=%lld reason=%s"),Tx,Why);
    }
    void DropView() noexcept {
        // No callback, file I/O, receiver ACK, wait, join or retry. Each
        // reference is released once even on partial initialization failure.
        bool Ok=true;
        if(View){auto* P=View;View=nullptr;Ok=::UnmapViewOfFile(P)!=0;}
        if(Mapping){auto H=Mapping;Mapping=nullptr;const bool Closed=::CloseHandle(H)!=0;Ok=Ok&&Closed;}
        bOwns=false;
        if(!Ok)Fail(0,TEXT("mapping_release"));
    }
#endif
public:
    FCanonicalExport()=default;
    FCanonicalExport(const FCanonicalExport&)=delete;
    FCanonicalExport& operator=(const FCanonicalExport&)=delete;
    ~FCanonicalExport(){Release();}
    bool Enabled()const noexcept{return bEnabled;}
    // Called exactly once, in validated FAuthorityPeer constructor, before
    // first Pump can send admission. Not from transfer observation.
    void Bind() noexcept {
        bEnabled=FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3CanonicalExport"));
        if(!bEnabled)return;
#if PLATFORM_WINDOWS
        if(!IsInGameThread()){UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED reason=setup_thread"));return;}
        auto& G=Gate();
        if(G.Attempted){Fail(0,TEXT("duplicate_setup"));return;}
        G.Attempted=true;
        try{
            FString ID,Role;
            if(!Argument(TEXT("PWGv3J3MapId="),ID)||!Token(ID,32,32,true)||
               !Argument(TEXT("PWGv3Role="),Role)||!Role.Equals(TEXT("host"),ESearchCase::CaseSensitive)||
               !Argument(TEXT("PWGv3Run="),Run)||!Token(Run,1,80)||
               !Argument(TEXT("PWGv3Nonce="),Nonce)||!Token(Nonce,32,32,true)||
               !Argument(TEXT("PWGv3Commit="),Source)||!Token(Source,40,40,true)||
               !Argument(TEXT("PWGv3Build="),Build)||!Token(Build,64,64,true)||
               Source==TEXT("2643baa7c19a470693897587b06e9df663c76054")||
               Build==TEXT("f856536d091da50178f15e524c78e8fe0552d2ed4feb86cb6ac9ad5d0b120dc7")||!PrivateHostRoot(Run)){
                Fail(0,TEXT("provenance"));return;
            }
            const FString Name=FString(TEXT("Local\\PWGv3-J3Export-v1-"))+ID;
            unsigned long Session=0;
            if(!::ProcessIdToSessionId(FPlatformProcess::GetCurrentProcessId(),&Session)||!Session){
                Fail(0,TEXT("session"));return;
            }
            // Existing local section only. No creator, file backing or rights escalation.
            Mapping=::OpenFileMappingW(FILE_MAP_READ|FILE_MAP_WRITE,0,*Name);
            if(!Mapping){Fail(0,TEXT("mapping_missing_or_denied"));return;}
            View=static_cast<uint8_t*>(::MapViewOfFile(Mapping,FILE_MAP_READ|FILE_MAP_WRITE,0,0,pwgj3ipc::Total));
            if(!pwgj3ipc::viewValid(View)||!pwgj3ipc::header(View,uint32_t(Session),Narrow(ID),Narrow(Run),Narrow(Nonce),Narrow(Source),Narrow(Build))||
               pwgj3ipc::read(View,pwgj3ipc::Invalid)!=0||pwgj3ipc::get(View,pwgj3ipc::ProducerPid)!=0||
               pwgj3ipc::read(pwgj3ipc::slot(View,0),pwgj3ipc::State)!=pwgj3ipc::Empty||
               pwgj3ipc::read(pwgj3ipc::slot(View,1),pwgj3ipc::State)!=pwgj3ipc::Empty||
               pwgj3ipc::cas(View,pwgj3ipc::ProducerState,pwgj3ipc::Bound,pwgj3ipc::Unbound)!=pwgj3ipc::Unbound){
                Fail(0,TEXT("mapping_contract"));DropView();return;
            }
            bOwns=true;
            pwgj3ipc::put(View,pwgj3ipc::ProducerPid,FPlatformProcess::GetCurrentProcessId());
            UE_LOG(LogTemp,Display,TEXT("J3_CANONICAL_EXPORT_BOUND id=%s"),*ID);
        }catch(...){Fail(0,TEXT("mapping_setup_exception"));DropView();}
#else
        UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED reason=unsupported_platform"));
#endif
    }
    // Called on legacy Close; destructor covers reset/EndPlay and errors.
    // Synchronous producer owns this view, never transfers it or a reference.
    void Release() noexcept {
#if PLATFORM_WINDOWS
        if(!Mapping&&!View)return;
        if(bOwns&&View){
            if(Attempts!=2||pwgj3ipc::read(pwgj3ipc::slot(View,0),pwgj3ipc::State)!=pwgj3ipc::Ready||
               pwgj3ipc::read(pwgj3ipc::slot(View,1),pwgj3ipc::State)!=pwgj3ipc::Ready)
                Fail(0,TEXT("incomplete_release"));
            pwgj3ipc::set(View,pwgj3ipc::ProducerState,pwgj3ipc::Released);
            // RELEASED is a memory-lifetime notice, not evidence acceptance.
        }
        DropView();
        if(!Gate().Invalid)UE_LOG(LogTemp,Display,TEXT("J3_CANONICAL_EXPORT_RELEASED"));
#endif
    }
#if PLATFORM_WINDOWS
    template<class Receipt> void Observe(const FPWGv3J3Admission& A,const FPWGv3J3Member& M,
        d32::wire::Profile Profile,Kind K,bool Repair,bool InitialPacked,int64 Acked,int64 Tx,int64 Serial,
        uint16 Count,const pwg::j1::ActivationId& Activation,const Receipt& R,
        const std::vector<uint8_t>& Raw,const std::vector<uint8_t>& Payload,const std::vector<uint8_t>& Cutover,
        const pwg::j1::Digest& Digest) noexcept {
        if(!IsInGameThread()){UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED reason=wrong_thread"));return;}
        if(!bEnabled||Gate().Invalid)return;
        const auto Start=Clock::now();
        try{
            if(!bOwns||!View||pwgj3ipc::read(View,pwgj3ipc::Invalid)!=0){
                Fail(Tx,TEXT("not_bound"));return;
            }
            const bool First=Attempts==0&&Tx==1&&Serial==1&&Acked==0&&K==Kind::Snapshot;
            const bool Second=Attempts==1&&Tx==2&&Serial==2&&Acked==1&&K==Kind::Delta;
            if((!First&&!Second)||Profile!=d32::wire::Profile::Legacy||Repair||InitialPacked||
               A.World!=17||A.Epoch!=1||A.Seed!=847||A.Bottom!=2||A.Thickness!=1||A.Half!=6||!A.Valid()||
               Payload.empty()||Payload.size()>FPWGv3J3Part::MaxMessage||
               Cutover.size()<180||Cutover.size()>FPWGv3J3Part::MaxCutover||
               Raw!=Payload||d32::terrain::j3::hasFieldMagic(Payload,d32::terrain::j3::RepairMagic)||
               Count==0||Count>FPWGv3J3Part::MaxParts||Count!=(Payload.size()+FPWGv3J3Part::MaxPart-1)/FPWGv3J3Part::MaxPart||
               Activation.content.nextTx!=uint64_t(Tx)||Activation.content.baseTx!=uint64_t(Acked)||
               R.geometry.transaction!=uint64_t(Tx)||R.geometry.digest!=Activation.content.digest||
               R.geometry.world!=uint64_t(A.World)||R.geometry.fieldEpoch!=uint64_t(A.Epoch)||
               R.seed.epoch!=uint64_t(A.Epoch)||R.seed.ownPlayer!=uint64_t(A.Recipient)||
               M.Player!=A.Recipient){Fail(Tx,TEXT("unexpected_transfer"));return;}
            // Single writer, reserve once before allocating or copying. No reuse.
            auto* S=pwgj3ipc::slot(View,Attempts++);
            if(pwgj3ipc::cas(S,pwgj3ipc::State,pwgj3ipc::Writing,pwgj3ipc::Empty)!=pwgj3ipc::Empty){
                Fail(Tx,TEXT("slot_not_empty"));return;
            }
            Writer W;
            W.bytes.reserve(pwgj3ipc::HeaderMax+Payload.size()+Cutover.size());
            W.u(0x315845334a475750ull,8); // PWGJ3EX1
            W.u(1,2);const size_t HeaderOffset=W.bytes.size();W.u(0,4);
            for(auto V:{uint64_t(A.World),uint64_t(A.Epoch),uint64_t(A.Epoch),uint64_t(A.Recipient),
                        uint64_t(M.Generation),uint64_t(Serial),uint64_t(Tx)})W.u(V,8);
            W.u(Count,2);W.u(uint8_t(K),1);W.u(d32::terrain::j3::npProtocol(Profile),1);
            W.u(Payload.size(),4);W.u(Cutover.size(),4);W.u(Raw.size(),4);
            W.digest(Digest);W.digest(Activation.content.digest);
            pwg::field::a2::j3wire::activation(W,Activation); // actual identity, not a second field encode
            W.u(R.seed.frame,8);W.u(R.seed.epoch,8);W.u(R.seed.ownPlayer,8);W.u(R.seed.geometryRevision,8);
            W.u(uint64_t(R.seed.nativeOrigin),8);W.u(R.geometry.world,8);W.u(R.geometry.fieldEpoch,8);
            W.u(R.geometry.transaction,8);W.digest(R.geometry.digest);
            W.u(uint32_t(A.Seed),4);W.u(uint32_t(A.Bottom),4);W.u(uint32_t(A.Thickness),4);W.u(uint32_t(A.Half),4);
            W.u(FPlatformProcess::GetCurrentProcessId(),4);
            String(W,Run);String(W,Nonce);String(W,TEXT("host"));String(W,Source);String(W,Build);
            String(W,TEXT("2643baa7c19a470693897587b06e9df663c76054"));
            String(W,TEXT("b9ec9bd275b7cdf18ec2a8ea0c0d1494c84299f6"));
            const size_t Header=W.bytes.size();
            if(Header>pwgj3ipc::HeaderMax){Fail(Tx,TEXT("header_bound"));return;}
            for(unsigned I=0;I<4;++I)W.bytes[HeaderOffset+I]=uint8_t(Header>>(8u*I));
            W.bytes.insert(W.bytes.end(),Payload.begin(),Payload.end());
            W.bytes.insert(W.bytes.end(),Cutover.begin(),Cutover.end());
            if(W.bytes.size()!=Header+Payload.size()+Cutover.size()||W.bytes.size()>pwgj3ipc::BodyMax){
                Fail(Tx,TEXT("body_bound"));return;
            }
            std::memcpy(S+pwgj3ipc::SlotHeader,W.bytes.data(),W.bytes.size());
            pwgj3ipc::put(S,pwgj3ipc::Length,uint32_t(W.bytes.size()));
            pwgj3ipc::put(S,pwgj3ipc::Tx,uint32_t(Tx));
            pwgj3ipc::put(S,pwgj3ipc::Serial,uint32_t(Serial));
            // Full Windows interlocked barrier: immutable data/length precede READY.
            pwgj3ipc::set(S,pwgj3ipc::State,pwgj3ipc::Ready);
            UE_LOG(LogTemp,Display,TEXT("J3_CANONICAL_EXPORT_PUBLISHED tx=%lld bytes=%d publish_ms=%.3f"),
                Tx,int32(W.bytes.size()),std::chrono::duration<double,std::milli>(Clock::now()-Start).count());
        }catch(...){Fail(Tx,TEXT("publication_exception"));}
    }
#else
    template<class... Args> void Observe(Args&&...) noexcept {}
#endif
};
class FAuthorityPeer final {
    using Codec=pwg::field::a2::J3FieldCodec;
    using Kind=pwg::field::a2::j3wire::Kind;
    using Clock=std::chrono::steady_clock;
    const FPWGv3J3Admission Admission;
    const d32::wire::Profile Profile;
    const std::optional<FPWGv3J3AttachedOffer> AttachedOffer;
    TWeakObjectPtr<APWGv3SandboxController> Owner;
    const std::optional<FNativeObjects> NativeOwner;
    std::vector<uint8_t> Payload,Cutover;
    pwg::j1::Digest Digest{};
    int64 Serial=0,SentTx=0,AckedTx=0;
    uint16 Count=0;
    d32::terrain::j3::TransferWindow Window;
    bool bReady=false,bAdmissionSent=false,bSnapshot=true,bClosed=false;
    uint8 Retries=0;
    Clock::time_point Deadline{},TransferStart{};
    FCanonicalExport CanonicalExport;
    const FPWGv3J3Member& Member()const{return Admission.Recipient==Admission.First.Player?Admission.First:Admission.Second;}
    bool Owns(APWGv3SandboxController& PC)const{
        const auto* PS=PC.GetPlayerState<APWGv3SandboxPlayerState>();
        auto Actual=ObserveNativePossession(PC);
        return !bClosed&&NativeOwner&&Actual&&*NativeOwner==*Actual&&Owner.Get()==&PC&&PC.HasAuthority()&&!PC.IsLocalController()&&PC.GetNetMode()==NM_ListenServer&&
            PS&&PS->GetPlayerId()==Admission.Recipient&&PS->PawnEpoch==Member().Generation&&!PS->ConnectionId.IsEmpty()&&
            PC.GetPawn()&&PC.GetPawn()==PS->GetPawn()&&PC.GetPawn()->GetController()==&PC;
    }
    void ClearTransfer(){Payload.clear();Cutover.clear();SentTx=0;Count=0;Window.retire();}
public:
    FAuthorityPeer(APWGv3SandboxController& PC,FPWGv3J3Admission A,d32::wire::Profile Selected=d32::wire::Profile::Legacy,std::optional<FPWGv3J3AttachedOffer> Offer={}):
        Admission(std::move(A)),Profile(Selected),AttachedOffer(std::move(Offer)),Owner(&PC),NativeOwner(ObserveNativePossession(PC)){
        if(!Admission.Valid()||!Owns(PC)||
           (Profile==d32::wire::Profile::Attached?(!AttachedOffer||!AttachedOffer->Valid()||!(AttachedOffer->Admission==Admission)):Profile!=d32::wire::Profile::Legacy||bool(AttachedOffer)))throw std::invalid_argument("J3 owner admission");
        CanonicalExport.Bind();
    }
    void Close()noexcept{bClosed=true;bReady=false;ClearTransfer();Owner.Reset();CanonicalExport.Release();}
    bool Matches(APWGv3SandboxController& PC,const FPWGv3J3Admission& A)const{return Owns(PC)&&A==Admission;}
    bool Installed(uint64_t Tx)const noexcept{return bReady&&AckedTx>0&&uint64_t(AckedTx)==Tx&&!SentTx;}
    bool Ready(APWGv3SandboxController& PC,int32 Epoch){
        if(Profile!=d32::wire::Profile::Legacy||!Owns(PC)||!bAdmissionSent||Epoch!=Admission.Epoch)return false;
        bReady=true;return true;
    }
    bool ReadyAttached(APWGv3SandboxController& PC,const FPWGv3J3AttachedOffer& Echo){
        if(Profile!=d32::wire::Profile::Attached||!AttachedOffer||!Owns(PC)||!bAdmissionSent||!(Echo==*AttachedOffer))return false;
        bReady=true;UE_LOG(LogTemp,Display,TEXT("J3H_READY player=%d epoch=%d protocol=5"),Admission.Recipient,Admission.Epoch);return true;
    }
    bool AttachedReady()const noexcept{return Profile==d32::wire::Profile::Attached&&bReady&&!bClosed;}
    bool AckPart(APWGv3SandboxController& PC,int64 S,uint16 I){
        if(!Owns(PC)||S<=0)return false;
        using Ack=d32::terrain::j3::AckProgress;
        const auto result=Window.ack(uint64_t(S),I);
        if(result==Ack::Invalid)return false;
        if(result==Ack::Complete){
            const auto now=Clock::now();
            UE_LOG(LogTemp,Display,TEXT("J3_FIELD_ACK_ALL serial=%lld tx=%lld transfer_ms=%.3f"),Serial,SentTx,std::chrono::duration<double,std::milli>(now-TransferStart).count());
            Payload.clear();Cutover.clear();Deadline=now+std::chrono::seconds(30);
        }
        return true;
    }
    bool AckInstalled(APWGv3SandboxController& PC,int64 S,int64 Tx){
        if(!Owns(PC)||S!=Serial||Tx<=0)return false;
        if(!SentTx)return Tx==AckedTx;
        if(Tx!=SentTx||!Window.complete())return false;
        UE_LOG(LogTemp,Display,TEXT("J3_FIELD_INSTALL_MS serial=%lld tx=%lld elapsed_ms=%.3f"),Serial,SentTx,std::chrono::duration<double,std::milli>(Clock::now()-TransferStart).count());
        AckedTx=Tx;ClearTransfer();Retries=0;bSnapshot=false;
        UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CLIENT_INSTALLED player=%d tx=%lld serial=%lld"),Admission.Recipient,Tx,S);
        return true;
    }
    bool Resync(APWGv3SandboxController& PC,int64 S){
        if(!Owns(PC)||!bReady||!SentTx||S!=Serial||Retries>=2)return false;
        ++Retries;UE_LOG(LogTemp,Display,TEXT("J3_SERVER_RESYNC serial=%lld tx=%lld attempt=%d"),Serial,SentTx,int32(Retries));ClearTransfer();bSnapshot=true;
        return true;
    }
    // Tick on game thread. A bounded four-part credit window, then await
    // exact local installation ACK. Never enqueue the whole snapshot.
    template<class Capture> bool Pump(const pwg::j1::BoundLease& B,Capture&& CaptureCurrent,bool CanPublish=true){
        auto* PC=Owner.Get();
        if(!PC||!Owns(*PC)||!B||!B->source)return false;
        const auto& id=B->id.content;
        if(id.request.world!=uint64_t(Admission.World)||id.request.fieldEpoch!=uint64_t(Admission.Epoch)||
           id.request.domainEpoch!=uint64_t(Admission.Epoch)||id.nextTx>uint64_t(MAX_int64))return false;
        const auto now=Clock::now();
        if(!bAdmissionSent){
            if(AttachedOffer)PC->ClientJ3AttachedAdmission(*AttachedOffer);else PC->ClientJ3Admission(Admission);
            bAdmissionSent=true;
            Deadline=now+std::chrono::seconds(30);return true;
        }
        if(!bReady)return now<Deadline;
        if(!CanPublish)return now<Deadline;
        if(Installed(id.nextTx))return true;
        if(SentTx){
            if(uint64_t(SentTx)!=id.nextTx||now>=Deadline)return false;
            if(Window.complete())return true;
        }else{
            if(Serial==MAX_int64||id.nextTx<=uint64_t(AckedTx))return false;
            const auto kind=!bSnapshot&&AckedTx>0&&uint64_t(AckedTx)==id.baseTx?Kind::Delta:Kind::Snapshot;
            // Pure bounded encode once per field commit; no UObject access.
            // Measured game-thread encode cost remains a runtime pilot item.
            const auto EncodeStart=Clock::now();auto bytes=Codec::encode(B,kind);
            auto receipt=CaptureCurrent(uint64_t(Admission.Recipient));
            if(!receipt||receipt->geometry.transaction!=id.nextTx||receipt->geometry.digest!=id.digest||
               receipt->geometry.world!=id.request.world||receipt->seed.epoch!=id.request.domainEpoch||
               receipt->seed.ownPlayer!=uint64_t(Admission.Recipient))return false;
            auto topology=d32::wire::encode(*receipt,Profile);
            static_assert(FPWGv3J3Part::MaxCutover==d32::terrain::j3::CutoverReceiptMax);
            if(!topology||topology->size()>d32::terrain::j3::CutoverReceiptMax)return false;
            Cutover=std::move(*topology);
            if(!bytes||bytes->empty()||bytes->size()>d32::terrain::j3::FieldMax)return false;
            FString ContentDigest;for(auto Byte:id.digest)ContentDigest+=FString::Printf(TEXT("%02x"),uint32(Byte));
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_CONTENT tx=%llu digest=%s"),(unsigned long long)id.nextTx,*ContentDigest);
            const auto rawSize=bytes->size();
            const bool repair=kind==Kind::Snapshot&&id.nextTx>1;
            const bool attached=Profile==d32::wire::Profile::Attached;
            const bool initialPacked=kind==Kind::Snapshot&&id.nextTx==1&&attached;
            auto packed=d32::terrain::j3::packRepairField(*bytes,
                d32::terrain::j3::fieldPackingAllowed(kind==Kind::Snapshot,id.nextTx,attached));
            if(!packed)return false;
            Payload=std::move(*packed);Digest=d32::terrain::j3::payloadHash(Payload);
            if(repair)UE_LOG(LogTemp,Display,TEXT("J3_REPAIR_PACK tx=%lld raw=%d wire=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()));
            if(initialPacked)UE_LOG(LogTemp,Display,TEXT("J3_INITIAL_FIELD_PACK tx=%lld raw=%d packed=%d envelope=%d"),int64(id.nextTx),int32(rawSize),int32(Payload.size()),int32(d32::terrain::j3::hasFieldMagic(Payload,d32::terrain::j3::RepairMagic)));
            SentTx=int64(id.nextTx);++Serial;
            Count=uint16((Payload.size()+FPWGv3J3Part::MaxPart-1)/FPWGv3J3Part::MaxPart);
            if(!Window.begin(uint64_t(Serial),Count))return false;
            if(CanonicalExport.Enabled()){
                CanonicalExport.Observe(Admission,Member(),Profile,kind,repair,initialPacked,AckedTx,SentTx,Serial,Count,
                    B->id,*receipt,*bytes,Payload,Cutover,Digest);
            }
            TransferStart=Clock::now();Deadline=TransferStart+std::chrono::seconds(10);
            UE_LOG(LogTemp,Display,TEXT("J3_FIELD_ENCODE serial=%lld elapsed_ms=%.3f window=%d"),Serial,std::chrono::duration<double,std::milli>(TransferStart-EncodeStart).count(),int32(d32::terrain::j3::FieldWindow));
            UE_LOG(LogTemp,Display,TEXT("J3_CUTOVER_SENT serial=%lld tx=%lld frame=%llu bytes=%d"),Serial,SentTx,(unsigned long long)receipt->seed.frame,int32(Cutover.size()));
            UE_LOG(LogTemp,Display,TEXT("J3_SERVER_TRANSFER player=%d tx=%lld serial=%lld parts=%d bytes=%d snapshot=%d"),
                Admission.Recipient,SentTx,Serial,int32(Count),int32(Payload.size()),int32(kind==Kind::Snapshot));
        }
        while(auto Index=Window.next()){
            FPWGv3J3Part P;
            P.World=Admission.World;P.Epoch=Admission.Epoch;P.Recipient=Admission.Recipient;P.Generation=Member().Generation;
            P.Serial=Serial;P.Transaction=SentTx;P.Total=int32(Payload.size());P.Index=*Index;P.Count=Count;
            P.Digest.Append(Digest.data(),int32(Digest.size()));
            const size_t offset=size_t(*Index)*FPWGv3J3Part::MaxPart;
            const size_t length=std::min(size_t(FPWGv3J3Part::MaxPart),Payload.size()-offset);
            P.Payload.Append(Payload.data()+offset,int32(length));
            if(*Index==0)P.Cutover.Append(Cutover.data(),int32(Cutover.size()));
            if(!P.HeaderValid(P.Payload.Num())||!P.CutoverValid(P.Cutover.Num()))return false;
            PC->ClientJ3Part(P);
        }
        return true;
    }
};
}
