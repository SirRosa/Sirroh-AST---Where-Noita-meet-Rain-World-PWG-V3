#pragma once
#include <cstdint>
#include <limits>
#include <optional>

namespace d32::terrain::f5start {
// Pilot only. Reservation is bound to an actual future native frame.
// Before release, the domain has not stepped and no pawn owns a D32 seed.
inline constexpr int32_t Lead=90;
enum class Decision:uint8_t{Wait,Release,Reject};
inline std::optional<int32_t> reserve(int32_t next) noexcept{
    if(next<0||next>std::numeric_limits<int32_t>::max()-Lead-1)return {};
    return next+Lead;
}
inline Decision atBoundary(int32_t native,int64_t reserved,uint64_t tick,
                          bool context,bool prepared)noexcept{
    if(!context||tick||native<0||reserved<0||
       reserved>=std::numeric_limits<int32_t>::max()||native>reserved)return Decision::Reject;
    if(native<reserved)return Decision::Wait;
    return prepared?Decision::Release:Decision::Reject;
}
}
