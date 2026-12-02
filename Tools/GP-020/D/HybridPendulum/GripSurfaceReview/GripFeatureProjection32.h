#pragma once
// H-owned geometry producer for the EXISTING published traversal interface.
// This is an integration proposal, not a provider, lease owner, registry,
// clearance grant, action or constraint. Caller supplies its independently
// verified immutable binding, full committed identity and actor mapping.
#include "GripSurface32.h"
#include "Traversal/FeatureProvider.h"
namespace d32::hybrid {
namespace trav=pwg::traversal;
struct GripFeatureBinding {
    GripKey key;
    trav::Ref ref; // allocated by sole existing provider; never derive from BodyId
    uint64_t capabilities=0; // trusted action profile, not an H default
};
struct GripFeatureContext {
    CommittedIdentity identity;
    GripActorWitness actor;
    trav::View view;
    std::array<GripFeatureBinding,2> bindings;
};
// Returns records to compose with the existing complete provider snapshot.
// Never constructs a complete world view from only two points. No stored
// tokens, no new authority, no "latest" fallback, no removed tombstones.
inline std::optional<std::array<trav::FeatureSegment,2>> projectGripFeatures(
    const Descriptor& d,const topology::Seed& seed,topology::Assembly kind,
    const GripFeatureContext& bound,const CommittedIdentity& current,
    const GripActorWitness& actual,const trav::View& requested) {
    const auto& v=bound.view;
    if(!(bound.identity==current)||!current.frame||!current.origin||
       bound.actor.epoch!=actual.epoch||bound.actor.player!=actual.player||
       bound.actor.generation!=actual.generation||bound.actor.capsule!=actual.capsule||
       !requested.scope.valid()||!(requested.scope==v.scope)||!requested.coherent||!v.coherent||
       !v.profile||requested.profile!=v.profile||requested.tick!=current.frame||
       requested.scope.domainEpoch!=current.epoch||!trav::sameView(requested.tick,requested.receipt,v))return {};
    const auto& a=bound.bindings[0];const auto& b=bound.bindings[1];
    if(a.ref.owner!=b.ref.owner||a.ref.bundle!=b.ref.bundle||a.ref.generation!=b.ref.generation||
       trav::featureKey(a.ref)==trav::featureKey(b.ref))return {};
    std::array<trav::FeatureSegment,2> out;
    for(uint8_t i=0;i<2;++i){
        const auto& binding=bound.bindings[i];
        if(binding.key.slot!=i||!binding.ref.valid()||binding.ref.source!=trav::Source::Body||
           binding.ref.parameter!=0||!binding.capabilities)return {};
        auto q=reviewGripSurface(d,seed,current,kind,binding.key,actual);
        if(!q)return {};
        const auto& g=q->selection.grip;
        // World32 poses already use this committed local domain origin.
        // Do NOT subtract it a second time or retag speculative visual data.
        trav::Anchor anchor{g.position.x,g.position.z,q->outwardNormal.x,q->outwardNormal.z,
                           g.pointVelocity.x,g.pointVelocity.z};
        if(!anchor.valid())return {};
        // These are authored POINT features. A positive grip margin must
        // reject them in the existing query, not silently create an edge.
        out[i]={binding.ref,anchor,anchor,trav::Availability::Valid,binding.capabilities};
    }
    return out;
}
}
