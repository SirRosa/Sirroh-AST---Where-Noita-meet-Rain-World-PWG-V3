// No CRT, no static USER32/ADVAPI32 imports. Fixed hosted diagnostic only.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static void log(const char* p,const void* bytes,DWORD count) {
    HANDLE h=CreateFileA(p,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)ExitProcess(90);
    DWORD written=0;
    if(!WriteFile(h,bytes,count,&written,nullptr)||written!=count)ExitProcess(91);
    FlushFileBuffers(h);CloseHandle(h);
}
static void number(const char* p,DWORD n) {
    char v[8];const char* digits="0123456789ABCDEF";
    for(int i=7;i>=0;--i){v[i]=digits[n&15];n>>=4;} log(p,v,8);
}
static void objname(BOOL (WINAPI *info)(HANDLE,int,PVOID,DWORD,LPDWORD),HANDLE h,const char* file) {
    wchar_t b[256];DWORD n=0;SetLastError(0);
    BOOL result=info(h,2,b,sizeof(b),&n);DWORD err=GetLastError();
    if(result&&n>0&&n<=sizeof(b))log(file,b,n);
    else number(file,err);
}
extern "C" void WINAPI probe_entry() {
    wchar_t b[8];if(GetEnvironmentVariableW(L"AUTO_S_FIXTURE",b,8)!=1||b[0]!=L'1')ExitProcess(99);
    log("kernel-entry.txt","ENTRY",5);
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    log("before-user32.txt","LOAD",4);
    SetLastError(0);HMODULE lib=LoadLibraryW(L"user32.dll");DWORD err=GetLastError();
    number("load-user32-result.txt",lib?1:0);number("load-user32-error.txt",err);
    if(!lib)ExitProcess(20);
    auto station=reinterpret_cast<HWINSTA(WINAPI*)()>(GetProcAddress(lib,"GetProcessWindowStation"));
    auto desktop=reinterpret_cast<HDESK(WINAPI*)(DWORD)>(GetProcAddress(lib,"GetThreadDesktop"));
    auto info=reinterpret_cast<BOOL(WINAPI*)(HANDLE,int,PVOID,DWORD,LPDWORD)>(GetProcAddress(lib,"GetUserObjectInformationW"));
    auto dw=reinterpret_cast<HWND(WINAPI*)()>(GetProcAddress(lib,"GetDesktopWindow"));
    if(!station||!desktop||!info||!dw)ExitProcess(21);
    log("before-user-query.txt","QUERY",5);SetLastError(0);
    HWND h=dw();err=GetLastError();number("desktop-window-result.txt",h?1:0);number("desktop-window-error.txt",err);
    auto ws=station();auto ds=desktop(GetCurrentThreadId());
    if(!ws||!ds)ExitProcess(22);
    objname(info,ws,"actual-station.bin");objname(info,ds,"actual-desktop.bin");
    USEROBJECTFLAGS f;DWORD n=0;SetLastError(0);
    BOOL r=info(ws,1,&f,sizeof(f),&n);err=GetLastError();
    number("station-flags-result.txt",r);number("station-flags-error.txt",err);
    if(r)number("station-flags.txt",f.dwFlags);
    ExitProcess(r&&h?0:23);
}
