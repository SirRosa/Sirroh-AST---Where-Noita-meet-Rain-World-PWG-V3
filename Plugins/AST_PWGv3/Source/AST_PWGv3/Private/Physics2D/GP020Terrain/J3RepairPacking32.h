// D-owned lossless outer transport for repair snapshots and ordinary pair tx1.
// Canonical FieldCodec bytes/digest and physics/NP admission are unchanged.
#pragma once
#include "J3FieldFraming32.h"
namespace d32::terrain::j3 {
// Ordinary legacy initial is explicitly opted in by the authenticated
// pair transport. Dormant/prepared owners keep the original default.
inline constexpr bool fieldPackingAllowed(bool snapshot,uint64_t tx,bool attached,bool ordinaryLegacyInitial=false,
                                          transport::Profile profile=transport::Profile::Legacy)noexcept{
    // Existing ordinary scaled channel only. Delta kind/tx/identity are still
    // validated on canonical decompressed bytes, never by the outer envelope.
    if(profile==transport::Profile::Scaled&&!attached&&!snapshot)return tx>1;
    return snapshot&&(tx>1||(tx==1&&(attached||ordinaryLegacyInitial)));
}
inline constexpr std::array<uint8_t,4> RepairMagic{'J','3','R',1};
inline constexpr std::array<uint8_t,4> ScaledRepairMagic{'J','3','R',2};
inline constexpr std::array<uint8_t,4> CanonicalMagic{'P','W','F','3'};
inline bool hasFieldMagic(std::span<const uint8_t> v,const std::array<uint8_t,4>& magic){
    return v.size()>=magic.size()&&std::equal(magic.begin(),magic.end(),v.begin());
}
inline bool packedRepairField(std::span<const uint8_t> v){
    return hasFieldMagic(v,RepairMagic)||hasFieldMagic(v,ScaledRepairMagic);
}
// Literal: 0..127 => 1..128 bytes.
// Byte run: 128..191 => 3..66 equal bytes.
// Pair run: 192..255 => 3..66 repetitions of a two-byte pattern.
// Scoped scaled envelope v2 reserves tags 191/255 for extended byte/pair
// runs of 66..65535 repetitions (uint16 little endian), with the same
// bounded literal and short-run grammar. Legacy v1 remains byte-exact.
// No unbounded search, dictionary, external allocation or recursive expansion.
inline std::optional<std::vector<uint8_t>> packRepairField(std::span<const uint8_t> v,bool repair,transport::Profile profile=transport::Profile::Legacy){
    if(v.size()>transport::field(profile)||!hasFieldMagic(v,CanonicalMagic))return {};
    try{
        if(!repair)return std::vector<uint8_t>(v.begin(),v.end());
        const bool extended=profile==transport::Profile::Scaled;
        const auto& magic=extended?ScaledRepairMagic:RepairMagic;
        const size_t maxRun=extended?65535:66;
        std::vector<uint8_t> out;out.reserve(extended?std::min(v.size(),size_t(16*1024)):v.size());
        out.insert(out.end(),magic.begin(),magic.end());
        for(unsigned n=0;n<4;++n)out.push_back(uint8_t(v.size()>>(8*n)));
        auto run=[&](size_t i,size_t width){
            size_t n=1;
            if(v.size()-i<width*3)return size_t(0);
            while(n<maxRun&&v.size()-i>=width*(n+1)&&
                  v[i]==v[i+n*width]&&(width==1||v[i+1]==v[i+n*width+1]))++n;
            return n>=3?n:0;
        };
        auto best=[&](size_t i){
            const auto one=run(i,1),two=run(i,2);
            return two&&two*2>one+1?std::pair<size_t,size_t>{2,two}:
                std::pair<size_t,size_t>{1,one};
        };
        for(size_t i=0;i<v.size();){
            const auto [width,n]=best(i);
            if(n){
                if(extended&&n>=66){
                    out.push_back(width==1?191:255);
                    out.push_back(uint8_t(n));out.push_back(uint8_t(n>>8));
                }else out.push_back(uint8_t((width==1?128:192)+n-3));
                out.push_back(v[i]);if(width==2)out.push_back(v[i+1]);i+=width*n;
            }else{
                const auto start=i++;
                while(i<v.size()&&i-start<128&&!best(i).second)++i;
                out.push_back(uint8_t(i-start-1));
                out.insert(out.end(),v.begin()+start,v.begin()+i);
            }
            // Never enlarge the wire payload, even for incompressible input.
            if(out.size()>=v.size())return std::vector<uint8_t>(v.begin(),v.end());
        }
        return out;
    }catch(...){return {};}
}
inline std::optional<std::vector<uint8_t>> unpackRepairField(std::vector<uint8_t> v,bool repair,transport::Profile profile=transport::Profile::Legacy){
    if(v.size()>transport::field(profile))return {};
    if(hasFieldMagic(v,CanonicalMagic))return v;
    const bool extended=hasFieldMagic(v,ScaledRepairMagic);
    if(!repair||v.size()<9||(!hasFieldMagic(v,RepairMagic)&&!extended)||
       (extended&&profile!=transport::Profile::Scaled))return {};
    size_t size=0;for(unsigned n=0;n<4;++n)size|=size_t(v[4+n])<<(8*n);
    if(size<CanonicalMagic.size()||size>transport::field(profile)||v.size()>=size)return {};
    try{
        std::vector<uint8_t> out;out.reserve(size);
        for(size_t i=8;i<v.size();){
            const uint8_t tag=v[i++];
            if(tag<128){
                const size_t n=size_t(tag)+1;
                if(n>v.size()-i||n>size-out.size())return {};
                out.insert(out.end(),v.begin()+i,v.begin()+i+n);i+=n;
            }else{
                const size_t width=tag<192?1:2;
                size_t n=size_t(tag&63)+3;
                if(extended&&(tag==191||tag==255)){
                    if(v.size()-i<2)return {};
                    n=size_t(v[i])|(size_t(v[i+1])<<8);i+=2;
                    if(n<66)return {};
                }
                if(width>v.size()-i||n>(size-out.size())/width)return {};
                for(size_t j=0;j<n;++j)for(size_t k=0;k<width;++k)out.push_back(v[i+k]);
                i+=width;
            }
        }
        if(out.size()!=size||!hasFieldMagic(out,CanonicalMagic))return {};
        return out;
    }catch(...){return {};}
}
} // namespace d32::terrain::j3
