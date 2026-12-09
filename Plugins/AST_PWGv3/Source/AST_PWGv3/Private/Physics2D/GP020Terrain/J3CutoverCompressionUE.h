// Existing UE Zlib compressor, transfer-local only; no new dependencies,
// dictionary or change to the canonical native authority receipt.
#pragma once
#include "J3NPCompact32.h"
#include "Misc/Compression.h"
namespace PWGv3J3UE::cutcompact {
namespace K=d32::terrain::j3::npcompact;
using Bytes=K::Bytes;
inline constexpr K::Magic Magic{'J','3','C',4}, ProjectedMagic{'J','3','C',5};
inline std::optional<Bytes> Pack(std::span<const uint8_t> in,size_t cap,const K::Magic& magic=Magic){
    if(in.size()<d32::wire::HeaderBytes||in.size()>cap||cap>K::LocalCap)return {};
    try{
        int64 bound=0;
        if(!FCompression::CompressMemoryBound(NAME_Zlib,bound,int64(in.size()))||bound<=0||
           bound>int64(cap)+1024)return {};
        Bytes out(size_t(bound)+8);
        int64 size=bound;
        if(!FCompression::CompressMemory(NAME_Zlib,out.data()+8,size,in.data(),int64(in.size()),COMPRESS_BiasSize)||
           size<=0||size>bound||size_t(size)+8>=in.size())return {};
        out.resize(size_t(size)+8);std::copy(magic.begin(),magic.end(),out.begin());
        for(unsigned n=0;n<4;++n)out[4+n]=uint8_t(in.size()>>(8*n));
        return out;
    }catch(...){return {};}
}
inline std::optional<Bytes> Unpack(std::span<const uint8_t> in,size_t cap,const K::Magic& magic=Magic){
    if(!K::hasMagic(in,magic)||in.size()<9||in.size()>cap||cap>K::LocalCap)return {};
    size_t n=0;for(unsigned i=0;i<4;++i)n|=size_t(in[4+i])<<(8*i);
    if(n<d32::wire::HeaderBytes||n>cap||in.size()>=n)return {};
    try{
        Bytes out(n);
        if(!FCompression::UncompressMemory(NAME_Zlib,out.data(),int64(n),in.data()+8,int64(in.size()-8)))return {};
        // Exact same-build codec; rejects trailing or alternative stream
        // encodings and length changes before ordinary receipt admission.
        const auto canonical=Pack(out,cap,magic);
        if(!canonical||canonical->size()!=in.size()||!std::equal(canonical->begin(),canonical->end(),in.begin()))return {};
        return out;
    }catch(...){return {};}
}
}
