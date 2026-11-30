// Trusted hosted CI fixture only. Never creates a window until actual identity
// is independently checked and supervisor publishes show.flag.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <stdexcept>
#include <sstream>
#include <vector>
#include <cstdio>
namespace fs=std::filesystem;
static void check(bool b,const char* why) {
    if(!b) throw std::runtime_error(std::string(why)+" Win32="+std::to_string(GetLastError()));
}
static std::string ascii(const std::wstring& s) {
    std::string r; for(wchar_t c:s){check(c>=32&&c<=126&&c!='"'&&c!='\\',"unexpected non-ASCII identity");r+=char(c);}return r;
}
static std::wstring objname(HANDLE h) {
    wchar_t b[512]{}; DWORD n=0; check(GetUserObjectInformationW(h,UOI_NAME,b,sizeof(b),&n)!=0,"UOI_NAME");return b;
}
static USEROBJECTFLAGS objflags(HANDLE h) {
    USEROBJECTFLAGS f{}; DWORD n=0;check(GetUserObjectInformationW(h,UOI_FLAGS,&f,sizeof(f),&n)!=0,"UOI_FLAGS");return f;
}
static void publish(const fs::path& path,const std::string& value) {
    fs::path tmp=path;tmp+=L".tmp";
    {std::ofstream f(tmp,std::ios::binary|std::ios::trunc);f<<value;f.flush();check(bool(f),"write evidence");}
    check(MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)!=0,"publish evidence");
}
static std::string identity(const std::wstring& s,const std::wstring& d) {
    check(GetDesktopWindow()!=nullptr,"connect read-only");
    auto w=GetProcessWindowStation();auto desk=GetThreadDesktop(GetCurrentThreadId());
    check(w&&desk,"station/desktop handles");
    auto station=objname(w),desktop=objname(desk);auto flags=objflags(w);
    check(_wcsicmp(station.c_str(),s.c_str())==0&&_wcsicmp(desktop.c_str(),d.c_str())==0&&(flags.dwFlags&WSF_VISIBLE)&&s==L"WinSta0"&&d.rfind(L"S2Desk_",0)==0,"wrong or interactive station");
    DWORD session=0;check(ProcessIdToSessionId(GetCurrentProcessId(),&session)!=0,"session");
    HANDLE token=nullptr;check(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)!=0,"token");
    TOKEN_ELEVATION elevation{};DWORD len=0;bool got=GetTokenInformation(token,TokenElevation,&elevation,sizeof(elevation),&len)!=0;CloseHandle(token);check(got,"TokenElevation");
    std::ostringstream o;o<<"{\"station\":\""<<ascii(station)<<"\",\"desktop\":\""<<ascii(desktop)
        <<"\",\"pid\":"<<GetCurrentProcessId()<<",\"session\":"<<session
        <<",\"visible\":true,\"inheritable\":"<<(flags.fInherit?"true":"false")
        <<",\"token_elevated\":"<<(elevation.TokenIsElevated?"true":"false")<<"}";return o.str();
}
static std::wstring quote(const std::wstring& s){return L"\""+s+L"\"";}
int wmain(int argc,wchar_t** argv) {
    if(argc!=6||GetEnvironmentVariableW(L"AUTO_S_FIXTURE",nullptr,0)==0||GetEnvironmentVariableW(L"GITHUB_ACTIONS",nullptr,0)==0)return 9;
    const std::wstring mode=argv[1],s=argv[3],d=argv[4];const fs::path root=argv[2];const std::wstring decoy=argv[5];bool descendant=mode==L"descendant";
    if(!descendant&&mode!=L"child")return 8;
    try {
        publish(root/(mode+L"-entered.txt"),"native wmain entered");
        publish(root/(descendant?L"descendant.json":L"child.json"),identity(s,d));
        if(!descendant){
            wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);check(n>0&&n<32768,"module path");
            std::wstring cmd=quote(exe)+L" descendant "+quote(root.wstring())+L" "+quote(s)+L" "+quote(d)+L" "+quote(decoy);
            STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
            // Intentionally unspecified lpDesktop: trusted descendant inherits connection.
            check(CreateProcessW(exe,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,root.c_str(),&si,&pi)!=0,"descendant launch");
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
            publish(root/L"descendant-spawn.json","{\"pid\":"+std::to_string(pi.dwProcessId)+"}");
        }
        ULONGLONG start=GetTickCount64();
        while(GetTickCount64()-start<25000){
            if(descendant&&fs::exists(root/L"decoy.flag")&&!fs::exists(root/L"decoy-result.json")){
                check(decoy.rfind(L"S2Decoy_",0)==0&&decoy!=d,"decoy name");
                SetLastError(0);
                HDESK h=OpenDesktopW(decoy.c_str(),0,FALSE,DESKTOP_READOBJECTS|DESKTOP_CREATEWINDOW|DESKTOP_WRITEOBJECTS);
                DWORD openError=GetLastError(),attachError=0;bool attached=false;
                if(h){
                    check(objname(h)==decoy,"wrong decoy handle");
                    SetLastError(0);attached=SetThreadDesktop(h)!=0;attachError=GetLastError();
                    // Never attach to input desktop; decoy is private and no windows are created here.
                    if(!attached)CloseDesktop(h);
                }
                std::ostringstream o;o<<"{\"opened\":"<<(h?"true":"false")<<",\"open_error\":"<<openError
                    <<",\"attached\":"<<(attached?"true":"false")<<",\"attach_error\":"<<attachError<<"}";
                publish(root/L"decoy-result.json",o.str());
            }
            if(!descendant&&fs::exists(root/L"show.flag")){
                identity(s,d); // Revalidate immediately before intentional UI attempt.
                HWND hwnd=CreateWindowExW(0,L"STATIC",L"AUTO-S private fixture",WS_VISIBLE|WS_CAPTION,
                    0,0,120,60,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
                check(hwnd!=nullptr,"CreateWindowExW private");
                publish(root/L"child-window.json","{\"pid\":"+std::to_string(GetCurrentProcessId())+
                    ",\"hwnd\":"+std::to_string(reinterpret_cast<uintptr_t>(hwnd))+"}");
                while(GetTickCount64()-start<25000)Sleep(20);
                return 0;
            }Sleep(25);
        }
        throw std::runtime_error("fixture deadline");
    }catch(const std::exception& e){
        // Fixed diagnostic text only; sanitize JSON escape delimiters.
        std::string msg=e.what();for(char& c:msg)if(c=='"'||c=='\\'||c<' ')c=' ';
        try{publish(root/(mode+L"-error.json"),"{\"error\":\""+msg+"\"}");}catch(...){}
        return 2;
    }
}
