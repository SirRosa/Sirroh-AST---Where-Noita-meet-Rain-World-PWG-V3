#pragma once
// Explicit dedicated physical GPT partition. No mount, ACL or storage mutation.
#include <cstdint>
#include <limits>
#include <cstdio>
#include <cstddef>
#include <windows.h>
#include <initguid.h>
#include <winioctl.h>
#include <string>
#include <string_view>
#include <cwchar>
#include <optional>
#include <vector>
#include <atomic>
#include <filesystem>
#include <iterator>
#include <charconv>
namespace r4volume {
inline constexpr wchar_t DefaultRoot[]=L"C:/ProgramData/PWG-R4";
inline constexpr wchar_t ExeName[]=L"R4SupervisorHost.exe";
inline bool hex(wchar_t c){return (c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')||(c>=L'A'&&c<=L'F');}
inline bool eq(std::wstring_view a,std::wstring_view b){
    return a.size()==b.size()&&_wcsnicmp(a.data(),b.data(),a.size())==0;
}
inline bool validGuid(std::wstring_view s){
    // Full canonical mount-manager volume name; no extra path or ADS.
    if(s.size()!=49||s.substr(0,11)!=L"\\\\?\\Volume{"||s[47]!=L'}'||s[48]!=L'\\')return false;
    bool nonzero=false;
    for(size_t i=11;i<47;++i){
        if(i==19||i==24||i==29||i==34){if(s[i]!=L'-')return false;}
        else{if(!hex(s[i]))return false;nonzero|=s[i]!=L'0';}
    }
    return nonzero;
}
struct Selection {
    std::wstring drive,guid;
    DWORD serial=0;
    bool sharedPartition=false;
    std::filesystem::path volumeRoot()const{return std::filesystem::path(drive+L"\\");}
    std::filesystem::path root()const{return volumeRoot()/L"PWG-R4";}
    std::filesystem::path store()const{return root()/L"R4-Trust";}
    std::filesystem::path exe()const{return root()/ExeName;}
    std::filesystem::path guidVolumeRoot()const{return std::filesystem::path(guid.substr(0,guid.size()-1));}
    std::filesystem::path guidRoot()const{return std::filesystem::path(guid+L"PWG-R4");}
    std::filesystem::path guidStore()const{return guidRoot()/L"R4-Trust";}
    std::filesystem::path guidExe()const{return guidRoot()/ExeName;}
};
inline std::optional<Selection> select(std::wstring_view drive,std::wstring_view guid,std::wstring_view serial,bool sharedPartition=false){
    // Explicit, single uppercase letter and canonical GUID. C/D never qualify.
    if(drive.size()!=2||drive[0]<L'A'||drive[0]>L'Z'||drive[0]==L'C'||drive[0]==L'D'||drive[1]!=L':'||!validGuid(guid))return {};
    std::string ascii;
    for(auto c:serial){if(c<L'0'||c>L'9')return {};ascii.push_back(char(c));}
    DWORD value=0;
    auto parsed=std::from_chars(ascii.data(),ascii.data()+ascii.size(),value);
    if(parsed.ec!=std::errc{}||parsed.ptr!=ascii.data()+ascii.size()||std::to_wstring(value)!=serial)return {};
    return Selection{std::wstring(drive),std::wstring(guid),value,sharedPartition};
}
struct Extent {
    DWORD disk=0;
    uint64_t offset=0,length=0;
    bool operator==(const Extent&)const=default;
};
inline bool validExtent(const Extent& e){
    return e.offset>0&&e.length>0&&e.offset<=uint64_t(INT64_MAX)&&e.length<=uint64_t(INT64_MAX)-e.offset;
}
inline bool disjoint(const Extent& a,const Extent& b){
    return validExtent(a)&&validExtent(b)&&(a.disk!=b.disk||a.offset+a.length<=b.offset||b.offset+b.length<=a.offset);
}
inline bool distinctPartition(const Extent& selected,const Extent& c,const Extent& d){
    return disjoint(selected,c)&&disjoint(selected,d)&&disjoint(c,d);
}
struct Facts {
    std::wstring guid,driveTarget,guidTarget,soleMount,fs;
    DWORD serial=0,disk=0;
    bool fixed=false,physicalDisk=false,independent=false,rootAcl=false,noReparse=false;
    Extent selected{},c{},d{};
    GUID partitionId{},diskId{};
    bool gptBasic=false,layoutDisjoint=false,rawProtected=false;
    uint64_t capacity=0,available=0;

};
inline bool allowBus(STORAGE_BUS_TYPE b){
    // Fail closed on virtual/file-backed, RAID, USB, Spaces, iSCSI, unknown.
    return b==BusTypeAta||b==BusTypeSata||b==BusTypeSas||b==BusTypeNvme;
}
inline bool directTarget(std::wstring_view v){
    constexpr std::wstring_view prefix=L"\\Device\\HarddiskVolume";
    if(v.size()<=prefix.size()||!eq(v.substr(0,prefix.size()),prefix))return false;
    for(auto c:v.substr(prefix.size()))if(c<L'0'||c>L'9')return false;
    return true;
}
inline bool nonzeroGuid(const GUID& id){return !InlineIsEqualGUID(id,GUID{});}
inline constexpr uint64_t MinTestVolumeBytes=256ull*1024*1024;
inline constexpr uint64_t MinTestFreeBytes=16ull*1024*1024;
inline bool accepts(const Selection& s,const Facts& f){
    const bool common=eq(s.guid,f.guid)&&directTarget(f.driveTarget)&&eq(f.driveTarget,f.guidTarget)&&
        eq(f.soleMount,s.drive+L"\\")&&eq(f.fs,L"NTFS")&&
        s.serial==f.serial&&f.fixed&&f.physicalDisk&&f.independent&&f.rootAcl&&f.noReparse;
    if(!common||!s.sharedPartition)return common;
    return f.disk==f.selected.disk&&(f.disk==f.c.disk||f.disk==f.d.disk)&&distinctPartition(f.selected,f.c,f.d)&&f.gptBasic&&f.layoutDisjoint&&f.rawProtected&&
        nonzeroGuid(f.partitionId)&&nonzeroGuid(f.diskId)&&f.capacity>=MinTestVolumeBytes&&f.capacity<=f.selected.length&&f.available>=MinTestFreeBytes&&f.available<=f.capacity;
}
inline bool unchanged(const Facts& a,const Facts& b){
    return eq(a.guid,b.guid)&&eq(a.driveTarget,b.driveTarget)&&eq(a.guidTarget,b.guidTarget)&&
        eq(a.soleMount,b.soleMount)&&eq(a.fs,b.fs)&&a.serial==b.serial&&a.disk==b.disk&&
        a.selected==b.selected&&a.c==b.c&&a.d==b.d&&a.capacity==b.capacity&&
        InlineIsEqualGUID(a.partitionId,b.partitionId)&&InlineIsEqualGUID(a.diskId,b.diskId);
}
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h):value(h){}
    ~Handle(){if(valid())::CloseHandle(value);}
    Handle(const Handle&)=delete;Handle& operator=(const Handle&)=delete;
    bool valid()const{return value!=INVALID_HANDLE_VALUE&&value!=nullptr;}
};
inline std::optional<std::wstring> target(const std::wstring& name){
    wchar_t b[4096]{};
    DWORD n=::QueryDosDeviceW(name.c_str(),b,DWORD(std::size(b)));
    // No stacked aliases, and only a direct native volume device.
    if(!n||!b[0]||std::wcslen(b)+1>=n||b[std::wcslen(b)+1]!=0)return {};
    std::wstring v(b);
    if(!directTarget(v))return {};
    return v;
}
inline std::optional<std::wstring> mappedGuid(const std::wstring& root){
    wchar_t b[128]{};
    if(!::GetVolumeNameForVolumeMountPointW(root.c_str(),b,DWORD(std::size(b)))||!validGuid(b))return {};
    return std::wstring(b);
}
inline std::optional<Extent> volumeExtent(const std::wstring& guid){
    if(!validGuid(guid))return {};
    const auto device=guid.substr(0,guid.size()-1);
    Handle volume(::CreateFileW(device.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr));
    VOLUME_DISK_EXTENTS e{};DWORD bytes=0;
    if(!volume.valid()||!::DeviceIoControl(volume.value,IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,nullptr,0,&e,sizeof(e),&bytes,nullptr)||
       bytes<sizeof(e)||e.NumberOfDiskExtents!=1||e.Extents[0].ExtentLength.QuadPart<=0)return {};
    if(e.Extents[0].StartingOffset.QuadPart<=0)return {};
    Extent result{e.Extents[0].DiskNumber,uint64_t(e.Extents[0].StartingOffset.QuadPart),uint64_t(e.Extents[0].ExtentLength.QuadPart)};
    return validExtent(result)?std::optional<Extent>(result):std::nullopt;
}
inline bool physicalDisk(DWORD disk){
    const auto name=L"\\\\.\\PhysicalDrive"+std::to_wstring(disk);
    Handle h(::CreateFileW(name.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
    STORAGE_PROPERTY_QUERY query{};query.PropertyId=StorageDeviceProperty;query.QueryType=PropertyStandardQuery;
    alignas(STORAGE_DEVICE_DESCRIPTOR) unsigned char b[4096]{};DWORD n=0;
    if(!h.valid()||!::DeviceIoControl(h.value,IOCTL_STORAGE_QUERY_PROPERTY,&query,sizeof(query),b,sizeof(b),&n,nullptr)||
        n<sizeof(STORAGE_DEVICE_DESCRIPTOR))return false;
    const auto* desc=reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(b);
    return desc->Size>=sizeof(STORAGE_DEVICE_DESCRIPTOR)&&desc->Size<=n&&!desc->RemovableMedia&&allowBus(desc->BusType);
}
// The exact single volume extent must be an ordinary GPT basic-data
// partition, and not overlap ANY other partition in the actual disk layout.
inline bool matchLayout(Facts& f,const DRIVE_LAYOUT_INFORMATION_EX& layout,size_t bytes){
    constexpr size_t base=offsetof(DRIVE_LAYOUT_INFORMATION_EX,PartitionEntry);
    if(bytes<base||layout.PartitionStyle!=PARTITION_STYLE_GPT||
       layout.PartitionCount==0||layout.PartitionCount>(bytes-base)/sizeof(PARTITION_INFORMATION_EX)||
       !nonzeroGuid(layout.Gpt.DiskId))return false;
    constexpr GUID basic{0xebd0a0a2,0xb9e5,0x4433,{0x87,0xc0,0x68,0xb6,0xb7,0x26,0x99,0xc7}};
    if(layout.Gpt.StartingUsableOffset.QuadPart<=0||layout.Gpt.UsableLength.QuadPart<=0)return false;
    const Extent usable{f.selected.disk,uint64_t(layout.Gpt.StartingUsableOffset.QuadPart),uint64_t(layout.Gpt.UsableLength.QuadPart)};
    if(!validExtent(usable))return false;
    unsigned matches=0,cMatches=0,dMatches=0;
    for(DWORD i=0;i<layout.PartitionCount;++i){
        const auto& p=layout.PartitionEntry[i];
        if(p.PartitionStyle!=PARTITION_STYLE_GPT||p.StartingOffset.QuadPart<=0||p.PartitionLength.QuadPart<=0||
           !nonzeroGuid(p.Gpt.PartitionId))return false;
        Extent e{f.selected.disk,uint64_t(p.StartingOffset.QuadPart),uint64_t(p.PartitionLength.QuadPart)};
        if(!validExtent(e)||e.offset<usable.offset||e.offset+e.length>usable.offset+usable.length)return false;
        if(e==f.c)++cMatches;
        if(e==f.d)++dMatches;
        if(e==f.selected){
            if(++matches!=1||!InlineIsEqualGUID(p.Gpt.PartitionType,basic)||p.PartitionNumber==0||
               (p.Gpt.Attributes&0x1000000000000000ull))return false;
            f.partitionId=p.Gpt.PartitionId;
        }else if(!disjoint(e,f.selected))return false;
    }
    if(matches!=1||(f.c.disk==f.selected.disk&&cMatches!=1)||(f.d.disk==f.selected.disk&&dMatches!=1))return false;
    for(DWORD i=0;i<layout.PartitionCount;++i){
        const auto& p=layout.PartitionEntry[i];
        if(InlineIsEqualGUID(p.Gpt.PartitionId,f.partitionId)&&
           (uint64_t(p.StartingOffset.QuadPart)!=f.selected.offset||uint64_t(p.PartitionLength.QuadPart)!=f.selected.length))return false;
    }
    f.diskId=layout.Gpt.DiskId;f.gptBasic=true;f.layoutDisjoint=true;
    return true;
}
inline std::string guidText(const GUID& g){
    char b[37]{};
    const int n=std::snprintf(b,sizeof(b),"%08lx-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
        static_cast<unsigned long>(g.Data1),unsigned(g.Data2),unsigned(g.Data3),unsigned(g.Data4[0]),unsigned(g.Data4[1]),
        unsigned(g.Data4[2]),unsigned(g.Data4[3]),unsigned(g.Data4[4]),unsigned(g.Data4[5]),unsigned(g.Data4[6]),unsigned(g.Data4[7]));
    return n==36?std::string(b):std::string{};
}
inline std::string partitionBinding(const Facts& f){
    return guidText(f.diskId)+" "+guidText(f.partitionId)+" "+std::to_string(f.selected.offset)+" "+std::to_string(f.selected.length)+"\n";
}
inline bool readLayout(Facts& f){
    const auto name=L"\\\\.\\PhysicalDrive"+std::to_wstring(f.selected.disk);
    Handle h(::CreateFileW(name.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
    // Bounded, read-only IOCTL. Insufficient/unknown metadata denies.
    std::vector<uint64_t> buf(8192);DWORD n=0;
    if(!h.valid()||!::DeviceIoControl(h.value,IOCTL_DISK_GET_DRIVE_LAYOUT_EX,nullptr,0,buf.data(),DWORD(buf.size()*sizeof(uint64_t)),&n,nullptr))return false;
    return matchLayout(f,*reinterpret_cast<const DRIVE_LAYOUT_INFORMATION_EX*>(buf.data()),n);
}
inline std::optional<Facts> observe(const Selection& s,bool rootAcl,bool noReparse){
    Facts f;const auto root=s.drive+L"\\";
    auto guid=mappedGuid(root);if(!guid||!eq(*guid,s.guid))return {};
    f.guid=*guid;
    auto d=target(s.drive),g=target(s.guid.substr(4,s.guid.size()-5));
    if(!d||!g)return {};
    f.driveTarget=*d;f.guidTarget=*g;
    wchar_t mounts[512]{};DWORD count=0;
    if(!::GetVolumePathNamesForVolumeNameW(s.guid.c_str(),mounts,DWORD(std::size(mounts)),&count)||
       count<2||count>std::size(mounts)||std::wcslen(mounts)+2!=count)return {};
    f.soleMount=mounts;f.fixed=::GetDriveTypeW(root.c_str())==DRIVE_FIXED;
    wchar_t fs[64]{};DWORD flags=0;
    if(!::GetVolumeInformationW(root.c_str(),nullptr,0,&f.serial,nullptr,&flags,fs,DWORD(std::size(fs))))return {};
    f.fs=fs;
    if(!(flags&FILE_PERSISTENT_ACLS))return {};
    auto extent=volumeExtent(s.guid);if(!extent)return {};
    f.selected=*extent;f.disk=extent->disk;f.physicalDisk=physicalDisk(f.disk);
    auto c=mappedGuid(L"C:\\"),dvol=mappedGuid(L"D:\\");
    if(!c||!dvol||eq(*c,s.guid)||eq(*dvol,s.guid))return {};
    auto ce=volumeExtent(*c),de=volumeExtent(*dvol);
    if(!ce||!de)return {};
    if(s.sharedPartition){
        f.c=*ce;f.d=*de;
        f.independent=distinctPartition(f.selected,f.c,f.d);
        if(!f.independent||!f.physicalDisk||!readLayout(f))return {};
        ULARGE_INTEGER available{},total{},free{};
        if(!::GetDiskFreeSpaceExW(s.guid.c_str(),&available,&total,&free))return {};
        f.capacity=total.QuadPart;f.available=available.QuadPart;
    }else{
        // Preserve the original separate-physical-device contract.
        f.independent=f.disk!=ce->disk&&f.disk!=de->disk;
    }
    f.rootAcl=rootAcl;f.noReparse=noReparse;
    return f;
}
// Existing paths must resolve to the exact GUID and exact relative path,
// never a junction, alternate spelling, SUBST or other volume.
inline bool exactPath(const Selection& s,const std::filesystem::path& path){
    Handle h(::CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
    if(!h.valid())return false;
    BY_HANDLE_FILE_INFORMATION info{};
    if(!::GetFileInformationByHandle(h.value,&info)||(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return false;
    if(!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&info.nNumberOfLinks!=1)return false;
    wchar_t final[32768]{};DWORD n=::GetFinalPathNameByHandleW(h.value,final,DWORD(std::size(final)),FILE_NAME_NORMALIZED|VOLUME_NAME_GUID);
    if(!n||n>=std::size(final))return false;
    const auto input=path.wstring();
    if(input.size()>=s.guid.size()&&eq(std::wstring_view(input).substr(0,s.guid.size()),s.guid))
        return eq(final,input);
    const auto rel=path.lexically_relative(s.volumeRoot()).wstring();
    const auto expected=rel==L"."?s.guid:s.guid+rel;
    return eq(final,expected);
}
inline std::optional<std::filesystem::path> modulePath(){
    wchar_t b[32768]{};DWORD n=::GetModuleFileNameW(nullptr,b,DWORD(std::size(b)));
    if(!n||n>=std::size(b))return {};
    return std::filesystem::path(b);
}
} // namespace r4volume
