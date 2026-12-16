// Existing UE Zlib compressor, bounded lossless wire compression; no new dependencies,
// dictionary or change to the canonical native authority receipt.
#pragma once
#include "J3NPCompact32.h"
#include "Misc/Compression.h"
namespace PWGv3J3UE::cutcompact {
namespace K=d32::terrain::j3::npcompact;
using Bytes=K::Bytes;
inline constexpr K::Magic Magic{'J','3','C',4}, ProjectedMagic{'J','3','C',5}, ArchiveMagic{'N','P','Z',1};
inline constexpr uint8_t ArchiveCodec=3, ShuffledArchiveCodec=4, PaletteArchiveCodec=5;
inline constexpr K::Magic ShuffledArchiveMagic{'N','P','Z',2}, PaletteArchiveMagic{'N','P','Z',3};
inline std::optional<Bytes> Pack(std::span<const uint8_t> in,size_t cap,const K::Magic& magic=Magic,ECompressionFlags flags=COMPRESS_BiasSize){
    if(in.size()<d32::wire::HeaderBytes||in.size()>cap||cap>K::LocalCap)return {};
    try{
        int64 bound=0;
        if(!FCompression::CompressMemoryBound(NAME_Zlib,bound,int64(in.size()))||bound<=0||
           bound>int64(cap)+1024)return {};
        Bytes out(size_t(bound)+8);
        int64 size=bound;
        if(!FCompression::CompressMemory(NAME_Zlib,out.data()+8,size,in.data(),int64(in.size()),flags)||
           size<=0||size>bound||size_t(size)+8>=in.size())return {};
        out.resize(size_t(size)+8);std::copy(magic.begin(),magic.end(),out.begin());
        for(unsigned n=0;n<4;++n)out[4+n]=uint8_t(in.size()>>(8*n));
        return out;
    }catch(...){return {};}
}
inline std::optional<Bytes> Unpack(std::span<const uint8_t> in,size_t cap,const K::Magic& magic=Magic,ECompressionFlags flags=COMPRESS_BiasSize){
    if(!K::hasMagic(in,magic)||in.size()<9||in.size()>cap||cap>K::LocalCap)return {};
    size_t n=0;for(unsigned i=0;i<4;++i)n|=size_t(in[4+i])<<(8*i);
    if(n<d32::wire::HeaderBytes||n>cap||in.size()>=n)return {};
    try{
        Bytes out(n);
        if(!FCompression::UncompressMemory(NAME_Zlib,out.data(),int64(n),in.data()+8,int64(in.size()-8)))return {};
        // Exact same-build codec; rejects trailing or alternative stream
        // encodings and length changes before ordinary receipt admission.
        const auto canonical=Pack(out,cap,magic,flags);
        if(!canonical||canonical->size()!=in.size()||!std::equal(canonical->begin(),canonical->end(),in.begin()))return {};
        return out;
    }catch(...){return {};}
}
}

namespace PWGv3J3UE::cutcompact {
inline bool ArchiveAllowed(uint8_t codec,K::Mode mode,bool integrated=false){
    return K::archiveCodec(codec,mode)||((codec==ArchiveCodec||codec==ShuffledArchiveCodec||codec==PaletteArchiveCodec)&&mode==K::Mode::TraversalOwnersScaled)||
        (integrated&&mode==K::Mode::TraversalScaled&&codec==ArchiveCodec);
}
// Byte-plane transpose of fixed-width segments only; exact inverse.
// Header and all nonsegment bytes remain unchanged; no prior-packet state.
inline std::optional<Bytes> ShuffleSegments(std::span<const uint8_t> raw,bool inverse){
    namespace W=d32::wire;
    if(raw.size()<W::HeaderBytes||raw.size()>K::rawCap(K::Mode::TraversalOwnersScaled))return {};
    W::Reader r(raw.first(8));
    if(r.u(4)!=W::Magic||r.u(4)!=W::wireTag(W::Profile::Legacy,W::transport::Profile::Scaled,W::TraversalReceipt::Version2Owners))return {};
    static_assert(W::HeaderBytes==180&&W::SegmentBytes==53);
    W::Reader count(raw.subspan(160,4));const size_t n=size_t(count.u(4));
    if(!n||n>512||n>(raw.size()-W::HeaderBytes)/W::SegmentBytes)return {};
    try{
        Bytes out(raw.begin(),raw.end());
        for(size_t i=0;i<n;++i)for(size_t j=0;j<W::SegmentBytes;++j){
            const size_t a=W::HeaderBytes+i*W::SegmentBytes+j,b=W::HeaderBytes+j*n+i;
            if(inverse)out[a]=raw[b];else out[b]=raw[a];
        }
        return out;
    }catch(...){return {};}
}
inline std::optional<Bytes> PackShuffledArchive(std::span<const uint8_t> raw){
    const auto shuffled=ShuffleSegments(raw,false);
    return shuffled?Pack(*shuffled,K::rawCap(K::Mode::TraversalOwnersScaled),ShuffledArchiveMagic,COMPRESS_BiasSpeed):std::nullopt;
}
inline std::optional<Bytes> UnpackShuffledArchive(std::span<const uint8_t> encoded,size_t rawSize,K::Mode mode){
    if(mode!=K::Mode::TraversalOwnersScaled||encoded.size()<9||rawSize<d32::wire::HeaderBytes||rawSize>K::rawCap(mode))return {};
    const auto shuffled=Unpack(encoded,K::rawCap(mode),ShuffledArchiveMagic,COMPRESS_BiasSpeed);
    if(!shuffled||shuffled->size()!=rawSize)return {};
    return ShuffleSegments(*shuffled,true);
}
// Packet-local exact bit-pattern palettes for the two coordinate axes and friction.
// No quantization, prior-packet state, geometry reconstruction or authority change.
namespace palette {
namespace W=d32::wire;
inline constexpr std::array<size_t,4> X{16,24,33,41}, Z{20,28,37,45};
inline constexpr std::array<size_t,1> Friction{49};
inline std::optional<size_t> Count(std::span<const uint8_t> in){
    if(in.size()<W::HeaderBytes||in.size()>K::rawCap(K::Mode::TraversalOwnersScaled))return {};
    W::Reader tag(in.first(8));
    if(tag.u(4)!=W::Magic||tag.u(4)!=W::wireTag(W::Profile::Legacy,W::transport::Profile::Scaled,W::TraversalReceipt::Version2Owners))return {};
    static_assert(W::HeaderBytes==180&&W::SegmentBytes==53);
    W::Reader count(in.subspan(160,4));const size_t n=size_t(count.u(4));
    return n&&n<=512?std::optional<size_t>(n):std::nullopt;
}
inline uint32_t Bits(std::span<const uint8_t> in,size_t pos){
    return uint32_t(in[pos])|(uint32_t(in[pos+1])<<8)|(uint32_t(in[pos+2])<<16)|(uint32_t(in[pos+3])<<24);
}
inline void PutVar(Bytes& b,uint32_t v){
    while(v>=128){b.push_back(uint8_t(v&127)|128);v>>=7;}
    b.push_back(uint8_t(v));
}
inline bool GetVar(std::span<const uint8_t> in,size_t& pos,uint32_t& v){
    v=0;
    for(unsigned i=0;i<5;++i){
        if(pos>=in.size())return false;
        const uint8_t c=in[pos++];
        if(i==4&&c>15)return false;
        v|=uint32_t(c&127)<<(7*i);
        if(!(c&128))return !i||(c&127)!=0;
    }
    return false;
}
inline std::optional<Bytes> Transform(std::span<const uint8_t> raw){
    const auto count=Count(raw);if(!count)return {};
    const size_t n=*count,h=W::HeaderBytes,s=W::SegmentBytes;
    if(n>(raw.size()-h)/s)return {};
    try{
        Bytes out(raw.begin(),raw.begin()+h);out.reserve(raw.size());
        for(size_t j=0;j<16;++j)for(size_t i=0;i<n;++i)out.push_back(raw[h+i*s+j]);
        for(size_t i=0;i<n;++i)out.push_back(raw[h+i*s+32]);
        auto append=[&](std::span<const size_t> cols){
            std::vector<uint32_t> values;values.reserve(n*cols.size());
            for(size_t c:cols)for(size_t i=0;i<n;++i)values.push_back(Bits(raw,h+i*s+c));
            std::sort(values.begin(),values.end());values.erase(std::unique(values.begin(),values.end()),values.end());
            if(values.empty()||values.size()>256)return false;
            out.push_back(uint8_t(values.size()));out.push_back(uint8_t(values.size()>>8));
            uint32_t last=0;
            for(uint32_t v:values){PutVar(out,v-last);last=v;}
            for(size_t c:cols)for(size_t i=0;i<n;++i){
                const auto it=std::lower_bound(values.begin(),values.end(),Bits(raw,h+i*s+c));
                out.push_back(uint8_t(it-values.begin()));
            }
            return true;
        };
        if(!append(X)||!append(Z)||!append(Friction))return {};
        out.insert(out.end(),raw.begin()+h+n*s,raw.end());
        return out.size()<raw.size()?std::optional<Bytes>(std::move(out)):std::nullopt;
    }catch(...){return {};}
}
inline std::optional<Bytes> Expand(std::span<const uint8_t> in,size_t rawSize){
    const auto count=Count(in);if(!count)return {};
    const size_t n=*count,h=W::HeaderBytes,s=W::SegmentBytes;
    if(rawSize> K::rawCap(K::Mode::TraversalOwnersScaled)||rawSize<h||in.size()>=rawSize||n>(rawSize-h)/s||
       in.size()-h<n*17)return {};
    const size_t tail=rawSize-h-n*s;
    try{
        Bytes out(rawSize);std::copy_n(in.begin(),h,out.begin());size_t pos=h;
        for(size_t j=0;j<16;++j)for(size_t i=0;i<n;++i)out[h+i*s+j]=in[pos++];
        for(size_t i=0;i<n;++i)out[h+i*s+32]=in[pos++];
        auto extract=[&](std::span<const size_t> cols){
            if(in.size()-pos<2)return false;
            const size_t m=size_t(in[pos])|(size_t(in[pos+1])<<8);pos+=2;
            if(!m||m>256||m>n*cols.size())return false;
            std::array<uint32_t,256> values{};std::array<bool,256> used{};
            uint32_t last=0;
            for(size_t j=0;j<m;++j){
                uint32_t delta=0;
                if(!GetVar(in,pos,delta)||(j&&!delta)||delta>std::numeric_limits<uint32_t>::max()-last)return false;
                last+=delta;values[j]=last;
            }
            if(in.size()-pos<n*cols.size())return false;
            for(size_t c:cols)for(size_t i=0;i<n;++i){
                const size_t index=in[pos++];if(index>=m)return false;
                used[index]=true;const auto v=values[index];
                for(unsigned j=0;j<4;++j)out[h+i*s+c+j]=uint8_t(v>>(8*j));
            }
            return std::all_of(used.begin(),used.begin()+m,[](bool b){return b;});
        };
        if(!extract(X)||!extract(Z)||!extract(Friction)||in.size()-pos!=tail)return {};
        std::copy(in.begin()+pos,in.end(),out.begin()+h+n*s);
        return out;
    }catch(...){return {};}
}
}
inline std::optional<Bytes> PackPaletteArchive(std::span<const uint8_t> raw){
    const auto p=palette::Transform(raw);
    return p?Pack(*p,K::rawCap(K::Mode::TraversalOwnersScaled),PaletteArchiveMagic,COMPRESS_BiasSpeed):std::nullopt;
}
inline std::optional<Bytes> UnpackPaletteArchive(std::span<const uint8_t> encoded,size_t rawSize,K::Mode mode){
    if(mode!=K::Mode::TraversalOwnersScaled||encoded.size()<9||rawSize<d32::wire::HeaderBytes||rawSize>K::rawCap(mode))return {};
    const auto p=Unpack(encoded,K::rawCap(mode),PaletteArchiveMagic,COMPRESS_BiasSpeed);
    return p?palette::Expand(*p,rawSize):std::nullopt;
}

inline std::optional<Bytes> PackArchive(std::span<const uint8_t> raw,K::Mode mode=K::Mode::TraversalOwnersScaled){
    return Pack(raw,K::rawCap(mode),ArchiveMagic,COMPRESS_BiasSpeed);
}
inline std::optional<Bytes> UnpackArchive(std::span<const uint8_t> encoded,size_t rawSize,K::Mode mode,bool integrated=false){
    if(!ArchiveAllowed(ArchiveCodec,mode,integrated)||encoded.size()<9||rawSize<d32::wire::HeaderBytes||
       rawSize>K::rawCap(mode))return {};
    size_t n=0;for(unsigned i=0;i<4;++i)n|=size_t(encoded[4+i])<<(8*i);
    if(n!=rawSize)return {};
    return Unpack(encoded,K::rawCap(mode),ArchiveMagic,COMPRESS_BiasSpeed);
}
}
