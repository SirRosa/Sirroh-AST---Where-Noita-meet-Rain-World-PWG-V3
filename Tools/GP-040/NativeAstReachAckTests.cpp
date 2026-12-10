#include "Traversal/NativeAstReachAck.h"
#include <iostream>
#include <cstdlib>
#include <initializer_list>
using namespace pwg::traversal;
struct AckTag{unsigned sequence,digest;bool operator==(const AckTag&)const=default;};
struct Entry{AckTag Tag;unsigned Activation;std::uint64_t Start,Expires;bool Sent,Acked;};
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<'\n';return EXIT_FAILURE;}}while(false)
int main(){
    const AckTag source{17,111}, denied{19,222}, replacement{21,333};
    std::optional<Entry> latest=Entry{source,1,100,400,true,true}, retained;
    CHECK(NativeAstReachAckMatches(latest,source,1u,100));
    NativeAstRetainReachAck(retained,latest,source,1u,180);
    CHECK(NativeAstReachAckMatches(retained,source,1u,180));
    latest=Entry{denied,1,210,510,true,false};
    CHECK(!NativeAstReachAckMatches(latest,source,1u,210));
    NativeAstRetainReachAck(retained,latest,source,1u,210);
    CHECK(NativeAstReachAckMatches(retained,source,1u,210));
    latest->Acked=true;
    NativeAstRetainReachAck(retained,latest,source,1u,211);
    CHECK(NativeAstReachAckMatches(retained,source,1u,211));
    latest=Entry{replacement,1,240,540,true,true};
    NativeAstRetainReachAck(retained,latest,source,1u,240);
    CHECK(NativeAstReachAckMatches(retained,source,1u,240));
    NativeAstRetainReachAck(retained,latest,replacement,1u,241);
    CHECK(!NativeAstReachAckMatches(retained,source,1u,241));
    CHECK(NativeAstReachAckMatches(retained,replacement,1u,241));
    NativeAstRetainReachAck(retained,latest,replacement,2u,241);
    CHECK(!retained);
    for(bool sent:{false,true})for(bool ack:{false,true})
    for(unsigned digest:{111u,112u})for(unsigned lease:{1u,2u})
    for(std::uint64_t tick:{99u,100u,399u,400u}){
        std::optional<Entry> e=Entry{{17,digest},lease,100,400,sent,ack};
        CHECK(NativeAstReachAckMatches(e,source,1u,tick)==
            (sent&&ack&&digest==111&&lease==1&&tick>=100&&tick<400));
    }
    for(std::uint64_t high:{0u,17u,19u})for(std::uint64_t prior:{0u,16u,17u,19u,20u})
    for(std::uint64_t seq:{0u,17u,18u,19u,20u,21u})for(bool due:{false,true}){
        CHECK(NativeAstReachPreviewSequence(high,prior,seq,due)==
            (high!=0&&prior!=0&&prior<=high&&seq>high&&(prior==high||due)));
    }
    std::cout<<"REACH_ACK_PASS "<<checks<<'\n';
    return EXIT_SUCCESS;
}
