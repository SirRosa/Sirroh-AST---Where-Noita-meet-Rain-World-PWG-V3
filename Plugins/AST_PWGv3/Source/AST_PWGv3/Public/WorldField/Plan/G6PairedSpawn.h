#pragma once
#include "WorldField/Plan/G6TerrainSource.h"
#include "WorldField/Plan/G6CandidateSpawn.h"
#include "Traversal/FieldTraversalView.h"

namespace pwg::gp060 {
// Pick native spawn transforms from the exact published source before the
// pawn is spawned. Do not repair terrain, move a live pawn, or bypass the
// actual admission and native capsule/terrain checks on the authority.
inline std::optional<std::array<traversal::Vec2,2>> guidedPairSpawns(
    const GuidedTerrainSource& source,std::shared_ptr<const field::Registry> registry,
    uint64_t epoch,const traversal::CapsuleProfile& body){
    namespace T=traversal;
    if(!body.valid()||!registry||!epoch)return {};
    const auto& c=source.config;
    const auto& active=source.active;
    auto store=field::FieldStore::create(c,registry,source.terrain.cells,active.fieldLimits());
    if(!store)return {};
    auto prepared=store->prepare(store->read(),1,1,{},active.owners());
    if(prepared.error!=field::PublishError::None)return {};
    const auto root=prepared.prepared.preview();
    const T::View view{{c.world,epoch,256,1},1,body.revision,1,true};
    const field::a1::Origin origin{{0,0},1,2};
    std::vector<T::FieldOwnerBinding> bindings;
    for(const auto key:active.owners()){
        const auto contour=root->derived(key);
        if(!contour)return {};
        bindings.push_back({key,bindings.size()+1,contour->owner.revision,1,0});
    }
    const auto check=[&](const auto& r,const auto& o,const auto& v){
        return r==root&&o==origin&&v.receipt==view.receipt?T::Availability::Valid:T::Availability::Unavailable;
    };
    const auto geom=T::FieldTraversalView::build(root,view,origin,epoch,std::move(bindings),
        {{-1279.,0.},{1279.,1279.}},check,[](const field::Material&){return uint64_t(0);},4,
        active.maxRuns(),1048576);
    if(!geom)return {};
    std::array<T::Vec2,2> result;
    for(size_t i=0;i<result.size();++i){
        // Native GP031 pair requests the 30 cm terrain admission band.
        // Search the existing surface near each seat, then check the full
        // down-sweep and require disjoint arrival/waiting capsules.
        const double x=i==0?-400.:-200.;
        const auto ground=findStandingSpawn(view,body,*geom,{x,i==0?126.:146.},140.);
        if(!ground)return {};
        auto start=ground->capsuleCenter;
        start.z=std::max(body.halfHeightCm+40.,start.z+18.);
        if(start.z-body.halfHeightCm>130.||std::abs(start.x)+body.radiusCm>=1280.||
           (i!=0&&std::abs(result[0].x-start.x)<2.*body.radiusCm+20.)||
           T::sweepCapsulePath(view,body,{{start,0.},{ground->capsuleCenter,0.}},*geom).evidence.status!=T::Availability::Valid)
            return {};
        result[i]=start;
    }
    return result;
}
} // namespace pwg::gp060
