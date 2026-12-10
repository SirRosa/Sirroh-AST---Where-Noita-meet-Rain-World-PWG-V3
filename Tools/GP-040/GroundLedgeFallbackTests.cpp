#include "Traversal/GroundLedgeTrace.h"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace pwg::traversal;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<'\n';return EXIT_FAILURE;}}while(false)
int main(){
    for(bool groundKnown:{false,true})for(bool groundHit:{false,true})
    for(bool pathKnown:{false,true})for(bool pathHit:{false,true})
    for(double error:{0.,24.999,25.,25.001,-1.,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}){
        const auto actual=originalGroundLedgeEligibility(groundKnown,groundHit,pathKnown,pathHit,error);
        const bool known=groundKnown&&pathKnown&&(!pathHit||(std::isfinite(error)&&error>=0.));
        CHECK(actual.has_value()==known);
        if(known)CHECK(*actual==(groundHit&&pathHit&&error<25.));
    }
    const std::optional<bool> states[]={std::nullopt,false,true};
    GroundLedgeFallbackEvidence empty;
    CHECK(!empty.completeMiss());
    for(auto first:states)for(auto second:states)for(auto third:states){
        GroundLedgeFallbackEvidence ev;
        ev.observe(first);CHECK(ev.completeMiss()==(first==false));
        ev.observe(second);CHECK(ev.completeMiss()==(first==false&&second==false));
        ev.observe(third);CHECK(ev.completeMiss()==(first==false&&second==false&&third==false));
    }
    // Valid complete negative is distinct from an unavailable proof; a
    // later chooser/root/ACK denial never changes the eligible observation.
    GroundLedgeFallbackEvidence miss,unknown,eligible;
    miss.observe(originalGroundLedgeEligibility(true,true,true,true,26.));
    CHECK(miss.completeMiss());
    unknown.observe(originalGroundLedgeEligibility(true,true,false,false,0.));
    CHECK(!unknown.completeMiss());
    eligible.observe(originalGroundLedgeEligibility(true,true,true,true,24.));
    eligible.observe(false);CHECK(!eligible.completeMiss());
    // Preserve original exact trace boundary and complete-miss distinction.
    for(int side:{-1,1}){
        CHECK(originalGroundLedgeTrace(side*200.,116.,side*100.,240.,side,150.)==true);
        CHECK(originalGroundLedgeTrace(side*200.,116.,side*100.,290.,side,150.)==false);
        CHECK(!originalGroundLedgeTrace(side*200.,116.,side*100.,240.,0,150.));
    }
    std::cout<<"GROUND_LEDGE_FALLBACK_PASS "<<checks<<'\n';
    return EXIT_SUCCESS;
}
