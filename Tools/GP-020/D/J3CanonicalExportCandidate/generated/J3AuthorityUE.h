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
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#endif
namespace PWGv3J3UE {
inline FPWGv3J3AttachedOffer MakeAttachedOffer(const FPWGv3J3Admission& A,const d32::terrain::j3::AttachedAgreement& G){
    FPWGv3J3AttachedOffer O;O.Admission=A;O.Protocol=G.protocol;
    uint64* Words[]={&O.D0,&O.D1,&O.D2,&O.D3};
    for(size_t i=0;i<32;++i)*Words[i/8]|=uint64(G.contract[i])<<((i%8)*8);
    return O;
}
// DEC-028/029: authority-only, test-only canonical witness. No gameplay state
// is owned here. A missing/failed export is evidence failure, not a transfer veto.
class FCanonicalExport final {
#if PLATFORM_WINDOWS
    using Kind=pwg::field::a2::j3wire::Kind;
    using Clock=std::chrono::steady_clock;
    using Writer=pwg::field::a2::j3wire::Writer;
    static constexpr size_t HeaderMax=1024, FooterBytes=72;
    static constexpr size_t RecordMax=HeaderMax+FPWGv3J3Part::MaxMessage+FPWGv3J3Part::MaxCutover+FooterBytes;
    static_assert(FPWGv3J3Part::MaxMessage==d32::terrain::j3::FieldMax);
    static_assert(FPWGv3J3Part::MaxCutover==d32::terrain::j3::CutoverReceiptMax);
    struct FGate { bool Claimed=false, Invalid=false; };
    static FGate& Gate(){static FGate G;return G;} // game thread only
    struct FRecord {
        std::wstring Directory;
        std::vector<uint8_t> Bytes; // header + exact wire Payload + Cutover
        size_t Header=0, Field=0, Topology=0;
        int64 Tx=0;
        pwg::j1::Digest TransferDigest{};
    };
    unsigned Attempts=0;
    std::shared_ptr<std::atomic_bool> WriterFailed;
    // Own the work, never detach or capture the authority peer/UObject.
    // Destroy workers first: join only diagnostic teardown, not Pump.
    std::array<std::jthread,2> Workers{};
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
    static bool Same(FString A,FString B){
        FPaths::NormalizeDirectoryName(A);FPaths::NormalizeDirectoryName(B);
        return A.Equals(B,ESearchCase::CaseSensitive);
    }
    static bool Directory(const FString& Run,FString& Out){
        FString User,Saved,Requested,Role,Evidence;
        if(!Argument(TEXT("UserDir="),User)||!Argument(TEXT("PWGv3ExpectedSavedDir="),Saved)||
           !Argument(TEXT("PWGv3J3ExportDir="),Requested)||!Argument(TEXT("PWGv3Role="),Role)||
           !Argument(TEXT("PWGv3Evidence="),Evidence)||!Role.Equals(TEXT("host"),ESearchCase::CaseSensitive))return false;
        // Exact fresh supervisor-owned private host namespace, never normal
        // ProjectSavedDir or an arbitrary path supplied via command line.
        const FString Project=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
        const FString Root=FPaths::Combine(Project,TEXT("Saved/ChatGPT/PWGv3/GP-010"),Run,TEXT("GP-010-B/roles/host/1"));
        const FString PrivateSaved=FPaths::Combine(Root,TEXT("Saved"));
        Out=FPaths::Combine(PrivateSaved,TEXT("ChatGPT/J3CanonicalExport"));
        FPaths::NormalizeDirectoryName(Out);
        return !FPaths::IsRelative(User)&&!FPaths::IsRelative(Saved)&&!FPaths::IsRelative(Requested)&&
            !FPaths::IsRelative(Evidence)&&Same(User,Root)&&Same(Saved,PrivateSaved)&&
            Same(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),PrivateSaved)&&
            Same(Evidence,FPaths::Combine(Root,TEXT("bridge")))&&Same(Requested,Out)&&
            Out.Len()<=220; // diagnostic path only; no build/transport limit change
    }
    static bool PrivateDirectory(const std::filesystem::path& D){
        if(!D.is_absolute()||D.root_name().native().size()!=2||
           D.root_name().native()[1]!=L':'||D!=D.lexically_normal())return false;
        // Refuse existing junction/symlink/reparse ancestors and remote drives.
        // Supervisor must own this already-created directory exclusively, with
        // no concurrent path replacement; this is not a security sandbox.
        if(::GetDriveTypeW(D.root_path().c_str())!=DRIVE_FIXED)return false;
        for(auto P=D;;P=P.parent_path()){
            const auto A=::GetFileAttributesW(P.c_str());
            if(A==INVALID_FILE_ATTRIBUTES||!(A&FILE_ATTRIBUTE_DIRECTORY)||(A&FILE_ATTRIBUTE_REPARSE_POINT))return false;
            if(P==P.root_path())break;
            if(P.parent_path()==P||P.parent_path().empty())return false;
        }
        std::error_code EC;
        const auto Actual=std::filesystem::canonical(D,EC);
        return !EC&&Actual==D;
    }
    static bool WriteRecord(const FRecord& R) noexcept {
        try{
            if(IsInGameThread()||!R.Header||R.Header>HeaderMax||
               !R.Field||R.Field>FPWGv3J3Part::MaxMessage||
               !R.Topology||R.Topology>FPWGv3J3Part::MaxCutover||
               R.Bytes.size()!=R.Header+R.Field+R.Topology||R.Bytes.size()+FooterBytes>RecordMax||
               (R.Tx!=1&&R.Tx!=2))return false;
            const auto All=std::span<const uint8_t>(R.Bytes);
            const auto Field=All.subspan(R.Header,R.Field), Topology=All.subspan(R.Header+R.Field,R.Topology);
            if(d32::terrain::j3::payloadHash(Field)!=R.TransferDigest)return false;
            const auto CutoverHash=d32::terrain::j3::payloadHash(Topology);
            const auto RecordHash=d32::terrain::j3::payloadHash(All);
            std::array<uint8_t,FooterBytes> Footer{};
            std::copy(CutoverHash.begin(),CutoverHash.end(),Footer.begin());
            std::copy(RecordHash.begin(),RecordHash.end(),Footer.begin()+32);
            constexpr uint8_t End[8]={'P','W','G','J','3','E','N','D'};
            std::copy(End,End+8,Footer.begin()+64);
            auto D=std::filesystem::path(R.Directory).make_preferred();
            if(!PrivateDirectory(D))return false;
            const auto File=D/(R.Tx==1?L"TX1.pwg":L"TX2.pwg");
            // Exclusive CREATE_NEW: existing/partial files are never replaced,
            // renamed or removed. No directory creation and no GT file I/O.
            const auto H=::CreateFileW(File.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                                     FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
            if(H==INVALID_HANDLE_VALUE)return false;
            unsigned long N=0;
            const auto Size=static_cast<unsigned long>(R.Bytes.size());
            bool Ok=::WriteFile(H,R.Bytes.data(),Size,&N,nullptr)!=0&&N==Size;
            if(Ok){N=0;Ok=::WriteFile(H,Footer.data(),static_cast<unsigned long>(Footer.size()),&N,nullptr)!=0&&N==Footer.size();}
            if(Ok)Ok=::FlushFileBuffers(H)!=0;
            const bool Closed=::CloseHandle(H)!=0;
            return Ok&&Closed;
        }catch(...){return false;}
    }
    static void Fail(FGate& G,int64 Tx,const TCHAR* Why) noexcept {
        if(G.Invalid)return;
        G.Invalid=true;
        UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED tx=%lld reason=%s"),Tx,Why);
    }
public:
    template<class Receipt> void Observe(const FPWGv3J3Admission& A,const FPWGv3J3Member& M,
        d32::wire::Profile Profile,Kind K,bool Repair,bool InitialPacked,int64 Acked,int64 Tx,int64 Serial,
        uint16 Count,const pwg::j1::ActivationId& Activation,const Receipt& R,
        const std::vector<uint8_t>& Raw,const std::vector<uint8_t>& Payload,const std::vector<uint8_t>& Cutover,
        const pwg::j1::Digest& Digest) noexcept {
        if(!IsInGameThread()){
            UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED tx=%lld reason=wrong_thread"),Tx);
            return;
        }
        auto& G=Gate();
        if(G.Invalid)return;
        const auto Start=Clock::now();
        try{
            if(WriterFailed&&WriterFailed->load(std::memory_order_acquire)){Fail(G,Tx,TEXT("prior_writer_failed"));return;}
            // One process, one peer instance, exactly TX1 then ordinary TX2.
            // Any retry, repair, packed/attached transfer or third transaction
            // invalidates the diagnostic, never the existing transfer.
            const bool First=Attempts==0&&Tx==1&&Serial==1&&Acked==0&&K==Kind::Snapshot&&!G.Claimed;
            const bool Second=Attempts==1&&Tx==2&&Serial==2&&Acked==1&&K==Kind::Delta&&G.Claimed;
            if((!First&&!Second)||Profile!=d32::wire::Profile::Legacy||Repair||InitialPacked||
               A.Bottom!=2||A.Thickness!=1||A.Half!=6||!A.Valid()||
               Payload.empty()||Payload.size()>FPWGv3J3Part::MaxMessage||
               Cutover.size()<180||Cutover.size()>FPWGv3J3Part::MaxCutover||
               Raw!=Payload||d32::terrain::j3::hasFieldMagic(Payload,d32::terrain::j3::RepairMagic)||
               Count==0||Count>FPWGv3J3Part::MaxParts||Count!=(Payload.size()+FPWGv3J3Part::MaxPart-1)/FPWGv3J3Part::MaxPart||
               Activation.content.nextTx!=uint64_t(Tx)||Activation.content.baseTx!=uint64_t(Acked)||
               R.geometry.transaction!=uint64_t(Tx)||R.geometry.digest!=Activation.content.digest||
               R.geometry.world!=uint64_t(A.World)||R.geometry.fieldEpoch!=uint64_t(A.Epoch)||
               R.seed.epoch!=uint64_t(A.Epoch)||R.seed.ownPlayer!=uint64_t(A.Recipient)||
               M.Player!=A.Recipient){Fail(G,Tx,TEXT("unexpected_transfer"));return;}
            FString Run,Nonce,Source,Build,Dir;
            if(!Argument(TEXT("PWGv3Run="),Run)||!Token(Run,1,80)||
               !Argument(TEXT("PWGv3Nonce="),Nonce)||!Token(Nonce,1,80)||
               !Argument(TEXT("PWGv3Commit="),Source)||!Token(Source,40,40,true)||
               !Argument(TEXT("PWGv3Build="),Build)||!Token(Build,64,64,true)||
               Source.Equals(TEXT("2643baa7c19a470693897587b06e9df663c76054"),ESearchCase::CaseSensitive)||
               Build.Equals(TEXT("f856536d091da50178f15e524c78e8fe0552d2ed4feb86cb6ac9ad5d0b120dc7"),ESearchCase::CaseSensitive)||
               !Directory(Run,Dir)){Fail(G,Tx,TEXT("private_provenance"));return;}
            // Claim before allocation/thread creation; failures cannot be retried.
            G.Claimed=true;const unsigned Slot=Attempts++;
            if(First)WriterFailed=std::make_shared<std::atomic_bool>(false);
            if(!WriterFailed||Slot>=Workers.size()){Fail(G,Tx,TEXT("writer_slot"));return;}
            Writer W;
            W.bytes.reserve(HeaderMax+Payload.size()+Cutover.size());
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
            if(Header>HeaderMax){Fail(G,Tx,TEXT("header_bound"));return;}
            for(unsigned I=0;I<4;++I)W.bytes[HeaderOffset+I]=uint8_t(Header>>(8u*I));
            W.bytes.insert(W.bytes.end(),Payload.begin(),Payload.end());
            W.bytes.insert(W.bytes.end(),Cutover.begin(),Cutover.end());
            FRecord Record{std::wstring(*Dir),std::move(W.bytes),Header,Payload.size(),Cutover.size(),Tx,Digest};
            Workers[Slot]=std::jthread([Record=std::move(Record),Failed=WriterFailed](){
                const auto Begin=Clock::now();
                const bool Ok=WriteRecord(Record);
                const double Ms=std::chrono::duration<double,std::milli>(Clock::now()-Begin).count();
                if(!Ok){
                    Failed->store(true,std::memory_order_release);
                    UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED tx=%lld reason=writer writer_ms=%.3f"),Record.Tx,Ms);
                }else{
                    UE_LOG(LogTemp,Display,TEXT("J3_CANONICAL_EXPORT_WRITTEN tx=%lld bytes=%d writer_ms=%.3f"),
                        Record.Tx,int32(Record.Bytes.size()+FooterBytes),Ms);
                }
            });
            UE_LOG(LogTemp,Display,TEXT("J3_CANONICAL_EXPORT_QUEUED tx=%lld copy_enqueue_ms=%.3f"),
                Tx,std::chrono::duration<double,std::milli>(Clock::now()-Start).count());
        }catch(...){Fail(G,Tx,TEXT("allocation_or_worker_start"));}
    }
#else
public:
    template<class... Args> void Observe(Args&&...) noexcept {
        UE_LOG(LogTemp,Error,TEXT("J3_CANONICAL_EXPORT_FAILED reason=unsupported_platform"));
    }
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
    }
    void Close()noexcept{bClosed=true;bReady=false;ClearTransfer();Owner.Reset();}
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
            if(FParse::Param(FCommandLine::Get(),TEXT("PWGv3J3CanonicalExport"))){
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
