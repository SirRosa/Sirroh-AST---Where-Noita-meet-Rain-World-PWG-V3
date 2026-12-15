// Separate Windows SDK translation unit. No credentials, account names or
// SID data leave this implementation. The actual OS broker owns verification.
#include "OperatorLocalConsentWin32.h"
#if (defined(UE_BUILD_DEVELOPMENT) && UE_BUILD_DEVELOPMENT && defined(PWGV3_WITH_BOX2D32) && PWGV3_WITH_BOX2D32 && defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS) || defined(PWG_GP050_PORTABLE_TEST)
#if defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include "Windows/PreWindowsApi.h"
#else
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include <roapi.h>
#include <winstring.h>
#include <sdkddkver.h>
// UE targets an older minimum SDK. Declare the documented RS3 interface
// locally; OS availability is still determined by RoGetActivationFactory.
#pragma push_macro("NTDDI_VERSION")
#undef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_WIN10_RS3
#include <UserConsentVerifierInterop.h>
#pragma pop_macro("NTDDI_VERSION")
#include <windows.security.credentials.ui.h>
#include <wtsapi32.h>
#include <vector>
#include <optional>
#include "OperatorLocalIdentityWin32.h"
#if defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS
#include "Windows/PostWindowsApi.h"
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace pwg::gp050::operator_issue {
namespace I=winidentity;
using Verification=ABI::Windows::Security::Credentials::UI::UserConsentVerificationResult;
using Operation=ABI::Windows::Foundation::IAsyncOperation<Verification>;
namespace {
struct Binding {
    DWORD session=0;
    LUID logon{};
    std::vector<unsigned char> sid;
    uint64_t host=0;
    bool same(const Binding& b)const{
        return session==b.session&&logon.HighPart==b.logon.HighPart&&
            logon.LowPart==b.logon.LowPart&&sid==b.sid&&host==b.host;
    }
};
struct WtsBuffer {
    LPWSTR p=nullptr;
    DWORD size=0;
    ~WtsBuffer(){if(p)::WTSFreeMemory(p);}
    bool query(DWORD s,WTS_INFO_CLASS c){return ::WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,s,c,&p,&size)!=0;}
};
bool localDesktop(){
    HDESK desktop=::OpenInputDesktop(0,0,DESKTOP_READOBJECTS);
    if(!desktop)return false;
    wchar_t name[64]{};DWORD needed=0;
    const bool ok=::GetUserObjectInformationW(desktop,UOI_NAME,name,sizeof(name),&needed)&&
        ::CompareStringOrdinal(name,-1,L"Default",-1,1)==CSTR_EQUAL;
    ::CloseDesktop(desktop);return ok;
}
bool windowOwned(HWND h){
    DWORD pid=0;
    return h&&::IsWindow(h)&&::GetWindowThreadProcessId(h,&pid)&&
        pid==::GetCurrentProcessId()&&::IsWindowVisible(h);
}
std::optional<Binding> current(){
    const HANDLE process=::GetCurrentProcess();
    if(!I::localConsoleSession(process))return {};
    I::Token t;Binding b;TOKEN_STATISTICS stats{};
    std::vector<unsigned char> user;
    if(!t.open(process)||!I::scalar(t.value,TokenSessionId,b.session)||
       !I::scalar(t.value,TokenStatistics,stats)||!I::tokenInfo(t.value,TokenUser,user))return {};
    b.logon=stats.AuthenticationId;b.host=I::creation(process);
    auto* tu=reinterpret_cast<TOKEN_USER*>(user.data());
    if(!b.host||!::IsValidSid(tu->User.Sid))return {};
    // Confirm the actual active interactive console account, not merely
    // the host token or a user-entered name. Reject remote/disconnected sessions.
    WtsBuffer u,domain,state,protocol;
    if(!u.query(b.session,WTSUserName)||!domain.query(b.session,WTSDomainName)||
       !state.query(b.session,WTSConnectState)||!protocol.query(b.session,WTSClientProtocolType)||
       !u.p||!u.size||!*u.p||!domain.p||!state.p||!protocol.p||
       state.size!=sizeof(WTS_CONNECTSTATE_CLASS)||protocol.size!=sizeof(USHORT)||
       *reinterpret_cast<WTS_CONNECTSTATE_CLASS*>(state.p)!=WTSActive||
       *reinterpret_cast<USHORT*>(protocol.p)!=0)return {};
    std::wstring account(domain.p);
    if(!account.empty())account+=L"\\";
    account+=u.p;
    unsigned char sid[SECURITY_MAX_SID_SIZE]{};DWORD ns=sizeof(sid),nd=256;
    wchar_t referred[256]{};SID_NAME_USE use{};
    if(!::LookupAccountNameW(nullptr,account.c_str(),sid,&ns,referred,&nd,&use)||
       use!=SidTypeUser||!::IsValidSid(sid)||!::EqualSid(sid,tu->User.Sid))return {};
    b.sid.resize(::GetLengthSid(tu->User.Sid));
    if(!::CopySid(DWORD(b.sid.size()),b.sid.data(),tu->User.Sid))return {};
    return b;
}
struct String {
    HSTRING h=nullptr;
    ~String(){if(h)::WindowsDeleteString(h);}
    bool make(const std::wstring& s){return SUCCEEDED(::WindowsCreateString(s.data(),UINT32(s.size()),&h));}
};
}
struct LocalConsent::Impl {
    std::optional<Binding> bound;
    HWND window=nullptr;
    Operation* op=nullptr;
    IAsyncInfo* info=nullptr;
    bool ro=false,finished=false,verified=false;
    ~Impl(){
        if(info){if(!finished)info->Cancel();info->Close();info->Release();}
        if(op)op->Release();
        if(ro)::RoUninitialize();
    }
};
LocalConsent::LocalConsent():p_(std::make_unique<Impl>()){}
LocalConsent::~LocalConsent()=default;
bool LocalConsent::begin(const std::wstring& message){
    if(p_->bound||p_->op||message.empty()||message.size()>1024||!localDesktop())return false;
    p_->window=::GetForegroundWindow();
    if(!windowOwned(p_->window))return false;
    p_->bound=current();if(!p_->bound)return false;
    const HRESULT hr=::RoInitialize(RO_INIT_SINGLETHREADED);
    if(FAILED(hr)&&hr!=RPC_E_CHANGED_MODE)return false;
    p_->ro=SUCCEEDED(hr);
    String klass,desc;
    if(!klass.make(L"Windows.Security.Credentials.UI.UserConsentVerifier")||!desc.make(message))return false;
    IUserConsentVerifierInterop* broker=nullptr;
    if(FAILED(::RoGetActivationFactory(klass.h,__uuidof(IUserConsentVerifierInterop),
       reinterpret_cast<void**>(&broker)))||!broker)return false;
    const HRESULT result=broker->RequestVerificationForWindowAsync(p_->window,desc.h,
       __uuidof(Operation),reinterpret_cast<void**>(&p_->op));
    broker->Release();
    return SUCCEEDED(result)&&p_->op&&SUCCEEDED(p_->op->QueryInterface(__uuidof(IAsyncInfo),
        reinterpret_cast<void**>(&p_->info)))&&p_->info;
}
bool LocalConsent::bindingCurrent()const{
    const auto now=current();
    return p_->bound&&now&&p_->bound->same(*now)&&windowOwned(p_->window)&&localDesktop();
}
uint64_t LocalConsent::hostInstance()const{return p_->bound?p_->bound->host:0;}
ConsentResult LocalConsent::poll(){
    // Never return a second positive result.
    if(!p_->info||p_->finished)return ConsentResult::Denied;
    AsyncStatus status=AsyncStatus::Error;
    if(FAILED(p_->info->get_Status(&status)))return ConsentResult::Denied;
    if(status==AsyncStatus::Started)return ConsentResult::Pending;
    p_->finished=true;
    Verification value{};
    p_->verified=status==AsyncStatus::Completed&&SUCCEEDED(p_->op->GetResults(&value))&&
        value==ABI::Windows::Security::Credentials::UI::UserConsentVerificationResult_Verified&&bindingCurrent();
    return p_->verified?ConsentResult::Verified:ConsentResult::Denied;
}
bool LocalConsent::showLocalReceipt(const std::wstring& message)const{
    if(!p_->finished||!p_->verified||!bindingCurrent())return false;
    return ::MessageBoxW(p_->window,message.c_str(),L"PWG local operator receipt",
        MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND)!=0;
}
}
#endif
