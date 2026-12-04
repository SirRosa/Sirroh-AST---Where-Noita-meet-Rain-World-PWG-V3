// DEC031 standalone Windows x64 receiver. Source only; no launcher, UE,
// remote process access, privilege change, injected code or game-module callback.
// Future build requires exact R07 generated portable include tree (manifest).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <sddl.h>
#include <aclapi.h>
#include <bcrypt.h>
#include <intrin.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "MappingABI.h"
#include "WorldField/J3FieldWireA.h"
#include "Physics2D/GP020Wire/TopologyWire32.h"

namespace {
namespace ipc=pwgj3ipc;
namespace fs=std::filesystem;
namespace f=pwg::field;
namespace j=pwg::j1;
namespace w=f::a2::j3wire;
using Codec=f::a2::J3FieldCodec;
using Bytes=std::vector<uint8_t>;
using Clock=std::chrono::steady_clock;
constexpr std::string_view R07="2643baa7c19a470693897587b06e9df663c76054";
constexpr std::string_view R07Header="b9ec9bd275b7cdf18ec2a8ea0c0d1494c84299f6";
constexpr std::string_view R07DLL="f856536d091da50178f15e524c78e8fe0552d2ed4feb86cb6ac9ad5d0b120dc7";
constexpr DWORD MapAccess=FILE_MAP_READ|FILE_MAP_WRITE;
constexpr DWORD SectionACL=MapAccess|READ_CONTROL;
static_assert(SectionACL==0x00020006);
void need(bool Ok,const char* Why){if(!Ok)throw std::runtime_error(Why);}
struct Handle{
    HANDLE h=nullptr;
    Handle()=default;
    explicit Handle(HANDLE H):h(H==INVALID_HANDLE_VALUE?nullptr:H){}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    ~Handle(){if(h)::CloseHandle(h);}
    bool close() noexcept {if(!h)return true;auto H=h;h=nullptr;return ::CloseHandle(H)!=0;}
};
struct Local {
    HLOCAL p=nullptr;
    ~Local(){if(p)::LocalFree(p);}
    Local()=default;Local(const Local&)=delete;Local& operator=(const Local&)=delete;
};
struct View {
    uint8_t* p=nullptr;
    ~View(){if(p)::UnmapViewOfFile(p);}
    bool close() noexcept {if(!p)return true;auto* P=p;p=nullptr;return ::UnmapViewOfFile(P)!=0;}
};
std::string ascii(std::wstring_view V,size_t Min,size_t Max,bool Hex=false){
    need(V.size()>=Min&&V.size()<=Max,"token_length");
    std::string S;S.reserve(V.size());
    for(wchar_t C:V){
        const bool Digit=C>=L'0'&&C<=L'9',Lower=C>=L'a'&&C<=L'z',Upper=C>=L'A'&&C<=L'Z';
        need(Hex?(Digit||(C>=L'a'&&C<=L'f')):(Digit||Lower||Upper||C==L'_'||C==L'-'),"token_chars");
        S.push_back(char(C));
    }
    return S;
}
std::string hex(std::span<const uint8_t> B){
    constexpr char Digits[]="0123456789abcdef";std::string S;S.reserve(B.size()*2);
    for(auto X:B){S.push_back(Digits[X>>4]);S.push_back(Digits[X&15]);}return S;
}
j::Digest sha256(std::span<const uint8_t> B){
    // Independent Windows CNG SHA256, not the producer's payload hash.
    BCRYPT_ALG_HANDLE Alg=nullptr;
    need(::BCryptOpenAlgorithmProvider(&Alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0,"sha_open");
    j::Digest D{};
    const auto Result=::BCryptHash(Alg,nullptr,0,const_cast<PUCHAR>(B.data()),ULONG(B.size()),D.data(),ULONG(D.size()));
    const auto Closed=::BCryptCloseAlgorithmProvider(Alg,0);
    need(Result>=0&&Closed>=0,"sha_hash");return D;
}
struct Identity {
    Handle token;
    std::vector<uint64_t> user,groups; // aligned TOKEN_USER/TOKEN_GROUPS buffers
    PSID User=nullptr,Logon=nullptr;
    DWORD Session=0;
    Identity(){
        need(::ProcessIdToSessionId(::GetCurrentProcessId(),&Session)!=0&&Session!=0,"interactive_session_required");
        need(::OpenProcessToken(::GetCurrentProcess(),TOKEN_QUERY,&token.h)!=0,"token_query");
        auto info=[&](TOKEN_INFORMATION_CLASS C,std::vector<uint64_t>& B){
            DWORD N=0;::SetLastError(0);
            need(!::GetTokenInformation(token.h,C,nullptr,0,&N)&&::GetLastError()==ERROR_INSUFFICIENT_BUFFER&&N&&N<=65536,"token_size");
            B.resize((N+7)/8);need(::GetTokenInformation(token.h,C,B.data(),DWORD(B.size()*8),&N)!=0,"token_info");
        };
        info(TokenUser,user);info(TokenLogonSid,groups);
        auto* G=reinterpret_cast<TOKEN_GROUPS*>(groups.data());
        User=reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid;
        need(G->GroupCount==1&&(G->Groups[0].Attributes&SE_GROUP_LOGON_ID)==SE_GROUP_LOGON_ID&&
            (G->Groups[0].Attributes&SE_GROUP_ENABLED)!=0,"unique_enabled_logon_sid");
        Logon=G->Groups[0].Sid;need(::IsValidSid(User)&&::IsValidSid(Logon),"invalid_sid");
    }
};
void verifyMapACL(HANDLE H,const Identity& ID){
    PSID Owner=nullptr;PACL ACL=nullptr;PSECURITY_DESCRIPTOR SD=nullptr;Local Mem;
    const auto Err=::GetSecurityInfo(H,SE_KERNEL_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                                    &Owner,nullptr,&ACL,nullptr,&SD);Mem.p=SD;
    need(Err==ERROR_SUCCESS&&Owner&&::EqualSid(Owner,ID.User)&&ACL&&::IsValidAcl(ACL),"mapping_acl_owner");
    SECURITY_DESCRIPTOR_CONTROL Control=0;DWORD Revision=0;
    need(::GetSecurityDescriptorControl(SD,&Control,&Revision)!=0&&(Control&SE_DACL_PROTECTED),"mapping_acl_unprotected");
    ACL_SIZE_INFORMATION A{};
    need(::GetAclInformation(ACL,&A,sizeof(A),AclSizeInformation)!=0&&A.AceCount==1,"mapping_acl_count");
    void* P=nullptr;need(::GetAce(ACL,0,&P)!=0&&P,"mapping_acl_ace");
    auto* Ace=static_cast<ACCESS_ALLOWED_ACE*>(P);
    need(Ace->Header.AceType==ACCESS_ALLOWED_ACE_TYPE&&Ace->Header.AceFlags==0&&Ace->Mask==SectionACL&&
         ::EqualSid(&Ace->SidStart,ID.Logon),"mapping_acl_rights");
}
void verifyDirectory(const fs::path& D,const Identity& ID){
    need(D.is_absolute()&&D.root_name().native().size()==2&&D.root_name().native()[1]==L':'&&
        D==D.lexically_normal()&&D.native().size()<=220,"private_absolute_directory");
    need(::GetDriveTypeW(D.root_path().c_str())==DRIVE_FIXED,"private_local_drive");
    for(auto P=D;;P=P.parent_path()){
        DWORD A=::GetFileAttributesW(P.c_str());
        need(A!=INVALID_FILE_ATTRIBUTES&&(A&FILE_ATTRIBUTE_DIRECTORY)&&!(A&FILE_ATTRIBUTE_REPARSE_POINT),"directory_missing_or_reparse");
        if(P==P.root_path())break;
        need(P.parent_path()!=P&&!P.parent_path().empty(),"directory_parent");
    }
    std::error_code EC;auto Actual=fs::canonical(D,EC);
    need(!EC&&Actual==D,"directory_canonical");
    // No ACL edits. Only the current account/logon plus OS privileged
    // SYSTEM/Administrators may have allow ACEs in this pre-created directory.
    PSID Owner=nullptr;PACL ACL=nullptr;PSECURITY_DESCRIPTOR SD=nullptr;Local Mem;
    auto Name=D.native();
    const auto Err=::GetNamedSecurityInfoW(Name.data(),SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                                         &Owner,nullptr,&ACL,nullptr,&SD);Mem.p=SD;
    need(Err==ERROR_SUCCESS&&Owner&&::EqualSid(Owner,ID.User)&&ACL&&::IsValidAcl(ACL),"directory_acl_owner");
    ACL_SIZE_INFORMATION A{};need(::GetAclInformation(ACL,&A,sizeof(A),AclSizeInformation)!=0,"directory_acl");
    for(DWORD I=0;I<A.AceCount;++I){
        void* P=nullptr;need(::GetAce(ACL,I,&P)!=0&&P,"directory_ace");
        auto* H=static_cast<ACE_HEADER*>(P);
        if(H->AceType==ACCESS_DENIED_ACE_TYPE)continue;
        need(H->AceType==ACCESS_ALLOWED_ACE_TYPE,"unsupported_directory_ace");
        auto* Ace=static_cast<ACCESS_ALLOWED_ACE*>(P);PSID Sid=&Ace->SidStart;
        need(::IsValidSid(Sid)&&(::EqualSid(Sid,ID.User)||::EqualSid(Sid,ID.Logon)||
             ::IsWellKnownSid(Sid,WinLocalSystemSid)||::IsWellKnownSid(Sid,WinBuiltinAdministratorsSid)),
             "directory_acl_other_principal");
    }
}
struct Args{
    fs::path Directory;
    std::string Run,Nonce,Source,Build;
    unsigned Timeout=0;
};
Args arguments(int N,wchar_t** V,const Identity& ID){
    need(N==7,"usage: receiver PROJECT_ABS RUN HOST_NONCE_HEX32 SOURCE_SHA40 DLL_SHA256 TIMEOUT_SECONDS");
    Args A;A.Run=ascii(V[2],1,80);A.Nonce=ascii(V[3],32,32,true);
    A.Source=ascii(V[4],40,40,true);A.Build=ascii(V[5],64,64,true);
    need(A.Source!=R07&&A.Build!=R07DLL,"old_R07_claim");
    auto Timeout=ascii(V[6],1,3);
    need(std::all_of(Timeout.begin(),Timeout.end(),[](char C){return C>='0'&&C<='9';}),"timeout_syntax");
    A.Timeout=unsigned(std::stoul(Timeout));need(A.Timeout>=1&&A.Timeout<=900,"timeout_bound");
    fs::path Project(V[1]);Project.make_preferred();
    need(Project.is_absolute()&&Project==Project.lexically_normal(),"project_absolute");
    A.Directory=(Project/L"Saved"/L"ChatGPT"/L"PWGv3"/L"GP-010"/V[2]/L"GP-010-B"/L"roles"/L"host"/L"1"/L"Saved"/L"ChatGPT"/L"J3CanonicalExport").make_preferred();
    verifyDirectory(A.Directory,ID);
    std::error_code EC;need(fs::is_empty(A.Directory,EC)&&!EC,"directory_not_empty");
    return A;
}
std::string createMapping(const Identity& ID,const Args& A,Handle& H,View& V){
    std::array<uint8_t,16> Random{};
    need(::BCryptGenRandom(nullptr,Random.data(),ULONG(Random.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0,"map_random");
    const auto NameId=hex(Random);need(NameId!=A.Nonce,"map_id_collision");
    std::wstring Name=L"Local\\PWGv3-J3Export-v1-";Name.append(NameId.begin(),NameId.end());
    LPWSTR LogonText=nullptr;Local Text;
    need(::ConvertSidToStringSidW(ID.Logon,&LogonText)!=0,"logon_sid_text");Text.p=LogonText;
    std::wstring Sddl=L"D:P(A;;0x00020006;;;";Sddl+=LogonText;Sddl+=L")";
    PSECURITY_DESCRIPTOR SD=nullptr;Local Descriptor;
    need(::ConvertStringSecurityDescriptorToSecurityDescriptorW(Sddl.c_str(),SDDL_REVISION_1,&SD,nullptr)!=0,"security_descriptor");
    Descriptor.p=SD;
    SECURITY_ATTRIBUTES SA{sizeof(SA),SD,FALSE}; // not inheritable
    ::SetLastError(ERROR_SUCCESS);
    H.h=::CreateFileMappingW(INVALID_HANDLE_VALUE,&SA,PAGE_READWRITE|SEC_COMMIT,0,DWORD(ipc::Total),Name.c_str());
    const DWORD Error=::GetLastError();
    need(H.h&&Error!=ERROR_ALREADY_EXISTS,"mapping_create_or_preexisting");
    verifyMapACL(H.h,ID);
    V.p=static_cast<uint8_t*>(::MapViewOfFile(H.h,MapAccess,0,0,0)); // whole fresh exact-size section
    need(ipc::viewValid(V.p),"mapping_extent");
    std::memset(V.p,0,ipc::Total); // initialize/touch every page before attach
    std::memcpy(V.p,ipc::Magic,8);
    ipc::put(V.p,8,1);ipc::put(V.p,12,uint32_t(ipc::Total));
    ipc::put(V.p,16,uint32_t(ipc::Stride));ipc::put(V.p,20,uint32_t(ipc::BodyMax));
    ipc::put(V.p,24,::GetCurrentProcessId());ipc::put(V.p,28,ID.Session);
    ipc::fixedPut(V.p,ipc::MapId,NameId);ipc::fixedPut(V.p,ipc::Run,A.Run);ipc::fixedPut(V.p,ipc::Nonce,A.Nonce);
    ipc::fixedPut(V.p,ipc::Source,A.Source);ipc::fixedPut(V.p,ipc::Build,A.Build);
    // Last initialization action. No receiver writes to shared bytes after this;
    // interlocked read uses compare 0/exchange 0 on aligned control words only.
    ipc::set(V.p,ipc::Prepared,1);
    need(ipc::header(V.p,ID.Session,NameId,A.Run,A.Nonce,A.Source,A.Build),"prepared_header");
    return NameId;
}
struct Witness {
    Bytes Body;
    std::array<uint64_t,7> Channel{};
    uint32_t Producer=0,Header=0,P=0,C=0;
    j::Digest Transfer{},Content{},CutoverHash{},BodyHash{};
    j::ActivationId Activation;
    Codec::Lease Decoded;
    std::span<const uint8_t> field()const{return std::span<const uint8_t>(Body).subspan(Header,P);}
    std::span<const uint8_t> cutover()const{return std::span<const uint8_t>(Body).subspan(Header+P,C);}
};
std::string readString(w::Reader& R,size_t Max){
    auto N=R.u(2);need(R.ok&&N<=Max&&N<=R.bytes.size()-R.pos,"header_string");
    std::string S;S.reserve(size_t(N));
    for(size_t I=0;I<N;++I){auto X=R.u(1);need(X>0&&X<=127,"header_ascii");S.push_back(char(X));}
    return S;
}
Witness readSlot(uint8_t* V,unsigned Index,uint32_t PID,const Args& A,const w::Identity& FieldIdentity,j::Root Prior){
    auto* S=ipc::slot(V,Index);const uint32_t TX=Index+1;
    need(ipc::read(S,ipc::State)==ipc::Ready,"slot_not_ready");
    const auto N=ipc::get(S,ipc::Length);
    need(N>=414&&N<=ipc::BodyMax&&ipc::get(S,ipc::Tx)==TX&&ipc::get(S,ipc::Serial)==TX&&
        std::all_of(S+16,S+ipc::SlotHeader,[](uint8_t B){return B==0;}),"slot_metadata");
    Witness W;W.Body.assign(S+ipc::SlotHeader,S+ipc::SlotHeader+N);
    need(ipc::read(S,ipc::State)==ipc::Ready,"slot_state_changed");
    w::Reader R{W.Body};
    need(R.u(8)==0x315845334a475750ull&&R.u(2)==1,"record_magic_version");
    W.Header=uint32_t(R.u(4));need(R.ok&&W.Header>=414&&W.Header<=ipc::HeaderMax&&W.Header<=N,"record_header_bound");
    R.bytes=std::span<const uint8_t>(W.Body).first(W.Header);
    for(auto& X:W.Channel)X=R.u(8);
    need(W.Channel[0]==17&&W.Channel[1]==1&&W.Channel[2]==1&&W.Channel[3]&&W.Channel[4]&&
        W.Channel[5]==TX&&W.Channel[6]==TX,"record_channel");
    const auto Count=R.u(2),K=R.u(1),Profile=R.u(1);
    W.P=uint32_t(R.u(4));W.C=uint32_t(R.u(4));const auto Raw=R.u(4);
    need(K==TX&&Profile==3&&W.P>0&&W.P<=ipc::PayloadMax&&W.C>=180&&W.C<=ipc::CutoverMax&&Raw==W.P&&
        Count==(W.P+16383)/16384&&Count<=64&&size_t(W.Header)+W.P+W.C==N,"record_length_kind_count");
    W.Transfer=R.digest();W.Content=R.digest();W.Activation=w::activation(R);
    const auto& C=W.Activation.content;
    need(C.request.world==W.Channel[0]&&C.request.fieldEpoch==W.Channel[1]&&C.request.domainEpoch==W.Channel[2]&&
        C.baseTx==Index&&C.nextTx==TX&&C.digest==W.Content,"activation_header");
    std::array<uint64_t,8> Receipt{};for(auto& X:Receipt)X=R.u(8);
    const auto ReceiptDigest=R.digest();
    need(R.u(4)==847&&R.u(4)==2&&R.u(4)==1&&R.u(4)==6,"actual_MIN_admission");
    W.Producer=uint32_t(R.u(4));
    need(W.Producer==PID&&readString(R,80)==A.Run&&readString(R,80)==A.Nonce&&readString(R,4)=="host"&&
        readString(R,40)==A.Source&&readString(R,64)==A.Build&&readString(R,40)==R07&&readString(R,40)==R07Header&&
        R.ok&&R.pos==W.Header,"record_provenance");
    need(sha256(W.field())==W.Transfer,"transfer_sha256");
    W.CutoverHash=sha256(W.cutover());W.BodyHash=sha256(W.Body);
    // This is the pinned portable field implementation, run independently in
    // receiver process with independently specified MIN identity and actual TX1 prior.
    auto D=Codec::decode(W.field(),FieldIdentity,std::move(Prior),Index==0);
    need(D.status==w::Status::Ok&&D.value&&D.value->bound()&&D.value->kind()==w::Kind(K),"field_decode");
    auto B=D.value->bound();need(B->id==W.Activation&&B->id.content.digest==W.Content&&D.value->packetHash()==W.Transfer,"canonical_content");
    auto Canonical=Codec::encode(B,w::Kind(K));
    need(Canonical&&Canonical->size()==W.P&&std::equal(Canonical->begin(),Canonical->end(),W.field().begin()),"canonical_reencode");
    W.Decoded=std::move(D.value);
    auto Cut=d32::wire::decode(W.cutover(),d32::wire::Profile::Legacy);
    need(Cut.has_value(),"cutover_decode");
    auto Re=d32::wire::encode(*Cut,d32::wire::Profile::Legacy);
    need(Re&&Re->size()==W.C&&std::equal(Re->begin(),Re->end(),W.cutover().begin()),"cutover_reencode");
    const auto& Seed=Cut->seed;const auto& Geo=Cut->geometry;
    const std::array<uint64_t,8> Actual{Seed.frame,Seed.epoch,Seed.ownPlayer,Seed.geometryRevision,uint64_t(Seed.nativeOrigin),
                                       Geo.world,Geo.fieldEpoch,Geo.transaction};
    need(Actual==Receipt&&Geo.digest==ReceiptDigest&&ReceiptDigest==W.Content&&Geo.world==W.Channel[0]&&
        Geo.fieldEpoch==W.Channel[1]&&Seed.epoch==W.Channel[2]&&Seed.ownPlayer==W.Channel[3]&&Geo.transaction==TX&&
        std::any_of(Seed.members.begin(),Seed.members.end(),[&](const auto& M){return M.player==W.Channel[3]&&M.generation==W.Channel[4];}),
        "actual_cutover_identity");
    // DEC032: bind the independently decoded cutover to the verified field
    // lease, not merely the header, transfer hash or a self-consistent seed.
    const auto& AID=B->id;
    const auto& CID=AID.content;
    const d32::wire::GeometryStamp Expected{CID.request.world,CID.request.fieldEpoch,CID.nextTx,
        CID.job,AID.activationTick,CID.origin.chunk.x,CID.origin.chunk.z,CID.digest};
    need(Geo==Expected,"cutover_field_geometry_stamp");
    need(Seed.epoch==CID.request.domainEpoch&&Seed.geometryRevision==CID.geometryRevision&&
        Seed.originId==CID.origin.revision,"cutover_field_seed_identity");
    // Closure contract: nativeOutputFrame = nativeOrigin + activationTick - 1.
    // The capture may occur later. Guard signs/zero and native range before
    // unsigned conversion/subtraction; no overflow-prone sum.
    constexpr uint64_t MaxNative=uint64_t(std::numeric_limits<int32_t>::max());
    need(AID.activationTick>0&&AID.activationTick<=Seed.frame&&
        Seed.nativeOrigin>=0&&AID.nativeOutputFrame>=0,"cutover_field_frame_domain");
    const auto NativeOrigin=uint64_t(Seed.nativeOrigin),NativeOutput=uint64_t(AID.nativeOutputFrame);
    need(NativeOrigin<=NativeOutput&&NativeOutput<=MaxNative&&
        NativeOutput-NativeOrigin==AID.activationTick-1,"cutover_field_native_activation");
    return W;
}
void verifyMIN(const Witness& A,const Witness& B,const w::Identity& I){
    need(std::equal(A.Channel.begin(),A.Channel.begin()+5,B.Channel.begin())&&A.Producer==B.Producer,"channel_changed");
    const auto X=A.Decoded->bound(),Y=B.Decoded->bound();
    need(X&&Y&&X->source&&Y->source&&X->source->base&&X->finalRoot&&Y->finalRoot&&
        Y->source->base==X->finalRoot,"actual_TX1_prior");
    auto Expected=f::a2::j1prep::fixture(I.config,*I.registry,I.fieldEpoch,2,1,7,42);
    need(Expected.size()==12&&X->source->base->chunks().size()==12&&X->finalRoot->chunks().size()==12&&Y->finalRoot->chunks().size()==12,"fixture_chunks");
    unsigned Removed[2]={0,0};
    for(const auto& [Key,Want]:Expected){
        const auto& Initial=*X->source->base->chunks().at(Key);
        const auto& Before=*X->finalRoot->chunks().at(Key);
        const auto& After=*Y->finalRoot->chunks().at(Key);
        const bool Left=Key==f::Key{-1,0},Right=Key==f::Key{0,0};
        need(Initial.stamp()==Want->stamp()&&Before.stamp()==Initial.stamp()&&After.stamp().key==Key&&
            After.stamp().epoch==Before.stamp().epoch&&After.stamp().revision==Before.stamp().revision+unsigned(Left||Right),"owner_stamps");
        for(uint16_t Z=0;Z<128;++Z)for(uint16_t XPos=0;XPos<128;++XPos){
            const auto Old=Before.at(XPos,Z),New=After.at(XPos,Z);
            need(Initial.at(XPos,Z)==Want->at(XPos,Z)&&Old==Initial.at(XPos,Z),"actual_TX1_fixture");
            const bool Remove=Z==2&&((Left&&XPos>=122)||(Right&&XPos<6));
            if(Remove){need(Old==(Left?7:42)&&New==0,"MIN_removed_cell");++Removed[Left?0:1];}
            else need(Old==New,"unaffected_cell");
        }
    }
    need(Removed[0]==6&&Removed[1]==6&&Y->source->owners.size()==2&&Y->source->sink.size()==2,"MIN_counts");
    unsigned Seen=0;
    for(const auto& S:Y->source->sink){
        need((S.id==7||S.id==42)&&S.removed==6,"sink_ledger");Seen|=S.id==7?1:2;
    }
    need(Seen==3,"sink_ids");
    // Exact owner/halo stamps, ledger and invalidation records already compared
    // byte-for-byte by decode/re-encode; verify each actual owner/halo against root.
    for(const auto& O:Y->source->owners){
        need(Y->finalRoot->chunks().at(O.key)->stamp()==O.owner,"owner_manifest");
        for(const auto& H:O.halo)need(Y->finalRoot->chunks().at(H.key)->stamp()==H,"halo_manifest");
    }
    std::cout<<"RECEIVER_MIN_CANONICAL_SCOPED removed_left="<<Removed[0]<<" removed_right="<<Removed[1]
             <<" actual_invalidated="<<Y->source->invalidated.size()<<" actual_runs="<<Y->source->totalRuns<<"\n";
}
Bytes fileBytes(const Witness& W){
    Bytes B=W.Body;B.reserve(B.size()+ipc::FooterBytes);
    B.insert(B.end(),W.CutoverHash.begin(),W.CutoverHash.end());
    B.insert(B.end(),W.BodyHash.begin(),W.BodyHash.end());
    constexpr uint8_t End[8]={'P','W','G','J','3','E','N','D'};B.insert(B.end(),End,End+8);
    need(B.size()==W.Body.size()+ipc::FooterBytes&&B.size()<=ipc::RecordMax,"file_bound");return B;
}
void durable(const fs::path& File,const Witness& W){
    const auto B=fileBytes(W);
    Handle H(::CreateFileW(File.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
                          FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    need(H.h!=nullptr,"file_create_exclusive");
    DWORD N=0;const bool Written=::WriteFile(H.h,B.data(),DWORD(B.size()),&N,nullptr)!=0&&N==B.size();
    const bool Flushed=Written&&::FlushFileBuffers(H.h)!=0;
    const bool Closed=H.close();
    need(Written&&Flushed&&Closed,"file_write_flush_close");
    // New independent handle and exact readback, not memory-only success.
    Handle Read(::CreateFileW(File.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    need(Read.h!=nullptr,"readback_open");
    LARGE_INTEGER Size{};need(::GetFileSizeEx(Read.h,&Size)!=0&&Size.QuadPart==int64_t(B.size()),"readback_size");
    Bytes Actual(B.size());N=0;
    const bool Got=::ReadFile(Read.h,Actual.data(),DWORD(Actual.size()),&N,nullptr)!=0&&N==Actual.size();
    const bool ReadClosed=Read.close();need(Got&&ReadClosed&&Actual==B,"readback_bytes");
    const auto Body=std::span<const uint8_t>(Actual).first(W.Body.size());
    need(sha256(Body)==W.BodyHash&&sha256(Body.subspan(W.Header,W.P))==W.Transfer&&
        sha256(Body.subspan(W.Header+W.P,W.C))==W.CutoverHash,"readback_hashes");
    std::cout<<"RECEIVER_WRITTEN tx="<<W.Channel[6]<<" bytes="<<Actual.size()
             <<" file_sha256="<<hex(sha256(Actual))<<" transfer_sha256="<<hex(W.Transfer)
             <<" content_digest="<<hex(W.Content)<<" cutover_sha256="<<hex(W.CutoverHash)<<"\n";
}
}
int wmain(int argc,wchar_t** argv){
    try{
        Identity ID;const auto A=arguments(argc,argv,ID);
        Handle Mapping;View V;const auto MapID=createMapping(ID,A,Mapping,V);
        std::cout<<"RECEIVER_PREPARED id="<<MapID<<" pid="<<::GetCurrentProcessId()
                 <<" session="<<ID.Session<<" bytes="<<ipc::Total<<"\n"<<std::flush;
        const auto Deadline=Clock::now()+std::chrono::seconds(A.Timeout);
        // Receiver-only wait; never any signal/ACK/backpressure to game.
        while(true){
            need(Clock::now()<Deadline,"receiver_timeout");
            need(ipc::read(V.p,ipc::Invalid)==0,"producer_invalid");
            const auto S=ipc::read(V.p,ipc::ProducerState);
            need(S==ipc::Unbound||S==ipc::Bound||S==ipc::Released,"producer_state");
            if(S==ipc::Released)break;
            ::Sleep(20);
        }
        need(ipc::header(V.p,ID.Session,MapID,A.Run,A.Nonce,A.Source,A.Build)&&ipc::read(V.p,ipc::Invalid)==0,
             "terminal_mapping_header");
        const auto PID=ipc::get(V.p,ipc::ProducerPid);need(PID!=0,"producer_pid");
        f::Config C;C.world=17;C.generatorVersion=1;C.generatorHash=0x4a314632;C.seed=847;C.side=128;C.cellCmNumerator=10;
        auto Registry=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        w::Identity FieldIdentity{C,Registry,1,1,{{0,0},1,2}};need(FieldIdentity.valid(),"independent_identity");
        auto TX1=readSlot(V.p,0,PID,A,FieldIdentity,{});
        auto TX2=readSlot(V.p,1,PID,A,FieldIdentity,TX1.Decoded->bound()->finalRoot);
        verifyMIN(TX1,TX2,FieldIdentity);
        verifyDirectory(A.Directory,ID); // still the admitted private namespace
        durable(A.Directory/L"TX1.pwg",TX1);durable(A.Directory/L"TX2.pwg",TX2);
        need(ipc::header(V.p,ID.Session,MapID,A.Run,A.Nonce,A.Source,A.Build)&&ipc::read(V.p,ipc::Invalid)==0&&
            ipc::read(V.p,ipc::ProducerState)==ipc::Released&&
            ipc::read(ipc::slot(V.p,0),ipc::State)==ipc::Ready&&ipc::read(ipc::slot(V.p,1),ipc::State)==ipc::Ready,
            "terminal_state_changed");
        // Immutable publication must still match both independently copied bodies.
        for(unsigned I=0;I<2;++I){
            const auto& W=I?TX2:TX1;const auto* S=ipc::slot(V.p,I);
            need(ipc::get(S,ipc::Length)==W.Body.size()&&
                 std::memcmp(S+ipc::SlotHeader,W.Body.data(),W.Body.size())==0,"published_bytes_changed");
        }
        // Explicitly observe successful receiver cleanup. No action on game.
        const bool Unmapped=V.close();const bool Closed=Mapping.close();need(Unmapped&&Closed,"receiver_mapping_release");
        std::cout<<"RECEIVER_DURABLE_REVIEW_REQUIRED producer_pid="<<PID<<" id="<<MapID
                 <<" native_pass=false runtime_readiness=NOT_READY_FOR_RUNTIME\n"<<std::flush;
        return 0; // external supervisor still requires normal game terminal/restore and peer evidence
    }catch(const std::exception& E){
        std::cerr<<"RECEIVER_FAILED reason="<<E.what()<<" NOT_ACCEPTED STOP\n"<<std::flush;return 2;
    }catch(...){std::cerr<<"RECEIVER_FAILED reason=unknown NOT_ACCEPTED STOP\n"<<std::flush;return 2;}
}
