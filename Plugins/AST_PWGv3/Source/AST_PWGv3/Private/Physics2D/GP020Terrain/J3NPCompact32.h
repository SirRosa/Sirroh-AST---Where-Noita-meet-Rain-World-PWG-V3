// CP87 review: bounded deterministic byte packing for existing NP5 only.
// Full canonical wire receipt remains the ONLY decoded gameplay authority.
// No delta dictionary, external compression dependency, profile downgrade,
// stateful decoder, truncation or changed geometry/pose representation.
#pragma once
#include "Physics2D/GP020Wire/TopologyWire32.h"
#include <algorithm>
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
enum class Mode {Attached,Scaled,TraversalScaled,TraversalOwnersScaled};
inline size_t rawCap(Mode mode=Mode::Attached)noexcept{
    switch(mode){
        case Mode::Attached:return wire::profileCap(wire::Profile::Attached);
        case Mode::Scaled:return wire::profileCap(wire::Profile::Legacy,wire::transport::Profile::Scaled);
        case Mode::TraversalScaled:return wire::profileCap(wire::Profile::Legacy,wire::transport::Profile::Scaled,wire::TraversalReceipt::Version1);
        case Mode::TraversalOwnersScaled:return wire::profileCap(wire::Profile::Legacy,wire::transport::Profile::Scaled,wire::TraversalReceipt::Version2Owners);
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
}
