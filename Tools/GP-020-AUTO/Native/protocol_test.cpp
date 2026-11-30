#include "PWGv3AutoProtocol.h"
#include <cassert>
#include <iostream>
using namespace PWGAutoProtocol;
int main() {
    Identity i{"run","host","nonce","pawn",1,101,2,3};
    Command c{i,"gameplay","hold","D",1,1,10000,5000,2000};
    assert(!Check(c,i,0,10010,true));
    assert(LeaseMs(c,14500)==500);
    assert(Check(c,i,1,10010,true));
    auto x=c;x.id.role="client";assert(Check(x,i,0,10010,true));
    x=c;x.id.nonce="other";assert(Check(x,i,0,10010,true));
    x=c;x.id.pid++;assert(Check(x,i,0,10010,true));
    x=c;x.id.attempt++;assert(Check(x,i,0,10010,true));
    x=c;x.id.pawnEpoch++;assert(Check(x,i,0,10010,true));
    x=c;x.id.readyEpoch++;assert(Check(x,i,0,10010,true));
    x=c;x.id.pawn="old";assert(Check(x,i,0,10010,true));
    assert(Check(c,i,0,15000,true));assert(Check(c,i,0,9700,true));
    assert(!Check(c,i,0,9750,true));
    assert(Check(c,i,0,10010,false));
    x=c;x.phase="panel";assert(Check(x,i,0,10010,true));
    x=c;x.key="F8";assert(Check(x,i,0,10010,true));
    x=c;x.key="F9";assert(Check(x,i,0,10010,true));
    x=c;x.lease=2001;assert(Check(x,i,0,10010,true));
    x=c;x.ttl=5001;assert(Check(x,i,0,10010,true));
    x=c;x.op="release";x.lease=0;assert(!Check(x,i,0,10010,true));
    x=c;x.op="cancel";x.lease=0;x.key="";assert(!Check(x,i,0,10010,true));
    x.op="capture";assert(!Check(x,i,0,10010,true));
    x.op="console";assert(Check(x,i,0,10010,true));
    x=c;x.seq=513;assert(Check(x,i,0,10010,true));
    std::cout<<"24 protocol assertions PASS\n";
}
