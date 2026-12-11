// Only invoked on the trusted local fixed Saved/GP050 path. Windows support
// deliberately scoped; fail closed on other platforms. No file write.
#pragma once
#include "J3DeveloperGrants32.h"
#include <filesystem>
#include <string>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#pragma push_macro("near")
#pragma push_macro("far")
#if defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#else
#include <windows.h>
#endif
// Do not leak WinSDK legacy pointer qualifiers into traversal headers.
#pragma pop_macro("far")
#pragma pop_macro("near")
#endif
namespace d32::terrain::j3::developer {
inline std::optional<std::string> readGrantFile(const std::filesystem::path& path){
#if defined(_WIN32)
    if(!path.is_absolute()||path.filename()!=L"DeveloperGrants.json"||path.parent_path().filename()!=L"GP050")return {};
    // Same no-reparse policy as the existing isolated sandbox. Re-check
    // all path components and inspect the actual opened handle too.
    for(auto p=path;;p=p.parent_path()){
        const DWORD attr=::GetFileAttributesW(p.c_str());
        if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return {};
        if(p==p.parent_path())break;
        if(p.parent_path().empty())return {};
    }
    const HANDLE raw=::CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
                                OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(raw==INVALID_HANDLE_VALUE)return {};
    struct Guard{HANDLE h;~Guard(){::CloseHandle(h);}} guard{raw};
    BY_HANDLE_FILE_INFORMATION info{};LARGE_INTEGER size{};
    if(::GetFileType(raw)!=FILE_TYPE_DISK||!::GetFileInformationByHandle(raw,&info)||
       (info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))||
       !::GetFileSizeEx(raw,&size)||size.QuadPart<=0||size.QuadPart>MaxDeveloperGrantFileBytes)return {};
    std::string bytes(size_t(size.QuadPart),'\0');
    DWORD got=0;
    if(!::ReadFile(raw,bytes.data(),DWORD(bytes.size()),&got,nullptr)||got!=bytes.size())return {};
    char trailing=0;got=0;
    if(!::ReadFile(raw,&trailing,1,&got,nullptr)||got!=0)return {};
    return bytes;
#else
    (void)path;return {};
#endif
}
}
