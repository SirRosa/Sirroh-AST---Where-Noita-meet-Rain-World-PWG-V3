#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
#include <iostream>
#include <random>
#include <chrono>
namespace P=d32::terrain::j3;
using TP=pwg::j3transport::Profile;
using Bytes=std::vector<uint8_t>;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<std::endl;return 1;}}while(false)
static Bytes prefix(uint8_t version,size_t size){
    Bytes b{'J','3','R',version};
    for(unsigned n=0;n<4;++n)b.push_back(uint8_t(size>>(8*n)));
    b.insert(b.end(),{3,'P','W','F','3'});return b;
}
int main(){
    for(size_t width:{size_t(1),size_t(2)})for(size_t n:{size_t(3),size_t(64),size_t(65),size_t(66),size_t(67),size_t(65534),size_t(65535),size_t(65536),size_t(131073)}){
        Bytes raw{'P','W','F','3'};for(size_t i=0;i<n;++i){raw.push_back(13);if(width==2)raw.push_back(29);}
        auto packed=P::packRepairField(raw,true,TP::Scaled);CHECK(packed&&packed->size()<=raw.size());
        CHECK(P::unpackRepairField(*packed,true,TP::Scaled)==raw);
        CHECK(P::packRepairField(raw,false,TP::Scaled)==raw);
        if(P::packedRepairField(*packed)){
            CHECK((*packed)[3]==2);
            CHECK(!P::unpackRepairField(*packed,true,TP::Legacy));
            CHECK(!P::unpackRepairField(*packed,false,TP::Scaled));
            auto trunc=*packed;trunc.pop_back();CHECK(!P::unpackRepairField(trunc,true,TP::Scaled));
            auto extra=*packed;extra.insert(extra.end(),{0,99});CHECK(!P::unpackRepairField(extra,true,TP::Scaled));
        }
    }
    // Known v1 wire form: 66 repetitions of a nonidentical pair. No v2
    // extension in legacy, and scaled can still receive original v1 snapshot.
    Bytes legacy{'P','W','F','3'};for(int i=0;i<66;++i)legacy.insert(legacy.end(),{17,23});
    auto old=prefix(1,legacy.size());old.insert(old.end(),{255,17,23});
    CHECK(P::packRepairField(legacy,true,TP::Legacy)==old);
    CHECK(P::unpackRepairField(old,true,TP::Legacy)==legacy);
    CHECK(P::unpackRepairField(old,true,TP::Scaled)==legacy);
    auto v2=prefix(2,136);v2.insert(v2.end(),{255,66,0,17,23});
    CHECK(P::unpackRepairField(v2,true,TP::Scaled)==legacy);
    CHECK(!P::unpackRepairField(v2,true,TP::Legacy));
    auto invalid=v2;invalid[14]=65;CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    invalid=v2;invalid[14]=0;CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    invalid=v2;invalid[14]=255;invalid[15]=255;CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    invalid=v2;invalid.resize(15);CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    invalid=v2;invalid[3]=3;CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    invalid=v2;invalid[7]=0x80;CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    invalid=v2;invalid[9]='X';CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    invalid=v2;invalid[4]=135;CHECK(!P::unpackRepairField(invalid,true,TP::Scaled));
    std::mt19937 rng(17031);
    for(int t=0;t<300;++t){
        Bytes data{'P','W','F','3'};
        size_t length=100+rng()%32768;
        while(data.size()<length){
            const auto a=uint8_t(rng()),b=uint8_t(rng());auto n=std::min<size_t>(1+rng()%512,length-data.size());
            if(t%3==0)for(size_t j=0;j<n;++j)data.push_back(uint8_t(rng()));
            else for(size_t j=0;j<n;++j)data.push_back(j%2?a:b);
        }
        for(auto profile:{TP::Legacy,TP::Scaled}){
            auto packed=P::packRepairField(data,true,profile);CHECK(packed&&packed->size()<=data.size());
            CHECK(P::unpackRepairField(*packed,true,profile)==data);
        }
    }
    Bytes max{'P','W','F','3'};max.resize(pwg::j3transport::field(TP::Scaled),0);
    auto begin=std::chrono::steady_clock::now();
    auto packed=P::packRepairField(max,true,TP::Scaled);
    auto mid=std::chrono::steady_clock::now();
    CHECK(packed&&packed->size()<1024&&P::unpackRepairField(*packed,true,TP::Scaled)==max);
    auto end=std::chrono::steady_clock::now();
    std::cout<<"CAP raw="<<max.size()<<" packed="<<packed->size()<<" encode_us="<<std::chrono::duration_cast<std::chrono::microseconds>(mid-begin).count()<<" decode_us="<<std::chrono::duration_cast<std::chrono::microseconds>(end-mid).count()<<std::endl;
    max.push_back(0);CHECK(!P::packRepairField(max,true,TP::Scaled));
    CHECK(!P::unpackRepairField(max,true,TP::Scaled));
    CHECK(!P::packRepairField(Bytes{1,2,3,4},true,TP::Scaled));
    CHECK(!P::unpackRepairField(Bytes{1,2,3,4},true,TP::Scaled));
    std::cout<<"PASS "<<checks<<" packing grammar/roundtrip/legacy/cap checks"<<std::endl;
}
