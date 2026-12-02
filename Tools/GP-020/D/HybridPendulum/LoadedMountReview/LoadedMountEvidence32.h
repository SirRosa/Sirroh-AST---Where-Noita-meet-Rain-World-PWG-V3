#pragma once
// H-owned read-only cross-check at an actual attached owner's completed
// frame. Uses D9 CP86 classifier verbatim. This is NOT a structural
// transaction, a detach/rebind grant, a grip release or a successor profile.
#include "AnchorPlan32.h"
#include "RetainedPhysicalWitnessGenerated32.h"
#include "Physics2D/GP020HybridPendulum/Presentation32.h"
namespace d32::hybrid {
namespace h3=terrain::j3::h3review;
struct LoadedMountEvidence {
    h3::Plan canonical;
    PhysicalSuccessorWitness physical;
    std::array<Key,2> loadedMembers{};
};
inline std::optional<LoadedMountEvidence> reviewLoadedMount(
    const World& w,const terrain::JointRuntime& runtime,const Descriptor& d,
    const topology::Registry& registry,const terrain::j3::Roster& roster,
    uint64_t recipient,const pwg::j1::ContentLease& candidate) {
    auto owner=runtime.selectedAttached();auto active=runtime.bundle();
    auto layout=describe(d);
    if(!owner||!active||!active->bound||!layout||!runtime.interactive()||
       owner->domainEpoch!=d.epoch||owner->group.id!=d.group||
       owner->binding.generation!=d.generation||owner->semanticFeature!=d.feature||
       active->bound->id.content.geometryRevision!=d.geometryRevision||
       owner->group.bodies!=layout->group.bodies||owner->group.joints!=layout->group.joints||
       !owner->fixedContent||*owner->fixedContent!=active->bound->id.content.digest||
       !nearXZ(owner->bodies[0].pose.p,d.anchor)||!nearScalar(owner->surface.x,d.anchor.x)||
       owner->surface.z-d.anchor.z<3.f||owner->surface.z-d.anchor.z>10.f)return {};
    const auto key=runtime.support(owner->feature,active);
    if(!key||*key!=owner->binding.anchorFeature)return {};
    const auto feature=std::find_if(active->features.begin(),active->features.end(),
        [&](const auto& v){return v.feature==owner->feature&&v.key==*key;});
    if(feature==active->features.end())return {};
    const auto packet=runtime.captureSelected(registry,recipient,roster);
    if(!packet||packet->seed.frame!=w.tick()||packet->seed.revision!=w.rev())return {};
    const CommittedIdentity id{d.epoch,w.tick(),w.rev(),d.geometryRevision,
        active->bound->id.content.origin.revision,d.group,d.generation,d.feature,recipient,packet->seed.nativeOrigin};
    auto pair=projectCommitted(d,packet->seed,id,topology::Assembly::HybridPendulum);
    auto physical=observeSuccessorPhysical(w,d,true);
    if(!pair||!physical||!exactPose(pair->rod,physical->bodies[0].pose)||
       !exactPose(pair->payload,physical->bodies[1].pose))return {};
    auto canonical=h3::classify(active,*feature,owner->surface,candidate);
    if(canonical.disposition==h3::Disposition::Invalid)return {};
    LoadedMountEvidence out{canonical,*physical,{}};
    // Actual positive contact load only. This does not account for held
    // action tickets; the common/AST owner MUST still prove closure.
    for(size_t i=0;i<roster.size();++i){
        auto g=w.ground(roster[i].capsule);
        if((g.support==layout->bodies[1].key||g.support==layout->bodies[2].key)&&g.normalImpulse>0)
            out.loadedMembers[i]=roster[i].capsule;
    }
    return out;
}
}
