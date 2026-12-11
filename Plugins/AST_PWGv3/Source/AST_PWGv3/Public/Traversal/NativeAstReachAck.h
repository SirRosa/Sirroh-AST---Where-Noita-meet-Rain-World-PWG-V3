#pragma once
#include <cstdint>
#include <optional>

namespace pwg::traversal {
// One retained source per roster member; the latest transfer still owns
// monotonic sequencing and all scheduled-start ACKs.
template<class Transfer,class Tag,class Activation>
bool NativeAstReachAckMatches(const std::optional<Transfer>& value,const Tag& tag,
                             const Activation& activation,std::uint64_t tick){
    return value&&value->Sent&&value->Acked&&value->Tag==tag&&
        value->Activation==activation&&value->Start<=tick&&tick<value->Expires;
}
template<class Transfer,class Tag,class Activation>
void NativeAstRetainReachAck(std::optional<Transfer>& retained,
                            const std::optional<Transfer>& latest,const Tag& tag,
                            const Activation& activation,std::uint64_t tick){
    if(NativeAstReachAckMatches(latest,tag,activation,tick))retained=latest;
    else if(!NativeAstReachAckMatches(retained,tag,activation,tick))retained.reset();
}
inline bool NativeAstReachPreviewSequence(std::uint64_t high,std::uint64_t predecessor,
                                         std::uint64_t sequence,bool latestDue){
    return high&&predecessor&&predecessor<=high&&sequence>high&&
        (predecessor==high||latestDue);
}
}
