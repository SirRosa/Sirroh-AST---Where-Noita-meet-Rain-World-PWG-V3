#pragma once
#include "WorldField/Field.h"

namespace pwg::gp060 {
inline constexpr uint32_t ArtGridVisualVersion=3;
struct VisualDescriptor {
    uint32_t visualVersion;
    uint8_t artPixelQ; // 10 (5cm) or 5 (2.5cm)
    uint64_t visualConfigHash;
};
struct ArtGrid { uint16_t pixelsPerChunk; uint8_t artPixelQ; };

inline bool approvedArtGridField(const field::Config& f) {
    if(!f.valid()) return false;
    const auto n=uint64_t(f.cellCmNumerator),d=uint64_t(f.cellCmDenominator);
    return (f.side==128&&n==10*d)||(f.side==256&&n==5*d);
}
inline std::optional<ArtGrid> artGrid(const field::Config& f,const VisualDescriptor& visual) {
    if(!approvedArtGridField(f)||visual.visualVersion!=ArtGridVisualVersion||!visual.visualConfigHash||
       (visual.artPixelQ!=10&&visual.artPixelQ!=5)) return {};
    return ArtGrid{uint16_t(2560/visual.artPixelQ),visual.artPixelQ};
}
inline std::optional<field::Address> sampleMaterialAddress(field::Key chunk,uint16_t pixelX,
    uint16_t pixelZ,const ArtGrid& grid,const field::Config& f) {
    if(!approvedArtGridField(f)||(grid.artPixelQ!=5&&grid.artPixelQ!=10)||
       grid.pixelsPerChunk!=2560/grid.artPixelQ||
       pixelX>=grid.pixelsPerChunk||pixelZ>=grid.pixelsPerChunk) return {};
    // Represent art pixel center in quarter centimeters. Floor positive local indices;
    // global chunk key is unchanged, so there is no precision loss after rebase.
    const auto toCell=[&](uint16_t pixel) {
        const uint32_t centerQ2=(2*uint32_t(pixel)+1)*grid.artPixelQ;
        return uint16_t(centerQ2*f.side/5120);
    };
    return field::Address{chunk,toCell(pixelX),toCell(pixelZ)};
}
}
