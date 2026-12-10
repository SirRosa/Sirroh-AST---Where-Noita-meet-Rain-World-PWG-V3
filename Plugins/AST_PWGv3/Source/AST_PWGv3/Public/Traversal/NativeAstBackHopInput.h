#pragma once
#include <cmath>

namespace pwg::traversal {
// The fixed side camera and cardinal terrain grip meet at exactly 90 degrees.
// Preserve the original strict angular test outside that planar configuration.
inline bool NativeAstBackHopIntent(double Horizontal,double SignedYaw,bool FixedPlanarSide) {
    if(!std::isfinite(Horizontal)||!std::isfinite(SignedYaw))return false;
    const bool AwayRight=SignedYaw>90.||(FixedPlanarSide&&std::abs(SignedYaw-90.)<=.001);
    const bool AwayLeft=SignedYaw< -90.||(FixedPlanarSide&&std::abs(SignedYaw+90.)<=.001);
    return (Horizontal>.25&&AwayRight)||(Horizontal<-.25&&AwayLeft);
}
}
