// Existing UE Zlib compressor, bounded lossless wire compression; no new dependencies,
// dictionary or change to the canonical native authority receipt.
#pragma once
#include "J3NPCompact32.h"
#include "Misc/Compression.h"
namespace PWGv3J3UE::cutcompact {
namespace K=d32::terrain::j3::npcompact;
using Bytes=K::Bytes;
inline constexpr K::Magic Magic{'J','3','C',4}, ProjectedMagic{'J','3','C',5}, ArchiveMagic{'N','P','Z',1};
inline constexpr uint8_t ArchiveCodec=3, ShuffledArchiveCodec=4;
inline constexpr K::Magic ShuffledArchiveMagic{'N','P','Z',2};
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
inline bool ArchiveAllowed(uint8_t codec,K::Mode mode){
    return K::archiveCodec(codec,mode)||((codec==ArchiveCodec||codec==ShuffledArchiveCodec)&&mode==K::Mode::TraversalOwnersScaled);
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
inline std::optional<Bytes> PackArchive(std::span<const uint8_t> raw){
    return Pack(raw,K::rawCap(K::Mode::TraversalOwnersScaled),ArchiveMagic,COMPRESS_BiasSpeed);
}
inline std::optional<Bytes> UnpackArchive(std::span<const uint8_t> encoded,size_t rawSize,K::Mode mode){
    if(mode!=K::Mode::TraversalOwnersScaled||encoded.size()<9||rawSize<d32::wire::HeaderBytes||
       rawSize>K::rawCap(mode))return {};
    size_t n=0;for(unsigned i=0;i<4;++i)n|=size_t(encoded[4+i])<<(8*i);
    if(n!=rawSize)return {};
    return Unpack(encoded,K::rawCap(mode),ArchiveMagic,COMPRESS_BiasSpeed);
}
}
