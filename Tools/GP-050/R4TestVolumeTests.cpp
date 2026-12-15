#include "WorldField/Persistence/F5DurableRotationSupervisor.h"
#include "R4TestVolume.h"
#include <cassert>
#include <iostream>
using namespace r4volume;
int main(){
    const std::wstring guid=L"\\\\?\\Volume{12345678-1234-1234-abcd-123456789abc}\\";
    const std::wstring other=L"\\\\?\\Volume{87654321-1234-1234-abcd-123456789abc}\\";
    const auto selected=select(L"R:",guid,L"12345");
    assert(selected);
    assert(selected->root()==std::filesystem::path(L"R:\\PWG-R4"));
    assert(selected->store()==std::filesystem::path(L"R:\\PWG-R4\\R4-Trust"));
    assert(selected->exe()==std::filesystem::path(L"R:\\PWG-R4\\R4SupervisorHost.exe"));
    assert(std::filesystem::path(DefaultRoot)==std::filesystem::path(L"C:/ProgramData/PWG-R4"));
    unsigned checks=5;
    namespace Q=pwg::field::a2::f5;
    auto leaf=selected->guidStore()/L"1.pins";
    auto chain=Q::GuidVolumePhysicalChain(leaf,selected->guidVolumeRoot());
    assert(chain&&chain->size()==4&&(*chain)[0]==leaf&&(*chain)[1]==selected->guidStore()&&
           (*chain)[2]==selected->guidRoot()&&(*chain)[3]==std::filesystem::path(guid));++checks;
    assert(!Q::GuidVolumePhysicalChain(selected->store(),selected->guidVolumeRoot()));++checks;
    assert(!Q::GuidVolumePhysicalChain(std::filesystem::path(other+L"PWG-R4\\R4-Trust"),selected->guidVolumeRoot()));++checks;
    assert(!Q::GuidVolumePhysicalChain(selected->guidStore()/L"..",selected->guidVolumeRoot()));++checks;
    assert(!Q::GuidVolumePhysicalChain(leaf,std::filesystem::path(L"\\\\?\\")));++checks;
    bool called=false;
    assert(!Q::SafeGuidVolumePhysical(leaf,[&](const auto&){called=true;return false;},selected->guidVolumeRoot())&&called);++checks;
    auto denySelect=[&](auto drive,auto id,auto serial){assert(!select(drive,id,serial));++checks;};
    denySelect(L"C:",guid,L"12345");denySelect(L"D:",guid,L"12345");
    denySelect(L"R:\\",guid,L"12345");denySelect(L"r:",guid,L"12345");
    denySelect(L"R:",L"not-guid",L"12345");denySelect(L"R:",guid+L"child",L"12345");
    denySelect(L"R:",L"\\\\?\\Volume{00000000-0000-0000-0000-000000000000}\\",L"12345");
    denySelect(L"R:",guid,L"-1");denySelect(L"R:",guid,L"4294967296");
    denySelect(L"R:",guid,L"012345");denySelect(L"R:",guid,L"");
    const Facts good{guid,L"\\Device\\HarddiskVolume12",L"\\Device\\HarddiskVolume12",L"R:\\",L"NTFS",12345,7,true,true,true,true,true};
    assert(accepts(*selected,good)&&unchanged(good,good));++checks;
    auto deny=[&](auto change){auto f=good;change(f);assert(!accepts(*selected,f));++checks;};
    deny([&](auto& f){f.guid=other;});
    deny([](auto& f){f.driveTarget=L"\\??\\D:\\folder";});
    deny([](auto& f){f.guidTarget=L"\\Device\\HarddiskVolume13";});
    deny([](auto& f){f.driveTarget=f.guidTarget=L"\\??\\D:\\folder";});
    deny([](auto& f){f.soleMount=L"S:\\";});
    deny([](auto& f){f.soleMount=L"R:\\other\\";});
    deny([](auto& f){f.fs=L"ReFS";});
    deny([](auto& f){f.fs=L"FAT32";});
    deny([](auto& f){f.serial++;});
    deny([](auto& f){f.fixed=false;});
    deny([](auto& f){f.physicalDisk=false;});
    deny([](auto& f){f.independent=false;});
    deny([](auto& f){f.rootAcl=false;});
    deny([](auto& f){f.noReparse=false;});
    auto remap=good;remap.driveTarget=remap.guidTarget=L"\\Device\\HarddiskVolume13";
    assert(accepts(*selected,remap)&&!unchanged(good,remap));++checks;
    remap=good;remap.disk++;assert(!unchanged(good,remap));++checks;
    for(auto b:{BusTypeAta,BusTypeSata,BusTypeSas,BusTypeNvme}){assert(allowBus(b));++checks;}
    for(auto b:{BusTypeUnknown,BusTypeVirtual,BusTypeFileBackedVirtual,BusTypeUsb,BusTypeSpaces,BusTypeRAID,BusTypeiScsi,BusTypeScsi}){assert(!allowBus(b));++checks;}
    std::cout<<"R4_TEST_VOLUME_MODEL_PASS checks="<<checks<<" inert_metadata=1 mounts=0 actual_SCM=NOT_RUN\n";
}
