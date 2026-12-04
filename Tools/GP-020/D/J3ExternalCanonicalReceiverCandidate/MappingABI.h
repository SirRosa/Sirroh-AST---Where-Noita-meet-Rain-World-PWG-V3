#pragma once
// DEC031 fixed Windows x64 pagefile mapping framing, version 1.
// Same text embedded in the native candidate and included by standalone receiver.
// All integers in immutable byte ranges are LE. No native struct padding/ABI.
namespace pwgj3ipc {
inline constexpr size_t HeaderMax=1024, PayloadMax=1048576, CutoverMax=8192, FooterBytes=72;
inline constexpr size_t BodyMax=HeaderMax+PayloadMax+CutoverMax, RecordMax=BodyMax+FooterBytes;
inline constexpr size_t Page=4096, Control=Page, SlotHeader=64;
inline constexpr size_t Stride=((SlotHeader+BodyMax+Page-1)/Page)*Page, Total=Control+2*Stride;
inline constexpr size_t Prepared=512, ProducerState=516, Invalid=520, ProducerPid=524;
inline constexpr size_t MapId=32, Run=64, Nonce=144, Source=224, Build=264;
inline constexpr size_t State=0, Length=4, Tx=8, Serial=12;
inline constexpr long Empty=0, Writing=1, Ready=2, Unbound=0, Bound=1, Released=2;
inline constexpr char Magic[]="PWGJ3SM1";
static_assert(sizeof(long)==4 && sizeof(void*)==8 && BodyMax==1057792 && RecordMax==1057864);
static_assert(Stride==1060864 && Total==2125824 && Total%Page==0);
static_assert(Prepared%4==0 && ProducerState%4==0 && Invalid%4==0 && ProducerPid%4==0 && State%4==0);
inline uint32_t get(const uint8_t* P,size_t O) noexcept {
    uint32_t V=0; for(unsigned I=0;I<4;++I)V|=uint32_t(P[O+I])<<(8*I);return V;
}
inline void put(uint8_t* P,size_t O,uint32_t V) noexcept {
    for(unsigned I=0;I<4;++I)P[O+I]=uint8_t(V>>(8*I));
}
inline volatile long* word(uint8_t* P,size_t O) noexcept {return reinterpret_cast<volatile long*>(P+O);}
inline long read(uint8_t* P,size_t O) noexcept {return _InterlockedCompareExchange(word(P,O),0,0);}
inline long cas(uint8_t* P,size_t O,long Desired,long Expected) noexcept {
    return _InterlockedCompareExchange(word(P,O),Desired,Expected);
}
inline void set(uint8_t* P,size_t O,long V) noexcept {(void)_InterlockedExchange(word(P,O),V);}
inline uint8_t* slot(uint8_t* P,unsigned I) noexcept {return P+Control+size_t(I)*Stride;}
inline bool fixed(const uint8_t* P,size_t O,size_t N,std::string_view S) noexcept {
    if(S.size()>N)return false;
    for(size_t I=0;I<N;++I)if(P[O+I]!=(I<S.size()?uint8_t(S[I]):0))return false;
    return true;
}
inline void fixedPut(uint8_t* P,size_t O,std::string_view S) noexcept {
    std::memcpy(P+O,S.data(),S.size()); // caller validated lengths, zero-initialized entire map
}
inline bool viewValid(uint8_t* P) noexcept {
    SYSTEM_INFO SI{};::GetSystemInfo(&SI);
    MEMORY_BASIC_INFORMATION M{};
    return P && SI.dwPageSize==Page && reinterpret_cast<uintptr_t>(P)%Page==0 &&
        ::VirtualQuery(P,&M,sizeof(M))==sizeof(M) && M.BaseAddress==P && M.AllocationBase==P &&
        M.RegionSize==Total && M.State==MEM_COMMIT && M.Type==MEM_MAPPED && M.Protect==PAGE_READWRITE;
}
inline bool header(uint8_t* P,uint32_t Session,std::string_view ID,std::string_view R,
                   std::string_view N,std::string_view S,std::string_view B) noexcept {
    return read(P,Prepared)==1 && std::memcmp(P,Magic,8)==0 && get(P,8)==1 &&
        get(P,12)==Total && get(P,16)==Stride && get(P,20)==BodyMax &&
        get(P,24)!=0 && get(P,28)==Session &&
        fixed(P,MapId,32,ID)&&fixed(P,Run,80,R)&&fixed(P,Nonce,80,N)&&
        fixed(P,Source,40,S)&&fixed(P,Build,64,B)&&
        std::all_of(P+328,P+Prepared,[](uint8_t V){return V==0;});
}
} // namespace pwgj3ipc
