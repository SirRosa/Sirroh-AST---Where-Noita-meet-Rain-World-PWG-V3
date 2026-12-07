// Keep the archive's affine clock; wait for its exact next live NP output.
// No rebasing, skipped logical frames, or imported historical pawn state.
#pragma once
#include <cstdint>
#include <climits>
#include <cmath>
namespace d32::terrain::f5recovered {
enum class Decision { Wait, Release, Deny };
inline Decision decision(int64_t native,uint64_t first,uint64_t tick,bool complete) noexcept {
    if(native<0||native>=INT32_MAX||first>=uint64_t(INT32_MAX)||!tick||
       tick>=uint64_t(INT32_MAX)-first)return Decision::Deny;
    const auto target=int64_t(first+tick);
    if(native<target)return Decision::Wait;
    if(native!=target||!complete)return Decision::Deny;
    return Decision::Release;
}
// Actual pre-admission spawn is held by native Mover. Allow only the normal
// bounded downward settling to a proven intact upper-floor support, no
// horizontal relocation, velocity import or replay into the removed seam.
inline bool settledSpawn(double x,double z,double vx,double vz,double sx,double sz,double svx,double svz,
                         double half,double top,bool supported,double nz) noexcept {
    return std::isfinite(x)&&std::isfinite(z)&&std::isfinite(vx)&&std::isfinite(vz)&&
        std::isfinite(sx)&&std::isfinite(sz)&&std::isfinite(svx)&&std::isfinite(svz)&&
        std::isfinite(half)&&std::isfinite(top)&&std::isfinite(nz)&&half>0&&supported&&nz>.9&&
        std::abs(x-sx)<=.1&&std::abs(vx)<=1&&std::abs(vz)<=1&&std::abs(svx)<=1&&std::abs(svz)<=1&&
        z-sz>=-.1&&z-sz<=12&&std::abs(sz-half-top)<=.15;
}
}
