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
    const auto partition=select(L"R:",guid,L"12345",true);
    assert(partition&&partition->sharedPartition&&!selected->sharedPartition);++checks;
    // Inert extents, same physical disk as C/D, no actual device queries.
    const uint64_t MiB=1024ull*1024;
    Facts part=good;
    part.disk=0;part.selected={0,601*MiB,512*MiB};part.c={0,1*MiB,200*MiB};part.d={0,201*MiB,400*MiB};
    part.diskId={0x12345678,0x1234,0x5678,{0xab,0xcd,1,2,3,4,5,6}};
    part.partitionId={0x87654321,0x4321,0x8765,{0xab,0xcd,6,5,4,3,2,1}};
    part.gptBasic=part.layoutDisjoint=part.rawProtected=true;part.capacity=500*MiB;part.available=490*MiB;
    assert(accepts(*partition,part)&&unchanged(part,part));++checks;
    assert(partitionBinding(part)=="12345678-1234-5678-abcd-010203040506 87654321-4321-8765-abcd-060504030201 630194176 536870912\n");++checks;
    auto denyPartition=[&](auto change){auto f=part;change(f);assert(!accepts(*partition,f));++checks;};
    denyPartition([](auto& f){f.selected=f.d;});
    denyPartition([](auto& f){f.selected=f.c;});
    denyPartition([](auto& f){f.selected.offset--;});
    denyPartition([](auto& f){f.c.offset=f.d.offset;});
    denyPartition([](auto& f){f.selected.length=0;});
    denyPartition([](auto& f){f.selected.offset=uint64_t(INT64_MAX)-1;});
    denyPartition([](auto& f){f.selected.disk=f.disk=9;});
    denyPartition([](auto& f){f.gptBasic=false;});
    denyPartition([](auto& f){f.layoutDisjoint=false;});
    denyPartition([](auto& f){f.rawProtected=false;});
    denyPartition([](auto& f){f.partitionId=GUID{};});
    denyPartition([](auto& f){f.diskId=GUID{};});
    denyPartition([](auto& f){f.capacity=MinTestVolumeBytes-1;});
    denyPartition([](auto& f){f.capacity=f.selected.length+1;});
    denyPartition([](auto& f){f.available=MinTestFreeBytes-1;});
    denyPartition([](auto& f){f.available=f.capacity+1;});
    denyPartition([](auto& f){f.rootAcl=false;});
    denyPartition([](auto& f){f.noReparse=false;});
    denyPartition([](auto& f){f.physicalDisk=false;});
    auto changed=part;changed.available-=MiB;assert(unchanged(part,changed)&&accepts(*partition,changed));++checks;
    changed=part;changed.selected.offset+=MiB;
    assert(!unchanged(part,changed)&&partitionBinding(part)!=partitionBinding(changed));++checks;
    changed=part;changed.partitionId.Data1++;
    assert(!unchanged(part,changed)&&partitionBinding(part)!=partitionBinding(changed));++checks;
    changed=part;changed.diskId.Data1++;
    assert(!unchanged(part,changed)&&partitionBinding(part)!=partitionBinding(changed));++checks;
    changed=part;changed.d.length-=MiB;assert(!unchanged(part,changed));++checks;
    // Layout parser itself: exact GPT basic data partition, no overlap with
    // any other entry, no truncated result, no substituted partition IDs.
    constexpr size_t layoutBytes=offsetof(DRIVE_LAYOUT_INFORMATION_EX,PartitionEntry)+4*sizeof(PARTITION_INFORMATION_EX);
    alignas(DRIVE_LAYOUT_INFORMATION_EX) unsigned char storage[layoutBytes]{};
    auto& layout=*reinterpret_cast<DRIVE_LAYOUT_INFORMATION_EX*>(storage);
    layout.PartitionStyle=PARTITION_STYLE_GPT;layout.PartitionCount=3;layout.Gpt.DiskId=part.diskId;
    layout.Gpt.StartingUsableOffset.QuadPart=MiB;layout.Gpt.UsableLength.QuadPart=2047*MiB;
    const GUID basic{0xebd0a0a2,0xb9e5,0x4433,{0x87,0xc0,0x68,0xb6,0xb7,0x26,0x99,0xc7}};
    auto make=[&](unsigned i,Extent e,GUID id){
        auto& p=layout.PartitionEntry[i];p.PartitionStyle=PARTITION_STYLE_GPT;p.PartitionNumber=i+1;
        p.StartingOffset.QuadPart=e.offset;p.PartitionLength.QuadPart=e.length;p.Gpt.PartitionType=basic;p.Gpt.PartitionId=id;
    };
    GUID cId=part.partitionId;cId.Data1+=1;
    GUID dId=part.partitionId;dId.Data1+=2;
    make(0,part.c,cId);make(1,part.d,dId);make(2,part.selected,part.partitionId);
    auto result=part;result.gptBasic=result.layoutDisjoint=false;result.diskId=result.partitionId=GUID{};
    assert(matchLayout(result,layout,layoutBytes)&&result.gptBasic&&result.layoutDisjoint&&
           InlineIsEqualGUID(result.partitionId,part.partitionId)&&InlineIsEqualGUID(result.diskId,part.diskId));++checks;
    assert(!matchLayout(result,layout,offsetof(DRIVE_LAYOUT_INFORMATION_EX,PartitionEntry)));++checks;
    layout.PartitionCount=4;GUID extraId=part.partitionId;extraId.Data1+=3;
    make(3,{0,part.selected.offset+MiB,MiB},extraId);
    assert(!matchLayout(result,layout,layoutBytes));++checks;
    make(3,{0,part.selected.offset+part.selected.length,MiB},part.partitionId);
    assert(!matchLayout(result,layout,layoutBytes));++checks;
    layout.PartitionCount=3;layout.PartitionEntry[2].Gpt.PartitionType=GUID{};
    assert(!matchLayout(result,layout,layoutBytes));++checks;
    layout.PartitionEntry[2].Gpt.PartitionType=basic;
    layout.PartitionEntry[2].Gpt.Attributes=0x1000000000000000ull;
    assert(!matchLayout(result,layout,layoutBytes));++checks;
    layout.PartitionEntry[2].Gpt.Attributes=0;
    layout.PartitionEntry[1].PartitionLength.QuadPart-=MiB;
    assert(!matchLayout(result,layout,layoutBytes));++checks;
    layout.PartitionEntry[1].PartitionLength.QuadPart+=MiB;
    layout.PartitionStyle=PARTITION_STYLE_MBR;
    assert(!matchLayout(result,layout,layoutBytes));++checks;
    std::cout<<"R4_TEST_VOLUME_MODEL_PASS checks="<<checks<<" inert_metadata=1 mounts=0 actual_SCM=NOT_RUN\n";
}
