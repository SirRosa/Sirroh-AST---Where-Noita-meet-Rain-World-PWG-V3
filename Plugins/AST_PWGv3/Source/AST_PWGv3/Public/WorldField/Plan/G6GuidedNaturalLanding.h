#pragma once
#include "WorldField/Plan/G6GuidedWindow.h"
#include "WorldField/Plan/G6NaturalLandingCaps.h"
#include "Traversal/CapsuleClearance.h"
#include <cmath>

namespace pwg::gp060 {
// Propose a constrained edit on an existing generated edge. The required
// validation callback sees the complete candidate, never a fake flat collider.
// It owns admission (including spawn, collision, original action and route).
// The approved input and default generator are not modified.
template<class Verify>
std::optional<GuidedWindow128> chooseGuidedNaturalLanding(const GuidedWindow128& original,
    traversal::Vec2 front,int inward,int lift,Verify verify){
    using W=GuidedWindow128;
    if(!front.finite()||original.voxels.size()!=size_t(W::w)*W::h||
       std::abs(front.x)>1280.||std::abs(front.z)>2500.||lift< -W::h||lift>W::h||
       (inward!=1&&inward!=-1))return {};
    const int xa=int(std::lround(front.x/10.)),za=int(std::lround(front.z/10.));
    if(std::abs(xa*10.-front.x)>.001||std::abs(za*10.-front.z)>.001)return {};
    const int face=xa-W::left*W::side,row=za-W::bottom*W::side-lift-1;
    const auto at=[&](int x,int y){return original.voxels[size_t(y)*W::w+x]!=0;};
    std::optional<GuidedWindow128> accepted;
    std::vector<uint8_t> oldAir,oldRock;
    const auto caps=chooseNaturalLandingCaps(W::w,W::h,face,row,inward,at,[&](const auto& cut){
        if(cut.empty()){
            if(!verify(original,cut))return false;
            accepted=original;return true;
        }
        auto candidate=original;
        constexpr int spawnColumn=-40-W::left*W::side;
        for(const auto& bit:cut){
            const int x=inward>0?face+bit.first:face-1-bit.first;
            if(x==spawnColumn||bit.count!=1)return false;
            candidate.voxels[size_t(bit.row)*W::w+x]=0;
        }
        if(oldAir.empty()){
            oldAir=guided::boundaryReach(original.voxels,W::w,W::h,false);
            oldRock=guided::boundaryReach(original.voxels,W::w,W::h,true);
        }
        const auto air=guided::boundaryReach(candidate.voxels,W::w,W::h,false);
        const auto rock=guided::boundaryReach(candidate.voxels,W::w,W::h,true);
        candidate.fingerprint=14695981039346656037ULL;
        for(size_t i=0;i<candidate.voxels.size();++i){
            const auto v=candidate.voxels[i],was=original.voxels[i];
            if((v&&oldRock[i]&&!rock[i])||(!v&&(oldAir[i]||was)&&!air[i]))return false;
            candidate.fingerprint=(candidate.fingerprint^v)*1099511628211ULL;
        }
        if(!verify(candidate,cut))return false;
        accepted=std::move(candidate);return true;
    });
    return caps?std::move(accepted):std::nullopt;
}
} // namespace pwg::gp060
