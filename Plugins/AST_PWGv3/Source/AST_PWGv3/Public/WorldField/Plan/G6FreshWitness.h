#pragma once
#include "WorldField/Publication.h"

namespace pwg::gp060 {
inline constexpr uint64_t FreshFixtureGeneratorHash=0x4750303630465245ULL;
inline constexpr uint64_t FreshWideGeneratorHash=0x4750303630574944ULL;
inline constexpr uint64_t RuleGeneratedHash=0x52363047454e31ULL;
inline constexpr uint64_t GuidedWorldHash=0x5236304755494431ULL;
inline constexpr uint64_t GuidedEgressWorldHash=0x5236304547525331ULL;
inline bool isGeneratedWitnessHash(uint64_t h){
    return h==FreshFixtureGeneratorHash||h==FreshWideGeneratorHash||h==RuleGeneratedHash||h==GuidedWorldHash||h==GuidedEgressWorldHash;
}

struct SemanticPixelAnchor {
    double x,z;
    field::MaterialId material;
    bool solid;
};
// Select material/air witnesses from a continuous admitted snapshot. These
// are geometry-derived controls for a new scene, not replacements for the
// existing fixed-layout course checks. Camera projection and actual pixel
// comparison belong to the existing viewport witness.
inline std::optional<std::array<SemanticPixelAnchor,15>> freshFixtureAnchors(
    const std::shared_ptr<const field::Snapshot>& snapshot) {
    if(!snapshot)return {};
    const auto identity=snapshot->config().generatorHash;
    if(!isGeneratedWitnessHash(identity)) return {};
    const auto& c=snapshot->config();
    if(!c.valid()||c.cellCmDenominator!=1||
       !((c.side==128&&c.cellCmNumerator==10)||(c.side==256&&c.cellCmNumerator==5))) return {};
    const auto pitch=int32_t(c.cellCmNumerator);
    std::array<SemanticPixelAnchor,15> result{};
    size_t matter=0,air=0;
    const auto materialAt=[&](int32_t x,int32_t z)->std::optional<field::MaterialId> {
        const auto a=field::address(x,z,c.side);
        if(!a||!snapshot->derived(a->chunk)) return {};
        const auto i=snapshot->chunks().find(a->chunk);
        if(i==snapshot->chunks().end()||!i->second) return {};
        return i->second->at(a->x,a->z);
    };
    // Sweep evenly across the visible core in world centimeters. Each sample
    // tracks a 3x3 material-uniform neighborhood, independent of profile.
    const bool joined=identity==FreshWideGeneratorHash&&snapshot->derived({2,0});
    const int32_t minX=joined?-1000:identity==FreshWideGeneratorHash?-2150:-960;
    const int32_t maxX=joined?3450:identity==FreshWideGeneratorHash?2150:960;
    const int32_t stride=identity==FreshWideGeneratorHash?190:112;
    for(int32_t z=400;z>=-760;z-=80) for(int32_t x=minX;x<=maxX;x+=stride) {
        const auto px=x/pitch,pz=z/pitch;
        const auto id=materialAt(px,pz);
        const auto* def=id?snapshot->registry().find(*id):nullptr;
        if(!def||(def->solid?matter==12:air==3)) continue;
        bool uniform=true;
        const auto pad=std::max(1,18/pitch);
        for(int32_t dz:{-pad,0,pad}) for(int32_t dx:{-pad,0,pad})
            uniform &= materialAt(px+dx,pz+dz)==id;
        if(!uniform) continue;
        const auto slot=def->solid?matter++:12+air++;
        result[slot]={(double(px)+.5)*pitch,(double(pz)+.5)*pitch,*id,def->solid};
        if(matter==12&&air==3) return result;
    }
    return {};
}
}
