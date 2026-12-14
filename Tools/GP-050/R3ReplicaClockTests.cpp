#include "WorldField/GP050/R3ToolClock.h"
#include <iostream>
using namespace pwg::gp050::fresh;
namespace J=pwg::j1;
int main(){
    J::ActivationId old{},next{};
    old.content.request.domainEpoch=1;
    old.completedDomainTick=5496;old.activationTick=5497;old.nativeOutputFrame=8935;
    next.content.request.domainEpoch=2;
    next.completedDomainTick=7277;next.activationTick=7278;next.nativeOutputFrame=3819;
    const J::CheckpointStamp fresh{2,5498,2040};
    int n=0;
    auto check=[&](bool ok){++n;if(!ok)throw n;};
    try{
        check(replicaNativeSuccessor(old,next,&fresh));
        check(!replicaNativeSuccessor(old,next));
        auto wrong=next;wrong.nativeOutputFrame++;check(!replicaNativeSuccessor(old,wrong,&fresh));
        wrong=next;wrong.content.request.domainEpoch=3;check(!replicaNativeSuccessor(old,wrong,&fresh));
        wrong=next;wrong.completedDomainTick=5497;wrong.activationTick=5498;check(!replicaNativeSuccessor(old,wrong,&fresh));
        wrong=next;wrong.activationTick++;check(!replicaNativeSuccessor(old,wrong,&fresh));
        auto stamp=fresh;stamp.domainEpoch=1;check(!replicaNativeSuccessor(old,next,&stamp));
        stamp=fresh;stamp.sameDomainCompacted=true;check(!replicaNativeSuccessor(old,next,&stamp));
        stamp=fresh;stamp.nativeFrame=-1;check(!replicaNativeSuccessor(old,next,&stamp));
        stamp=fresh;stamp.nativeFrame=INT32_MAX-1;check(!replicaNativeSuccessor(old,next,&stamp));
        stamp=fresh;stamp.domainTick=5497;check(!replicaNativeSuccessor(old,next,&stamp));
        auto same=next;same.content.request.domainEpoch=1;check(!replicaNativeSuccessor(old,same,&fresh));
        same.nativeOutputFrame=8936;check(replicaNativeSuccessor(old,same,&fresh));
        auto subsequent=next;subsequent.nativeOutputFrame++;check(replicaNativeSuccessor(next,subsequent));
        subsequent.nativeOutputFrame=next.nativeOutputFrame;check(!replicaNativeSuccessor(next,subsequent));
        std::cout<<"R3_REPLICA_CLOCK_PASS "<<n<<"/15\n";return 0;
    }catch(int failure){std::cerr<<"R3_REPLICA_CLOCK_FAIL "<<failure<<"\n";return 1;}
}
