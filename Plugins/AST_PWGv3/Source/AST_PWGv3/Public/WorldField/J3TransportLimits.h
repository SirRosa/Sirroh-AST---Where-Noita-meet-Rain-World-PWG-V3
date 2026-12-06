#pragma once
#include <cstddef>
#include <cstdint>

namespace pwg::j3transport {
// Negotiated locally by the authenticated admission, never by a part's size.
// V1 remains unchanged. V2 increases logical capacity, NOT UDP/bunch size.
enum class Profile:uint8_t {Legacy=1,Scaled=2};
inline constexpr size_t Part=16*1024;
inline constexpr bool valid(Profile p){return p==Profile::Legacy||p==Profile::Scaled;}
inline constexpr size_t field(Profile p){return p==Profile::Legacy?1024*1024:p==Profile::Scaled?4*1024*1024:0;}
inline constexpr size_t parts(Profile p){return field(p)/Part;}
inline constexpr size_t cutover(Profile p){return p==Profile::Legacy?8192:p==Profile::Scaled?40*1024:0;}
inline constexpr int logical(Profile p){return valid(p)?81+int(Part+cutover(p)):0;}
inline constexpr int lifetimeSeconds(Profile p){return p==Profile::Scaled?600:10;}
inline constexpr int IdleSeconds=10;
}
