// CP87 review: bounded deterministic byte packing for existing NP5 only.
// Full canonical wire receipt remains the ONLY decoded gameplay authority.
// No delta dictionary, external compression dependency, profile downgrade,
// stateful decoder, truncation or changed geometry/pose representation.
#pragma once
#include "Physics2D/GP020Wire/TopologyWire32.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <vector>
namespace d32::terrain::j3::npcompact {
using Bytes=wire::Bytes;
inline constexpr uint8_t Version=1;
// Each token is one byte: high bit zero => literal length 1..128;
// high bit one => zero run length 1..128. Encoder emits zero runs >=2
// (or a final single zero following a 128-zero run). Strict canonical
// re-encode on receive rejects alternate forms or trailing junk.
// One full bounded raw packet per native NP5 receipt; never omit fields.
enum class Mode {Attached,Scaled,TraversalScaled,TraversalOwnersScaled,TraversalStepsScaled};
inline size_t rawCap(Mode mode=Mode::Attached)noexcept{
    switch(mode){
        case Mode::Attached:return wire::profileCap(wire::Profile::Attached);
        case Mode::Scaled:return wire::profileCap(wire::Profile::Legacy,wire::transport::Profile::Scaled);
        case Mode::TraversalScaled:return wire::profileCap(wire::Profile::Legacy,wire::transport::Profile::Scaled,wire::TraversalReceipt::Version1);
        case Mode::TraversalOwnersScaled:return wire::profileCap(wire::Profile::Legacy,wire::transport::Profile::Scaled,wire::TraversalReceipt::Version2Owners);
        case Mode::TraversalStepsScaled:return wire::profileCap(wire::Profile::Legacy,wire::transport::Profile::Scaled,wire::TraversalReceipt::Version3Steps);
    }
    return 0;
}
inline size_t encodedCap(Mode mode=Mode::Attached)noexcept{return rawCap(mode)+(rawCap(mode)+127)/128;}
inline std::optional<Bytes> pack(std::span<const uint8_t> in,Mode mode=Mode::Attached){
    if(in.size()<wire::HeaderBytes||in.size()>rawCap(mode))return {};
    try{
        Bytes out;out.reserve(in.size()+(in.size()+127)/128);
        size_t i=0;
        while(i<in.size()){
            if(in[i]==0&&i+1<in.size()&&in[i+1]==0){
                size_t n=1;while(n<128&&i+n<in.size()&&in[i+n]==0)++n;
                out.push_back(uint8_t(0x80|(n-1)));i+=n;continue;
            }
            size_t start=i;++i;
            while(i<in.size()&&i-start<128&&!(in[i]==0&&i+1<in.size()&&in[i+1]==0))++i;
            out.push_back(uint8_t(i-start-1));
            out.insert(out.end(),in.begin()+start,in.begin()+i);
        }
        // Literal spans separated by zero runs can add one token each;
        // the runs save at least one byte, so this global bound holds.
        if(out.empty()||out.size()>encodedCap(mode))return {};
        return out;
    }catch(...){return {};}
}
inline std::optional<Bytes> unpack(std::span<const uint8_t> in,size_t rawSize,Mode mode=Mode::Attached){
    if(rawSize<wire::HeaderBytes||rawSize>rawCap(mode)||in.empty()||
       in.size()>encodedCap(mode)||in.size()>rawSize+(rawSize+127)/128)return {};
    try{
        Bytes out;out.reserve(rawSize);
        size_t i=0;
        while(i<in.size()){
            uint8_t tag=in[i++];size_t n=size_t(tag&127)+1;
            if(n>rawSize-out.size())return {};
            if(tag&128)out.insert(out.end(),n,uint8_t(0));
            else{
                if(n>in.size()-i)return {};
                out.insert(out.end(),in.begin()+i,in.begin()+i+n);i+=n;
            }
        }
        if(out.size()!=rawSize)return {};
        auto canonical=pack(out,mode);
        if(!canonical||canonical->size()!=in.size()||!std::equal(canonical->begin(),canonical->end(),in.begin()))return {};
        return out;
    }catch(...){return {};}
}

// NP10/NP11 explicit archive codec 2. Bounded packet-local backreferences:
// no previous-packet dictionary, delta, external dependency or changed
// canonical topology. A sender may retain codec 1 if it is smaller.
// 0..127 literals 1..128; 128..191 zero run 2..65;
// 192..255 copy length 4..67, followed by LE uint16 backward distance.
// Most recent 4-byte hash slot only; bounded linear scan, fixed scratch.
inline constexpr uint8_t OwnersVersion=2;
inline constexpr size_t LocalCap=65535;
inline std::optional<Bytes> packLocal(std::span<const uint8_t> in,size_t minSize,size_t maxSize){
    if(!minSize||minSize>maxSize||maxSize>LocalCap||in.size()<minSize||in.size()>maxSize)return {};
    try{
        std::array<uint32_t,4096> last{};
        Bytes out;out.reserve(in.size()+(in.size()+127)/128);
        const auto key=[&](size_t i){
            const auto v=uint32_t(in[i])|(uint32_t(in[i+1])<<8)|(uint32_t(in[i+2])<<16)|(uint32_t(in[i+3])<<24);
            return (v*2654435761u)>>20;
        };
        auto remember=[&](size_t i){if(in.size()-i>=4)last[key(i)]=uint32_t(i+1);};
        size_t i=0,literal=0;
        auto flush=[&](){
            if(i==literal)return;
            out.push_back(uint8_t(i-literal-1));
            out.insert(out.end(),in.begin()+literal,in.begin()+i);
            literal=i;
        };
        while(i<in.size()){
            size_t zeros=0,length=0,distance=0;
            if(in[i]==0&&in.size()-i>=2&&in[i+1]==0){
                zeros=2;while(zeros<65&&zeros<in.size()-i&&in[i+zeros]==0)++zeros;
            }
            if(in.size()-i>=4){
                const auto pos=last[key(i)];
                if(pos){
                    const size_t from=pos-1;distance=i-from;
                    if(from<i&&distance<=65535){
                        while(length<67&&length<in.size()-i&&in[from+length]==in[i+length])++length;
                        if(length<4)length=0;
                    }
                }
            }
            // Copy saves length-3; zero saves zeros-1. Stable tie to zero.
            if(zeros&&(!length||zeros+2>=length)){
                flush();out.push_back(uint8_t(128+zeros-2));
                const auto end=i+zeros;for(;i<end;++i)remember(i);literal=i;
            }else if(length){
                flush();out.push_back(uint8_t(192+length-4));
                out.push_back(uint8_t(distance));out.push_back(uint8_t(distance>>8));
                const auto end=i+length;for(;i<end;++i)remember(i);literal=i;
            }else{
                remember(i);++i;if(i-literal==128)flush();
            }
        }
        flush();
        if(out.empty()||out.size()>in.size()+(in.size()+127)/128)return {};
        return out;
    }catch(...){return {};}
}
inline std::optional<Bytes> unpackLocal(std::span<const uint8_t> in,size_t rawSize,size_t minSize,size_t maxSize){
    if(!minSize||minSize>maxSize||maxSize>LocalCap||rawSize<minSize||rawSize>maxSize||
       in.empty()||in.size()>rawSize+(rawSize+127)/128)return {};
    try{
        Bytes out;out.reserve(rawSize);
        for(size_t i=0;i<in.size();){
            const auto tag=in[i++];
            if(tag<128){
                const size_t n=size_t(tag)+1;
                if(n>in.size()-i||n>rawSize-out.size())return {};
                out.insert(out.end(),in.begin()+i,in.begin()+i+n);i+=n;
            }else if(tag<192){
                const size_t n=size_t(tag-128)+2;
                if(n>rawSize-out.size())return {};
                out.insert(out.end(),n,uint8_t(0));
            }else{
                const size_t n=size_t(tag-192)+4;
                if(in.size()-i<2||n>rawSize-out.size())return {};
                const size_t distance=size_t(in[i])|(size_t(in[i+1])<<8);i+=2;
                if(!distance||distance>out.size())return {};
                for(size_t k=0;k<n;++k)out.push_back(out[out.size()-distance]);
            }
        }
        if(out.size()!=rawSize)return {};
        // No alternate tokenization, trailing data or stale dictionary.
        const auto canonical=packLocal(out,minSize,maxSize);
        if(!canonical||canonical->size()!=in.size()||!std::equal(canonical->begin(),canonical->end(),in.begin()))return {};
        return out;
    }catch(...){return {};}
}

inline std::optional<Bytes> packOwners(std::span<const uint8_t> in){
    return packLocal(in,wire::HeaderBytes,rawCap(Mode::TraversalOwnersScaled));
}
inline std::optional<Bytes> unpackOwners(std::span<const uint8_t> in,size_t rawSize){
    return unpackLocal(in,rawSize,wire::HeaderBytes,rawCap(Mode::TraversalOwnersScaled));
}
// Separate transfer-local framing for NP10 and NP11 successor deltas / receipts.
// Only eligible at the explicitly negotiated channel, never inferred from size.
// No transfer/NP dictionary shared across messages; canonical bytes are
// still validated by FieldCodec and the existing exact cutover admission.
using Magic=std::array<uint8_t,4>;
inline constexpr Magic FieldMagic{'J','3','R',3}, ProjectedFieldMagic{'J','3','R',4}, CutoverMagic{'J','3','C',3};
inline bool hasMagic(std::span<const uint8_t> bytes,const Magic& magic){
    return bytes.size()>=magic.size()&&std::equal(magic.begin(),magic.end(),bytes.begin());
}
inline bool transferScope(wire::Profile p,wire::transport::Profile tp,wire::TraversalReceipt trv,uint64_t tx){
    return p==wire::Profile::Legacy&&tp==wire::transport::Profile::Scaled&&
        (trv==wire::TraversalReceipt::Version2Owners||trv==wire::TraversalReceipt::Version3Steps)&&tx>1;
}
// NP10-specific zlib and geometry projection preserve their original mode.
// NP11 may use only canonical byte-local receipt framing; its step sidecar
// must survive exact decoding, never the NP10-only shape reconstruction.
inline bool ownerTransferScope(wire::Profile p,wire::transport::Profile tp,wire::TraversalReceipt trv,uint64_t tx){
    return transferScope(p,tp,trv,tx)&&trv==wire::TraversalReceipt::Version2Owners;
}
inline std::optional<Bytes> packTransfer(std::span<const uint8_t> in,const Magic& magic,size_t minSize,size_t maxSize){
    auto packed=packLocal(in,minSize,maxSize);if(!packed||packed->size()+8>=in.size())return {};
    try{
        Bytes out;out.reserve(packed->size()+8);
        out.insert(out.end(),magic.begin(),magic.end());
        for(unsigned n=0;n<4;++n)out.push_back(uint8_t(in.size()>>(8*n)));
        out.insert(out.end(),packed->begin(),packed->end());return out;
    }catch(...){return {};}
}
inline std::optional<Bytes> unpackTransfer(std::span<const uint8_t> in,const Magic& magic,size_t minSize,size_t maxSize){
    if(!hasMagic(in,magic)||in.size()<9)return {};
    size_t n=0;for(unsigned i=0;i<4;++i)n|=size_t(in[4+i])<<(8*i);
    if(in.size()>=n)return {};
    return unpackLocal(in.subspan(8),n,minSize,maxSize);
}
inline bool archiveCodec(uint8_t codec,Mode mode)noexcept{
    return codec==Version||(codec==OwnersVersion&&(mode==Mode::TraversalOwnersScaled||mode==Mode::TraversalStepsScaled));
}
}
