#include "WorldField/Persistence/F5ProductColdReceipt.h"
#include <iostream>
#include <stdexcept>
namespace F=pwg::field;
namespace Q=F::a2::f5;
int main(){
    size_t checks=0;
    auto check=[&](bool v){if(!v)throw std::runtime_error("check "+std::to_string(checks+1));++checks;};
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
    check(bool(reg));
    // Externally pinned native CP11 ACK witness, not synthetic state.
    std::string hex="504d4635020003000000000000008defe717baea7f3728be3fbc900f042d083edceb9789c3286c0d5ab66ef320d0ce31ec72e345ada25157d8212ca82c637f3f0205dcbb999c959e2914729c314f020007000b000000000000002a000b00000000000000d447e326e907230b5f56b07edc544f607aa3e28d4787bfa969764a7823628ca4";
    const std::string prefix="3268,3600,";
    auto parsed=Q::ProductColdReceipt::Parse(prefix+hex,*reg);
    check(bool(parsed));check(parsed->first==3268);check(parsed->budget==3600);check(parsed->head.tx==3);
    const auto* ledger=parsed->head.ledger.generalized();
    check(ledger&&ledger->count==2);check(ledger->entries[0]==Q::LedgerTotal{7,11});check(ledger->entries[1]==Q::LedgerTotal{42,11});
    auto asHex=[](std::span<const uint8_t> v){
        std::string s;const char* h="0123456789abcdef";
        for(auto b:v){s.push_back(h[b>>4]);s.push_back(h[b&15]);}
        return s;
    };
    auto encoded=Q::encodeWitnessV2(parsed->head,*reg);check(encoded&&asHex(*encoded)==hex);
    for(size_t n=0;n<hex.size();++n){
        auto bad=hex;bad[n]=bad[n]=='0'?'1':'0';
        check(!Q::ProductColdReceipt::Parse(prefix+bad,*reg));
    }
    for(size_t n=0;n<hex.size();++n)check(!Q::ProductColdReceipt::Parse(prefix+hex.substr(0,n),*reg));
    for(std::string bad:{"","0,","3268,0,","03268,3600,","-1,3600,","2147483647,1,","2147483646,2,","18446744073709551616,1,","3268,3600,extra,"})
        check(!Q::ProductColdReceipt::Parse(bad+hex,*reg));
    check(!Q::ProductColdReceipt::Parse(prefix+hex+"00",*reg));
    auto legacy=Q::marker(Q::ManifestMagic,2,parsed->head.record,parsed->head.root,Q::Ledger{11,11});
    check(!Q::ProductColdReceipt::Parse(prefix+asHex(legacy),*reg));
    auto bad=parsed->head;bad.tx=1;
    auto one=Q::marker(Q::ManifestMagic,bad.tx,bad.record,bad.root,bad.ledger);
    check(!Q::ProductColdReceipt::Parse(prefix+asHex(one),*reg));
    bad=parsed->head;bad.tx=Q::MaxTransactions+1;
    check(!Q::ProductColdReceipt::Parse(prefix+asHex(Q::marker(Q::ManifestMagic,bad.tx,bad.record,bad.root,bad.ledger)),*reg));
    bad=parsed->head;bad.ledger.generalized()->entries[1].id=7;
    check(!Q::ProductColdReceipt::Parse(prefix+asHex(Q::marker(Q::ManifestMagic,bad.tx,bad.record,bad.root,bad.ledger)),*reg));
    bad=parsed->head;bad.ledger.generalized()->entries[1].id=99;
    check(!Q::ProductColdReceipt::Parse(prefix+asHex(Q::marker(Q::ManifestMagic,bad.tx,bad.record,bad.root,bad.ledger)),*reg));
    auto other=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true}});
    check(bool(other)&&!Q::ProductColdReceipt::Parse(prefix+hex,*other));
    std::cout<<"F5 product cold receipt PASS "<<checks<<" checks; CP11 ACK witness exact\n";
}
