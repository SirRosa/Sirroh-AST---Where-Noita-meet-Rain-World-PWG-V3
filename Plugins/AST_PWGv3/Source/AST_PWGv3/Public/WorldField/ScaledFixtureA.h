#pragma once
#include "WorldField/ActiveSetA.h"
#include "Integration/GP020GP030J1.h"
namespace pwg::field::a2::scaledfixture {
inline std::optional<pwg::field::a2::ActiveSet> SelectFixture(pwg::field::Config& C,uint16_t Side){
    if(Side!=0&&Side!=128&&Side!=256)return {};
    C.side=Side?Side:uint16_t(128);C.cellCmNumerator=C.side==256?5:10;C.cellCmDenominator=1;
    if(!Side)return pwg::field::a2::ActiveSet::legacy();
    return pwg::field::a2::ActiveSet::create(C,{{-1,-1},{-1,0},{0,-1},{0,0}},512);
}
inline pwg::j1::FixtureLimits FixtureLimits(const pwg::field::a2::ActiveSet& A){
    return A.isLegacy()?pwg::j1::FixtureLimits{}:pwg::j1::FixtureLimits{A.owners().size(),A.resident().size(),A.maxRuns(),A.cells(),1};
}
}
