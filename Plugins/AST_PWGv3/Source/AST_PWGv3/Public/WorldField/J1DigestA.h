#pragma once
#include "Integration/GP020GP030J1.h"
#include <string_view>
#include <tuple>

// Exact D4-pinned canonical byte schema v1, not authentication.
namespace pwg::field::a2::j1prep {
class Sha256 {
    std::array<uint32_t,8> state_{{0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u}};
    std::array<uint8_t,64> block_{};
    size_t used_=0;
    uint64_t bytes_=0;
    static constexpr std::array<uint32_t,64> K{{
        0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
        0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
        0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
        0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
        0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
        0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
        0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
        0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u}};
    static uint32_t rotr(uint32_t x,unsigned n)noexcept{return (x>>n)|(x<<(32u-n));}
    void compress()noexcept{
        std::array<uint32_t,64> w{};
        for(size_t i=0;i<16;++i){
            const auto j=i*4;
            w[i]=(uint32_t(block_[j])<<24)|(uint32_t(block_[j+1])<<16)|
                 (uint32_t(block_[j+2])<<8)|uint32_t(block_[j+3]);
        }
        for(size_t i=16;i<64;++i){
            auto a=w[i-15],b=w[i-2];
            w[i]=w[i-16]+(rotr(a,7)^rotr(a,18)^(a>>3))+w[i-7]+
                (rotr(b,17)^rotr(b,19)^(b>>10));
        }
        uint32_t a=state_[0],b=state_[1],c=state_[2],d=state_[3],e=state_[4],f=state_[5],g=state_[6],h=state_[7];
        for(size_t i=0;i<64;++i){
            uint32_t t1=h+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^((~e)&g))+K[i]+w[i];
            uint32_t t2=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));
            h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
        }
        state_[0]+=a;state_[1]+=b;state_[2]+=c;state_[3]+=d;
        state_[4]+=e;state_[5]+=f;state_[6]+=g;state_[7]+=h;
    }
public:
    void byte(uint8_t v)noexcept{
        block_[used_++]=v;++bytes_;
        if(used_==block_.size()){compress();used_=0;}
    }
    void ascii(std::string_view s)noexcept{for(char c:s)byte(static_cast<uint8_t>(c));}
    void u16(uint16_t v)noexcept{for(unsigned i=0;i<2;++i)byte(uint8_t(v>>(8u*i)));}
    void u32(uint32_t v)noexcept{for(unsigned i=0;i<4;++i)byte(uint8_t(v>>(8u*i)));}
    void u64(uint64_t v)noexcept{for(unsigned i=0;i<8;++i)byte(uint8_t(v>>(8u*i)));}
    j1::Digest finish()const noexcept{
        auto copy=*this;
        const uint64_t bits=copy.bytes_*8;
        copy.byte(0x80);
        while(copy.used_!=56)copy.byte(0);
        for(unsigned i=0;i<8;++i)copy.byte(uint8_t(bits>>(56u-8u*i)));
        j1::Digest result{};
        for(size_t i=0;i<8;++i)for(unsigned j=0;j<4;++j)
            result[i*4+j]=uint8_t(copy.state_[i]>>(24u-8u*j));
        return result;
    }
};
inline void encodeKey(Sha256& h,Key k)noexcept{h.u64(uint64_t(k.x));h.u64(uint64_t(k.z));}
inline void encodeStamp(Sha256& h,const Stamp& s)noexcept{encodeKey(h,s.key);h.u64(s.epoch);h.u64(s.revision);}
inline void encodePoint(Sha256& h,Point p)noexcept{h.u32(uint32_t(p.x));h.u32(uint32_t(p.z));}
inline auto stampTuple(const Stamp& s)noexcept{return std::tie(s.key.x,s.key.z,s.epoch,s.revision);}
inline bool featureLess(const j1::FeatureKey& a,const j1::FeatureKey& b)noexcept{
    if(a.fieldEpoch!=b.fieldEpoch)return a.fieldEpoch<b.fieldEpoch;
    if(a.owner!=b.owner)return a.owner<b.owner;
    for(size_t i=0;i<a.halo.size();++i)
        if(!(a.halo[i]==b.halo[i]))return stampTuple(a.halo[i])<stampTuple(b.halo[i]);
    return std::tie(a.start.x,a.start.z,a.direction,a.originRevision)<
           std::tie(b.start.x,b.start.z,b.direction,b.originRevision);
}
inline j1::Digest canonicalDigest(const j1::ContentView& c)noexcept{
    // Caller has already validated exact complete root and sorted sink/features.
    Sha256 h;h.ascii("PWG-J1-CONTENT-V1");
    const auto& root=*c.unboundPreview;
    const auto& cfg=root.config();
    h.u64(cfg.world);h.u64(cfg.generatorVersion);h.u64(cfg.generatorHash);h.u64(cfg.seed);
    h.u32(cfg.schema);h.u32(cfg.cellCmNumerator);h.u32(cfg.cellCmDenominator);h.u16(cfg.side);
    const auto& id=c.id;
    h.u64(id.request.world);h.u64(id.request.fieldEpoch);h.u64(id.request.domainEpoch);h.u64(id.request.id);
    h.u64(id.baseTx);h.u64(id.nextTx);h.u64(id.geometryRevision);
    encodeKey(h,id.origin.chunk);h.u64(id.origin.revision);h.u32(uint32_t(id.origin.radius));
    const auto& registry=root.registry().materials();
    h.u64(uint64_t(registry.size()));
    for(const auto& item:registry){
        const auto& m=item.second;
        h.u16(m.id);h.u16(m.family);h.u16(m.phase);h.u32(m.density);h.u32(m.resistance);
        h.u32(m.traversal);h.u32(m.reaction);h.byte(m.solid?uint8_t(1):uint8_t(0));
    }
    h.u64(uint64_t(root.chunks().size()));
    for(const auto& item:root.chunks()){
        const auto& ch=*item.second;
        encodeStamp(h,ch.stamp());h.u16(ch.side());
        for(uint16_t z=0;z<ch.side();++z)for(uint16_t x=0;x<ch.side();++x)h.u16(ch.at(x,z));
    }
    uint64_t count=0;
    for(const auto& item:root.chunks())if(root.derivedReady(item.first))++count;
    h.u64(count);
    for(const auto& item:root.chunks()){
        const auto derived=root.derived(item.first);if(!derived)continue;
        encodeStamp(h,derived->owner);
        for(const auto& stamp:derived->dependencies)encodeStamp(h,stamp);
        h.u64(uint64_t(derived->runs.size()));
        for(const auto& run:derived->runs){
            encodePoint(h,run.ghostBefore);encodePoint(h,run.a);encodePoint(h,run.b);encodePoint(h,run.ghostAfter);
            h.byte(run.direction);
        }
    }
    h.u64(uint64_t(c.sink.size()));
    for(const auto& s:c.sink){h.u16(s.id);h.u64(s.removed);}
    h.u64(uint64_t(c.invalidated.size()));
    for(const auto& f:c.invalidated){
        h.u64(f.fieldEpoch);encodeKey(h,f.owner);
        for(const auto& stamp:f.halo)encodeStamp(h,stamp);
        encodePoint(h,f.start);h.byte(f.direction);h.u64(f.originRevision);
    }
    return h.finish();
}
} // namespace pwg::field::a2::j1prep
