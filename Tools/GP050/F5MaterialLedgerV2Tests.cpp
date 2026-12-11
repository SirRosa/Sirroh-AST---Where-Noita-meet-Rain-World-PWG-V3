#include "WorldField/GP050/F5MaterialLedgerV2.h"
#include <cstdio>
#include <cstdlib>
namespace F=pwg::field;namespace V=F::a2::f5v2;namespace J=pwg::j1;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d %s\n",__LINE__,#x);std::exit(1);}}while(0)
int main(){
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},
       {42,2,1,1000,10,1,0,true},{123,3,1,1500,15,2,0,true}});
    CHECK(reg);
    V::Ledger ledger;
    const std::array<J::SinkCount,2> one{{{7,5},{123,9}}},two{{{7,3},{42,2}}};
    const std::array<J::SinkCount,1> three{{{123,4}}};
    auto a=V::add(ledger,one,*reg);CHECK(a);auto b=V::add(*a,two,*reg);CHECK(b);
    auto c=V::add(*b,three,*reg);CHECK(c);
    const V::Ledger expected{{7,8},{42,2},{123,13}};CHECK(*c==expected);
    auto bytes=V::encode(2,*c,*reg);CHECK(bytes&&bytes->size()==32);
    CHECK(V::decode(2,*bytes,*reg)==expected);CHECK(!V::decode(1,*bytes,*reg));CHECK(!V::decode(3,*bytes,*reg));
    auto shortBytes=*bytes;shortBytes.pop_back();CHECK(!V::decode(2,shortBytes,*reg));
    auto bad=*bytes;bad[12]=7;bad[13]=0;CHECK(!V::decode(2,bad,*reg));
    bad=*bytes;bad[12]=99;bad[13]=0;CHECK(!V::decode(2,bad,*reg));
    bad=*bytes;bad[12]=1;bad[13]=0;CHECK(!V::decode(2,bad,*reg));
    const std::array<J::SinkCount,1> overflow{{{7,UINT64_MAX}}},unknown{{{99,1}}},air{{{0,1}}};
    CHECK(!V::add(*c,overflow,*reg));CHECK(!V::add(*c,unknown,*reg));CHECK(!V::add(*c,air,*reg));
    const std::array<J::SinkCount,2> duplicate{{{7,1},{7,2}}},unsorted{{{42,1},{7,1}}};
    CHECK(!V::add(*c,duplicate,*reg));CHECK(!V::add(*c,unsorted,*reg));CHECK(*c==expected);
    std::puts("PASS R1 candidate ledger codec: three sink deltas/three MaterialId, exact totals, explicit version, atomic overflow and malformed rejection; F5 integration NOT_RUN");
}
