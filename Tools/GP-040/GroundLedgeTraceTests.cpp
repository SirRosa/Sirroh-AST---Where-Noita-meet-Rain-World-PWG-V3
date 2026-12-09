#include "Traversal/GroundLedgeTrace.h"
#include <cassert>
#include <limits>
#include <iostream>
using pwg::traversal::originalGroundLedgeTrace;
int main(){
    for(int s:{-1,1}){
        auto hit=[&](double forward,double z,double reach){auto r=originalGroundLedgeTrace(0,116,-s*forward,z,s,reach);assert(r.has_value());return *r;};
        assert(hit(310,260,300));
        assert(hit(80,270,75));
        assert(!hit(80,290,75));
        assert(!hit(310,290,300));
        assert(hit(335,251,300));
        assert(!hit(335.01,251,300));
        assert(hit(300,286,300));
        assert(!hit(300,286.01,300));
        assert(!hit(-1,116,300));
        assert(!hit(336,116,300));
        assert(hit(100,166,75));
        assert(!hit(100.01+10,166,75));
    }
    assert(!originalGroundLedgeTrace(0,116,80,270,0,75).has_value());
    assert(!originalGroundLedgeTrace(0,116,80,270,-1,301).has_value());
    assert(!originalGroundLedgeTrace(0,116,80,std::numeric_limits<double>::quiet_NaN(),-1,75).has_value());
    std::cout << "CP494 exact original ground capsule envelope 27/27 PASS\n";
}
