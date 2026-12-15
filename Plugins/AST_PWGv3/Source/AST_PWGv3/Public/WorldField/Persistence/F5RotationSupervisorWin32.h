#pragma once
#include "WorldField/Persistence/F5RotationSupervisorWire.h"

#if defined(_WIN32)
namespace pwg::field::a2::f5::supervisorwin {
// Single fixed LOCAL authority endpoint. A client cannot select a server
// path or supply provisioning configuration. SYSTEM is the deliberately
// restricted trusted service principal for this Windows developer pilot.
inline constexpr wchar_t PipeName[]=L"\\\\.\\pipe\\PWG.GP050.R4.Supervisor.v1";
inline constexpr DWORD ClientRights=FILE_READ_DATA|FILE_WRITE_DATA|FILE_READ_ATTRIBUTES|
    FILE_WRITE_ATTRIBUTES|READ_CONTROL|SYNCHRONIZE;
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h=INVALID_HANDLE_VALUE):value(h){}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    ~Handle(){if(valid())::CloseHandle(value);}
    bool valid()const{return value&&value!=INVALID_HANDLE_VALUE;}
    operator HANDLE()const{return value;}
};
inline std::vector<uint8_t> tokenUser(HANDLE token){
    DWORD n=0;::GetTokenInformation(token,TokenUser,nullptr,0,&n);
    if(!n||n>65536)return {};
    std::vector<uint8_t> b(n);
    if(!::GetTokenInformation(token,TokenUser,b.data(),n,&n)||
       !::IsValidSid(reinterpret_cast<TOKEN_USER*>(b.data())->User.Sid))return {};
    return b;
}
inline bool systemToken(HANDLE token){
    auto b=tokenUser(token);
    return !b.empty()&&::IsWellKnownSid(reinterpret_cast<TOKEN_USER*>(b.data())->User.Sid,WinLocalSystemSid);
}
inline bool systemProcess(HANDLE process){
    HANDLE t=nullptr;if(!::OpenProcessToken(process,TOKEN_QUERY,&t))return false;
    Handle token(t);return systemToken(token);
}
inline bool serverTrusted(HANDLE pipe){
    ULONG pid=0,session=0;
    if(!::GetNamedPipeServerProcessId(pipe,&pid)||!pid||
       !::GetNamedPipeServerSessionId(pipe,&session)||session!=0)return false;
    Handle process(::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,0,pid));
    return process.valid()&&systemProcess(process);
}
inline bool clientTrusted(HANDLE pipe,PSID expected){
    if(!expected||!::IsValidSid(expected)||!::ImpersonateNamedPipeClient(pipe))return false;
    HANDLE t=nullptr;const BOOL opened=::OpenThreadToken(::GetCurrentThread(),TOKEN_QUERY,1,&t);
    // Always revert before any storage access. Refuse on failure.
    if(!::RevertToSelf()){if(opened)::CloseHandle(t);std::terminate();}
    if(!opened)return false;
    Handle token(t);auto b=tokenUser(token);
    return !b.empty()&&::EqualSid(reinterpret_cast<TOKEN_USER*>(b.data())->User.Sid,expected);
}
inline bool complete(HANDLE pipe,OVERLAPPED& o,DWORD timeout,DWORD& transferred,DWORD* failure=nullptr){
    const DWORD waited=::WaitForSingleObject(o.hEvent,timeout);
    if(waited==WAIT_OBJECT_0){
        const bool ok=::GetOverlappedResult(pipe,&o,&transferred,0)!=0;
        if(failure)*failure=ok?ERROR_SUCCESS : ::GetLastError();
        return ok;
    }
    const DWORD error=waited==WAIT_TIMEOUT?ERROR_TIMEOUT:
        (waited==WAIT_FAILED?::GetLastError():ERROR_GEN_FAILURE);
    ::CancelIoEx(pipe,&o);
    // Drain cancellation before releasing the OVERLAPPED and buffer.
    (void)::GetOverlappedResult(pipe,&o,&transferred,1);
    if(failure)*failure=error;
    return false;
}
// Only connection-level faults are fatal to the service. Timeouts and
// abandoned connections are routine; rejected requests must not stop it.
inline bool authorityConnectRetryable(DWORD error) noexcept {
    return error==ERROR_TIMEOUT||error==ERROR_NO_DATA||
        error==ERROR_BROKEN_PIPE||error==ERROR_PIPE_NOT_CONNECTED;
}
inline bool send(HANDLE pipe,const Bytes& bytes,DWORD timeout){
    if(bytes.empty()||bytes.size()>supervisorwire::Limit)return false;
    Handle event(::CreateEventW(nullptr,1,0,nullptr));
    if(!event.valid())return false;
    OVERLAPPED o{};o.hEvent=event;DWORD n=0;
    const auto len=DWORD(bytes.size());
    if(!::WriteFile(pipe,bytes.data(),len,&n,&o)){
        if(::GetLastError()!=ERROR_IO_PENDING||!complete(pipe,o,timeout,n))return false;
    }
    return n==len;
}
inline std::optional<Bytes> receive(HANDLE pipe,DWORD timeout){
    Handle event(::CreateEventW(nullptr,1,0,nullptr));
    if(!event.valid())return {};
    Bytes b(supervisorwire::Limit);OVERLAPPED o{};o.hEvent=event;DWORD n=0;
    if(!::ReadFile(pipe,b.data(),DWORD(b.size()),&n,&o)){
        if(::GetLastError()!=ERROR_IO_PENDING||!complete(pipe,o,timeout,n))return {};
    }
    if(!n||n>b.size())return {};
    b.resize(n);return b;
}
inline supervisorwire::Reply exchange(const W::Identity& id,const supervisorwire::Request& r){
    using namespace supervisorwire;
    const Reply fail{Result::ConflictOrUnknown,{}};
    try{
        auto bytes=encodeRequest(id,r);if(!bytes)return fail;
        if(!::WaitNamedPipeW(PipeName,2000))return fail;
        Handle pipe(::CreateFileW(PipeName,ClientRights,0,nullptr,OPEN_EXISTING,
            FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,nullptr));
        // No request bytes are sent to a missing/untrusted endpoint.
        if(!pipe.valid()||!serverTrusted(pipe))return fail;
        DWORD mode=PIPE_READMODE_MESSAGE;
        if(!::SetNamedPipeHandleState(pipe,&mode,nullptr,nullptr)||!send(pipe,*bytes,4000))return fail;
        auto raw=receive(pipe,35000);if(!raw)return fail;
        auto reply=decodeReply(id,r,*bytes,*raw);if(!reply)return fail;
        const auto digest=W::hash(*raw);
        // Best effort delivery receipt: an already verified durable CAS
        // result remains valid even if the final receipt is lost.
        (void)send(pipe,Bytes(digest.begin(),digest.end()),4000);return *reply;
    }catch(...){return fail;}
}
class PipeRotationTrustSupervisor final:public IRotationTrustSupervisor {
    std::future<Reply> work_;bool failed_=false;
public:
    ~PipeRotationTrustSupervisor()override{if(work_.valid())work_.wait();}
    std::optional<Snapshot> Load(const W::Identity& id)override{
        if(failed_||work_.valid())return {};
        auto r=exchange(id,{supervisorwire::Op::Load,{},{}});
        if(r.result!=Result::Verified){failed_=true;return {};}
        return r.observed;
    }
    bool SubmitCAS(const W::Identity& id,const Snapshot& expected,const Snapshot& next)override{
        try{
            if(failed_||work_.valid())return false;
            supervisorwire::Request r{supervisorwire::Op::CAS,expected,next};
            if(!supervisorwire::encodeRequest(id,r))return false;
            work_=std::async(std::launch::async,[id,r=std::move(r)]{return exchange(id,r);});
            return true;
        }catch(...){failed_=true;return false;}
    }
    Reply PollCAS()override{
        if(failed_||!work_.valid())return {Result::ConflictOrUnknown,{}};
        if(work_.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return {};
        try{auto r=work_.get();failed_=r.result!=Result::Verified;return r;}
        catch(...){failed_=true;return {Result::ConflictOrUnknown,{}};}
    }
};
// Authority-side only. Caller is an independently authorized, preprovisioned
// service operator; no installation, privilege changes or disk ACL changes.
// Protect the backing directory separately. The pipe grants exact data I/O
// (not FILE_CREATE_PIPE_INSTANCE) to the independently configured host SID.
class LocalAuthorityEndpoint {
    Handle pipe_;
    std::vector<uint8_t> authorized_;
public:
    LocalAuthorityEndpoint()=default;
    bool open(PSID authorized){
        if(pipe_.valid()||!authorized||!::IsValidSid(authorized)||
           !systemProcess(::GetCurrentProcess())||::IsWellKnownSid(authorized,WinLocalSystemSid))return false;
        authorized_.resize(::GetLengthSid(authorized));
        if(!::CopySid(DWORD(authorized_.size()),authorized_.data(),authorized))return false;
        alignas(DWORD) uint8_t system[SECURITY_MAX_SID_SIZE];DWORD size=sizeof(system);
        if(!::CreateWellKnownSid(WinLocalSystemSid,nullptr,system,&size))return false;
        const DWORD aclSize=sizeof(ACL)+2*(sizeof(ACCESS_ALLOWED_ACE)-sizeof(DWORD))+
            size+DWORD(authorized_.size());
        std::vector<uint8_t> aclBytes(aclSize);auto* acl=reinterpret_cast<PACL>(aclBytes.data());
        SECURITY_DESCRIPTOR sd{};
        if(!::InitializeAcl(acl,aclSize,ACL_REVISION)||
           !::AddAccessAllowedAce(acl,ACL_REVISION,GENERIC_ALL,system)||
           !::AddAccessAllowedAce(acl,ACL_REVISION,ClientRights,authorized_.data())||
           !::InitializeSecurityDescriptor(&sd,SECURITY_DESCRIPTOR_REVISION)||
           !::SetSecurityDescriptorDacl(&sd,1,acl,0))return false;
        SECURITY_ATTRIBUTES sa{sizeof(sa),&sd,0};
        pipe_.value=::CreateNamedPipeW(PipeName,
            PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE|FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,
            1,DWORD(supervisorwire::Limit),DWORD(supervisorwire::Limit),4000,&sa);
        return pipe_.valid();
    }
    bool serveOne(const W::Identity& configured,IRotationTrustSupervisor& store,DWORD waitMs=1000,bool* endpointFault=nullptr){
        if(endpointFault)*endpointFault=false;
        const auto failed=[&](DWORD error){
            if(endpointFault){
                *endpointFault=!authorityConnectRetryable(error);
                if(!*endpointFault&&error!=ERROR_TIMEOUT)(void)::DisconnectNamedPipe(pipe_);
            }
            return false;
        };
        if(!pipe_.valid()||authorized_.empty()||!configured.valid()||!configured.generalizedMaterials)return failed(ERROR_INVALID_HANDLE);
        Handle event(::CreateEventW(nullptr,1,0,nullptr));if(!event.valid())return failed(::GetLastError());
        OVERLAPPED o{};o.hEvent=event;DWORD n=0;
        if(!::ConnectNamedPipe(pipe_,&o)){
            const auto err=::GetLastError();
            if(err!=ERROR_PIPE_CONNECTED){
                if(err!=ERROR_IO_PENDING)return failed(err);
                DWORD completionError=ERROR_SUCCESS;
                if(!complete(pipe_,o,waitMs,n,&completionError))return failed(completionError);
            }
        }
        struct Disconnect{HANDLE h;~Disconnect(){::DisconnectNamedPipe(h);}} end{pipe_};
        auto raw=receive(pipe_,4000);if(!raw||!clientTrusted(pipe_,authorized_.data()))return false;
        auto reply=supervisorwire::dispatch(configured,store,*raw);
        if(!reply||!send(pipe_,*reply,4000))return false;
        // DisconnectNamedPipe discards unread data. A bounded receipt ACK
        // proves delivery without an unbounded FlushFileBuffers wait.
        auto ack=receive(pipe_,4000);const auto digest=W::hash(*reply);
        return ack&&ack->size()==digest.size()&&std::equal(ack->begin(),ack->end(),digest.begin());
    }
};
}
#endif