#pragma once
// H-owned read-only consumer of exact D9 CP91. Not deployed. The caller
// independently supplies its installed confirmed identity and completed
// forward output; this adapter always re-queries the existing owner.
// No cache, Seed construction, velocity, gameplay query or grip update.
#include "Physics2D/GP020HybridPendulum/Presentation32.h"
#include "J3ReplicaDomain32.h"
namespace d32::hybrid {
struct LocalVisualExpected {
    CommittedIdentity confirmed;
    uint64_t completedCommon=0;
    int64_t completedNative=-1;
};
struct MeshPose {Key key{};XZ position{};float angle=0;};
struct LocalMeshPair {MeshPose rod,payload;};
inline std::optional<LocalMeshPair> readLocalMeshPair(
    terrain::j3::ClientReplica& owner,const terrain::j3::Roster& roster,
    const Descriptor& d,const LocalVisualExpected& expected) {
    const auto& a=expected.confirmed;
    const auto layout=describe(d);
    if(!layout||!d.rodContact||!a.frame||!a.recipient||!a.origin||!a.topologyRevision||
       a.epoch!=d.epoch||a.group!=d.group||a.generation!=d.generation||
       a.feature!=d.feature||a.geometryRevision!=d.geometryRevision||
       a.nativeOrigin<0||expected.completedCommon<a.frame||
       expected.completedCommon>=uint64_t(std::numeric_limits<int32_t>::max())||
       uint64_t(a.nativeOrigin)>uint64_t(std::numeric_limits<int32_t>::max())-expected.completedCommon||
       a.nativeOrigin+int64_t(expected.completedCommon)-1!=expected.completedNative||
       owner.confirmedFrame()!=a.frame)return {};
    const auto s=owner.localVisual(roster,expected.completedCommon,expected.completedNative);
    if(!s||s->epoch!=a.epoch||s->confirmedFrame!=a.frame||s->frame!=expected.completedCommon||
       s->revision!=a.topologyRevision||s->geometryRevision!=a.geometryRevision||
       s->origin!=a.origin||s->group!=a.group||s->generation!=a.generation||
       s->recipient!=a.recipient||s->nativeOutput!=expected.completedNative||
       s->rod.key!=layout->bodies[1].key||s->payload.key!=layout->bodies[2].key||
       !finite(s->rod.position)||!finite(s->payload.position)||
       !std::isfinite(s->rod.angle)||!std::isfinite(s->payload.angle))return {};
    return LocalMeshPair{{s->rod.key,s->rod.position,s->rod.angle},
                         {s->payload.key,s->payload.position,s->payload.angle}};
}
}
