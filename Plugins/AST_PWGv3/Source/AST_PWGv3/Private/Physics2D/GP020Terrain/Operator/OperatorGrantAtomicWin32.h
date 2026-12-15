// Windows same-directory registry publisher for an already authenticated
// operator transaction. Not an authority, path picker, or grant issuer.
// The caller must exclusively own the fresh run's operator namespace.
#pragma once
#include "OperatorGrantIssue32.h"
#include <filesystem>
#include <atomic>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#if defined(PLATFORM_WINDOWS) && PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#else
#include <windows.h>
#endif

namespace pwg::gp050::operator_issue {
namespace fs=std::filesystem;
class WindowsStore final:public Store {
    fs::path target_,lock_;
    HANDLE lockHandle_=INVALID_HANDLE_VALUE;
    static inline std::atomic_uint64_t serial_{0};
    struct Handle {
        HANDLE h=INVALID_HANDLE_VALUE;
        ~Handle(){if(h!=INVALID_HANDLE_VALUE)::CloseHandle(h);}
        void close(){if(h!=INVALID_HANDLE_VALUE){::CloseHandle(h);h=INVALID_HANDLE_VALUE;}}
    };
    static bool ordinary(HANDLE h){
        BY_HANDLE_FILE_INFORMATION i{};
        return h!=INVALID_HANDLE_VALUE&&::GetFileType(h)==FILE_TYPE_DISK&&
            ::GetFileInformationByHandle(h,&i)&&
            !(i.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
    }
    static bool safeDirectory(const fs::path& path){
        if(!path.is_absolute()||path!=path.lexically_normal()||
           ::GetDriveTypeW(path.root_path().c_str())!=DRIVE_FIXED)return false;
        for(auto p=path;;p=p.parent_path()){
            const auto a=::GetFileAttributesW(p.c_str());
            if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||
               (a&FILE_ATTRIBUTE_REPARSE_POINT))return false;
            if(p==p.parent_path())return true;
            if(p.parent_path().empty())return false;
        }
    }
    bool ready()const{
        return lockHandle_!=INVALID_HANDLE_VALUE&&ordinary(lockHandle_)&&
               safeDirectory(target_.parent_path());
    }
public:
    // The target is selected by the trusted adapter, never untrusted argv.
    explicit WindowsStore(fs::path p):target_(std::move(p)),lock_(target_.parent_path()/L".operator-writer.lock"){}
    ~WindowsStore() override{release();}
    WindowsStore(const WindowsStore&)=delete;
    WindowsStore& operator=(const WindowsStore&)=delete;
    bool acquire() override{
        if(lockHandle_!=INVALID_HANDLE_VALUE||!safeDirectory(target_.parent_path())||
           target_.filename().empty()||target_!=target_.lexically_normal())return false;
        // Never open, replace or remove somebody else's lock. The new
        // ordinary lock inherits existing directory permissions.
        lockHandle_=::CreateFileW(lock_.c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,
            CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_DELETE_ON_CLOSE|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(lockHandle_==INVALID_HANDLE_VALUE)return false;
        if(!ready()){release();return false;}
        return true;
    }
    void release() noexcept override{
        if(lockHandle_!=INVALID_HANDLE_VALUE){::CloseHandle(lockHandle_);lockHandle_=INVALID_HANDLE_VALUE;}
    }
    bool read(Bytes& out) override{
        out.reset();
        if(!ready())return false;
        Handle f{::CreateFileW(target_.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,
            OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)};
        if(f.h==INVALID_HANDLE_VALUE)return ::GetLastError()==ERROR_FILE_NOT_FOUND;
        LARGE_INTEGER size{};
        if(!ordinary(f.h)||!::GetFileSizeEx(f.h,&size)||size.QuadPart<=0||
           size.QuadPart>G::MaxDeveloperGrantFileBytes)return false;
        std::string data(static_cast<size_t>(size.QuadPart),'\0');
        DWORD got=0;char extra=0;
        if(!::ReadFile(f.h,data.data(),DWORD(data.size()),&got,nullptr)||got!=data.size()||
           !::ReadFile(f.h,&extra,1,&got,nullptr)||got!=0)return false;
        out=std::move(data);return true;
    }
    Status replaceExact(const Bytes& old,const std::string& next,
                        const std::function<bool()>& stillAuthorized) override{
        if(!ready()||next.empty()||next.size()>G::MaxDeveloperGrantFileBytes)
            return Status::StorageFailure;
        Bytes actual;
        if(!read(actual))return Status::StorageFailure;
        if(actual!=old)return Status::Conflict;
        // Temp created exclusively in the same directory. No output to
        // logs, no backup of registry content, no security descriptor edits.
        const auto temp=target_.parent_path()/(L".operator-pending-"+std::to_wstring(::GetCurrentProcessId())+
            L"-"+std::to_wstring(++serial_)+L".tmp");
        Handle f{::CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
        if(f.h==INVALID_HANDLE_VALUE)return Status::StorageFailure;
        struct Cleanup{fs::path p;bool armed=true;~Cleanup(){if(armed)::DeleteFileW(p.c_str());}} cleanup{temp};
        DWORD written=0;
        if(!ordinary(f.h)||!::WriteFile(f.h,next.data(),DWORD(next.size()),&written,nullptr)||
           written!=next.size()||!::FlushFileBuffers(f.h)){
            f.close();return Status::StorageFailure;
        }
        f.close();
        if(!read(actual))return Status::StorageFailure;
        if(actual!=old)return Status::Conflict;
        if(!stillAuthorized()||!ready())return Status::Stale;
        if(!read(actual))return Status::StorageFailure;
        if(actual!=old)return Status::Conflict;
        // ReplaceFileW preserves the existing file's DACL and attributes;
        // never ignore merge errors or fall back to deletion/recreation.
        // On first publish MoveFileExW MUST NOT replace any existing file.
        const BOOL ok=old?::ReplaceFileW(target_.c_str(),temp.c_str(),nullptr,0,nullptr,nullptr):
                          ::MoveFileExW(temp.c_str(),target_.c_str(),MOVEFILE_WRITE_THROUGH);
        if(!ok)return Status::StorageFailure;
        cleanup.armed=false;
        if(!read(actual)||actual!=Bytes(next))return Status::StorageFailure;
        return Status::Published;
    }
};
}
