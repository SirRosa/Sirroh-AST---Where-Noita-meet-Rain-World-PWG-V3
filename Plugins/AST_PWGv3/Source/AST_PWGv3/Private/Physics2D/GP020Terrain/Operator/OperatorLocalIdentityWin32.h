// Local Windows operator boundary primitives. No privilege elevation,
// impersonation, token modification, credentials, or ACL changes.
// A future authenticated host channel must supply the actual peer process,
// its pinned executable/creation time and the owner-approved account binding.
// Same-logon comparison alone does NOT grant permission or prove a human.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#if defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#else
#include <windows.h>
#endif
#include <vector>
#include <cstdint>
#include <string>
#include <string_view>

namespace pwg::gp050::operator_issue::winidentity {
struct Token {
    HANDLE value=nullptr;
    ~Token(){if(value)::CloseHandle(value);}
    Token()=default;
    Token(const Token&)=delete;
    Token& operator=(const Token&)=delete;
    bool open(HANDLE process){return !value&&process&&::OpenProcessToken(process,TOKEN_QUERY,&value)!=FALSE;}
};
inline bool tokenInfo(HANDLE token,TOKEN_INFORMATION_CLASS kind,std::vector<unsigned char>& b){
    DWORD n=0;
    if(::GetTokenInformation(token,kind,nullptr,0,&n)||
       ::GetLastError()!=ERROR_INSUFFICIENT_BUFFER||!n||n>1024*1024)return false;
    b.resize(n);
    return ::GetTokenInformation(token,kind,b.data(),n,&n)!=FALSE;
}
template<class T> inline bool scalar(HANDLE token,TOKEN_INFORMATION_CLASS kind,T& out){
    DWORD n=0;
    return ::GetTokenInformation(token,kind,&out,sizeof(out),&n)&&n==sizeof(out);
}
inline bool sameLogon(HANDLE actualHost,HANDLE actualPeer){
    Token host,peer;
    if(!host.open(actualHost)||!peer.open(actualPeer))return false;
    std::vector<unsigned char> a,b;
    TOKEN_STATISTICS x{},y{};DWORD sa=0,sb=0;
    if(!tokenInfo(host.value,TokenUser,a)||!tokenInfo(peer.value,TokenUser,b)||
       !scalar(host.value,TokenStatistics,x)||!scalar(peer.value,TokenStatistics,y)||
       !scalar(host.value,TokenSessionId,sa)||!scalar(peer.value,TokenSessionId,sb))return false;
    auto* ua=reinterpret_cast<TOKEN_USER*>(a.data());
    auto* ub=reinterpret_cast<TOKEN_USER*>(b.data());
    return ::IsValidSid(ua->User.Sid)&&::IsValidSid(ub->User.Sid)&&
        ::EqualSid(ua->User.Sid,ub->User.Sid)&&sa==sb&&
        x.AuthenticationId.HighPart==y.AuthenticationId.HighPart&&
        x.AuthenticationId.LowPart==y.AuthenticationId.LowPart;
}
inline uint64_t creation(HANDLE actualProcess){
    FILETIME c{},e{},k{},u{};
    if(!actualProcess||!::GetProcessTimes(actualProcess,&c,&e,&k,&u))return 0;
    return (uint64_t(c.dwHighDateTime)<<32)|c.dwLowDateTime;
}
inline std::wstring imagePath(HANDLE actualProcess){
    if(!actualProcess)return {};
    std::wstring s(32768,L'\0');DWORD n=DWORD(s.size());
    if(!::QueryFullProcessImageNameW(actualProcess,0,s.data(),&n)||!n)return {};
    s.resize(n);return s;
}
inline bool exactLiveProcess(HANDLE actualProcess,std::wstring_view expectedImage,uint64_t expectedCreation){
    if(!actualProcess||expectedImage.empty()||!expectedCreation||
       ::WaitForSingleObject(actualProcess,0)!=WAIT_TIMEOUT||
       creation(actualProcess)!=expectedCreation)return false;
    const auto path=imagePath(actualProcess);
    return !path.empty()&&::CompareStringOrdinal(path.data(),int(path.size()),
        expectedImage.data(),int(expectedImage.size()),TRUE)==CSTR_EQUAL;
}
inline bool localConsoleSession(HANDLE actualProcess){
    Token token;DWORD session=0;
    if(!token.open(actualProcess)||!scalar(token.value,TokenSessionId,session)||!session||
       session!=::WTSGetActiveConsoleSessionId())return false;
    std::vector<unsigned char> groups;
    if(!tokenInfo(token.value,TokenGroups,groups))return false;
    unsigned char interactive[SECURITY_MAX_SID_SIZE]{};
    DWORD n=sizeof(interactive);
    if(!::CreateWellKnownSid(WinInteractiveSid,nullptr,interactive,&n))return false;
    auto* g=reinterpret_cast<TOKEN_GROUPS*>(groups.data());
    for(DWORD i=0;i<g->GroupCount;++i)
        if((g->Groups[i].Attributes&SE_GROUP_ENABLED)&&
           !(g->Groups[i].Attributes&SE_GROUP_USE_FOR_DENY_ONLY)&&
           ::EqualSid(g->Groups[i].Sid,interactive))return true;
    return false;
}
// Use only in the actual operator's local console process. No redirected
// stdin, auto-approval argument or remote credential input. The trusted
// host adapter still must verify this action and native owner state.
inline bool hasLocalConsoleInput(){
    const HANDLE input=::GetStdHandle(STD_INPUT_HANDLE);DWORD mode=0;
    if(input==INVALID_HANDLE_VALUE||!input||!::GetConsoleMode(input,&mode)||
       !localConsoleSession(::GetCurrentProcess()))return false;
    DWORD pids[256]{};
    const DWORD n=::GetConsoleProcessList(pids,256);
    if(!n||n>256)return false;
    for(DWORD i=0;i<n;++i)if(pids[i]==::GetCurrentProcessId())return true;
    return false;
}
}
