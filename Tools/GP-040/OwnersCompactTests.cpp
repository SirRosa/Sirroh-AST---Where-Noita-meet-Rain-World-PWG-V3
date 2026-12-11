#include "Physics2D/GP020Terrain/J3NPCompact32.h"
#include <iostream>
#include <fstream>
#include <iterator>
#include <random>
#include <chrono>
#include <cstdlib>
namespace C=d32::terrain::j3::npcompact;
namespace W=d32::wire;
int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;return 1;}}while(false)
int main(){
    using namespace C;
    constexpr auto m=Mode::TraversalOwnersScaled;
    for(auto other:{Mode::Attached,Mode::Scaled,Mode::TraversalScaled}){
        CHECK(archiveCodec(Version,other)&&!archiveCodec(OwnersVersion,other)&&!archiveCodec(3,other));
    }
    CHECK(archiveCodec(Version,m)&&archiveCodec(OwnersVersion,m)&&!archiveCodec(0,m));
    std::mt19937 rng(1709);
    for(size_t n:{size_t(W::HeaderBytes),size_t(129),size_t(512),size_t(4624),std::min(rawCap(m),size_t(65535))}){
        for(int pattern=0;pattern<4;++pattern){
            if(n<W::HeaderBytes)continue;
            Bytes raw(n);
            for(size_t i=0;i<n;++i)raw[i]=pattern==0?uint8_t(rng()):pattern==1?0:pattern==2?uint8_t(i%7):uint8_t(i%29==0?rng():0);
            auto old=pack(raw,m),p=packOwners(raw);CHECK(old&&p);
            CHECK(unpack(*old,n,m)==std::optional<Bytes>(raw));CHECK(unpackOwners(*p,n)==std::optional<Bytes>(raw));
            CHECK(packOwners(raw)==p);
            auto truncated=*p;truncated.pop_back();CHECK(!unpackOwners(truncated,n));
            auto trailing=*p;trailing.push_back(128);CHECK(!unpackOwners(trailing,n));
            CHECK(!unpackOwners(*p,n-1));
        }
    }
    CHECK(!unpackOwners(Bytes{192,0,0},W::HeaderBytes));
    CHECK(!unpackOwners(Bytes{192,1,0},W::HeaderBytes));
    CHECK(!unpackOwners(Bytes{192,1},W::HeaderBytes));
    CHECK(!unpackOwners(Bytes{127},W::HeaderBytes));
    CHECK(!packOwners(Bytes(W::HeaderBytes-1)));
    CHECK(!packOwners(Bytes(rawCap(m)+1)));
    for(int side:{128,256}){
        std::ifstream stream("D:/0 Sirro/Reports/GP-040-A/CP550/"+std::to_string(side)+"-cutover.bin",std::ios::binary);
        CHECK(stream.good());Bytes data((std::istreambuf_iterator<char>(stream)),{});
        CHECK(data.size()>13);
        auto u32=[&](size_t k){return uint32_t(data[k])|(uint32_t(data[k+1])<<8)|(uint32_t(data[k+2])<<16)|(uint32_t(data[k+3])<<24);};
        const auto a=u32(5),b=u32(9);CHECK(size_t(a)+b+13==data.size());
        for(auto raw:{std::span<const uint8_t>(data).subspan(13,a),std::span<const uint8_t>(data).subspan(13+a,b)}){
            CHECK(W::detail::parseEnvelope(raw,W::Profile::Legacy,W::transport::Profile::Scaled,W::TraversalReceipt::Version2Owners));
            auto old=pack(raw,m),p=packOwners(raw);CHECK(old&&p&&p->size()<old->size());
            auto decoded=unpackOwners(*p,raw.size());CHECK(decoded&&std::equal(decoded->begin(),decoded->end(),raw.begin()));
            constexpr int N=500;
            const auto t=std::chrono::steady_clock::now();size_t count=0;
            for(int i=0;i<N;++i){auto e=packOwners(raw);CHECK(e&&*e==*p);count+=e->size();}
            const auto t2=std::chrono::steady_clock::now();
            for(int i=0;i<N;++i){auto e=unpackOwners(*p,raw.size());CHECK(e&&*e==*decoded);count+=e->size();}
            const auto t3=std::chrono::steady_clock::now();
            std::cout<<"NP10_COMPACT profile="<<side<<" raw="<<raw.size()<<" v1="<<old->size()<<" v2="<<p->size()
                <<" pack_us="<<std::chrono::duration<double,std::micro>(t2-t).count()/N
                <<" unpack_us="<<std::chrono::duration<double,std::micro>(t3-t2).count()/N<<" bytes_checked="<<count<<std::endl;
        }
    }
    std::cout<<"PASS "<<checks<<" focused codec checks\n";
}
