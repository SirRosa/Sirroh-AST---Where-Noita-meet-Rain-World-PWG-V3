// NP10 local historical dependency admission. No network, motor or clock owner.
#pragma once
#include "NativeObjectInventory32.h"
#include "Physics2D/GP020Terrain/J3TraversalDependency32.h"

namespace d32::terrain::j3::traversalwire {
inline std::optional<NativeFrontWitness> NativeFrontWitness::prove(
        const TerrainActionDependency& d,const Definition& trusted,
        const GeometryClosure& closure,const ObjectAdmission& contract,
        const wire::Packet& historical,const Roster& roster,uint64_t recipient,
        const pwg::field::traversal32::FieldFrame& field,
        tr::FeatureCoverage coverage,const std::function<bool(Key)>& binding){
    namespace N=pwg::field::traversal32;
    const auto plan=bindNativeFront(d,trusted,closure);
    const auto canonical=encode(d,wire::TraversalReceipt::Version2Owners);
    if(!plan||!canonical||!closure.matches(historical)||!contract.descriptor(historical,roster,recipient)||
       !field.field||field.field->lease()!=closure.bound()||!binding||
       historical.geometry!=closure.stamp()||historical.seed.frame>=d.start||
       d.start-historical.seed.frame>120)return {};
    const auto& view=field.field->view();
    if(view.scope!=d.scope||view.profile!=d.profile||view.tick!=historical.seed.frame||
       view.receipt!=closure.bound()->id.content.job||!view.coherent)return {};
    const auto m=std::find_if(roster.begin(),roster.end(),[&](const auto& x){
        return x.player==d.scope.pawn&&x.generation==d.scope.pawnEpoch&&x.capsule.epoch==d.scope.domainEpoch;
    });
    if(m==roster.end())return {};
    const auto body=std::find_if(historical.seed.bodies.begin(),historical.seed.bodies.end(),
        [&](const auto& x){return x.key==m->capsule;});
    if(body==historical.seed.bodies.end()||body->shape!=topology::Shape::Capsule||
       !field.capsuleCenter.finite()||field.capsuleCenter.x!=body->pose.p.x||
       field.capsuleCenter.z!=body->pose.p.z)return {};
    // Reconstruct from the actual independent ledger and native binding.
    // In particular no caller can hand us an obstacle list with an omitted
    // body, stale pose or invented target capability.
    std::vector<N::NativeObjectOwnerRecord> records;records.reserve(contract.objects.size());
    for(const auto& item:contract.objects)records.push_back(item.owner);
    const auto inventory=N::nativeObjectInventory(historical.seed,records);
    const auto moving=inventory?N::movingFrame(field,historical.seed,m->capsule,coverage,*inventory,true,binding):std::nullopt;
    if(!moving)return {};
    const auto evidence=N::historicalNativeTarget(*d.nativeFront,contract,historical,*moving,d.scope,d.profile);
    if(!evidence)return {};
    // The independently authored body inventory currently exposes a single
    // top edge. Only its actual outward corner is a fresh Catch candidate.
    // POI requires its own independent authored binding, not body aliasing.
    const auto& target=*d.nativeFront;
    const int side=d.definition%2?1:-1;
    if(target.ref.source!=tr::Source::Body||target.ref.feature!=1||
       !(target.capabilities&uint64_t(1))||target.ref.parameter!=(side>0?1.:0.)||
       evidence->anchor.nz<=0.)return {};
    const tr::CapsuleProfile cap{d.profile,m->radius,m->half,.01};
    const auto offset=trusted.action.gripOffsets[unsigned(tr::Phase::Attached)];
    if(!cap.valid()||side*offset.x<=cap.radiusCm||offset.z>=0.)return {};
    const tr::Vec2 hang{evidence->anchor.x+offset.x,evidence->anchor.z+offset.z};
    if(std::hypot(hang.x-field.capsuleCenter.x,hang.z-field.capsuleCenter.z)>120.||
       moving->sweepAtFrame(cap,field.capsuleCenter,hang)!=tr::Availability::Valid||
       tr::sweepCapsulePath(view,cap,{{field.capsuleCenter,0},{hang,0}},
           field.field->geometry(),1).evidence.status!=tr::Availability::Valid)return {};
    // This witness pins admission geometry at a completed native frame.
    // Future relative sweeps and motor acceptance remain separate mandatory
    // checks; it is not permission to move or to reuse a historical pose.
    return NativeFrontWitness(closure.stamp(),m->capsule,historical.seed.frame,*canonical,*plan);
}
// Presentation is derived from the exact published action frame, never
// from a cached terrain anchor or the current actor transform. The caller
// supplies the same independently admitted roster/geometry/native contract.
inline std::optional<tr::Anchor> nativeFrontVisualAnchor(
        const TerrainActionDependency& offer,const Definition& trusted,
        const tr::ActionState& action,const GeometryClosure& closure,
        const ObjectAdmission& contract,const wire::Packet& packet,
        const Roster& roster,uint64_t recipient,
        const std::function<bool(Key)>& binding){
    namespace N=pwg::field::traversal32;
    if(!offer.nativeFront||!action.ticket.active||action.suspended||
       !tr::visible(action.clip.phase)||!closure.matches(packet)||
       !contract.descriptor(packet,roster,recipient)||!binding)return {};
    const auto plan=bindNativeFront(offer,trusted,closure);
    if(!plan)return {};
    auto exact=action;exact.ticket.plan=plan->plan;exact.definition=plan->definition;
    if(!sameAction(exact,action))return {};
    const auto m=std::find_if(packet.seed.members.begin(),packet.seed.members.end(),[&](const auto& x){
        return x.player==offer.scope.pawn&&x.generation==offer.scope.pawnEpoch&&
            x.capsule.epoch==offer.scope.domainEpoch&&!x.rig;});
    if(m==packet.seed.members.end()||!m->action||!sameAction(*m->action,action)||
       !validActionState(action,m->capsule,packet.seed.frame))return {};
    const auto body=std::find_if(packet.seed.bodies.begin(),packet.seed.bodies.end(),[&](const auto& x){
        return x.key==m->capsule&&x.shape==topology::Shape::Capsule;});
    if(body==packet.seed.bodies.end())return {};
    const tr::Vec2 center{body->pose.p.x,body->pose.p.z};
    const tr::FeatureCoverage coverage{{center.x-300,center.z-300},{center.x+300,center.z+300}};
    const tr::CapsuleProfile cap{offer.profile,body->half.x,body->half.z,.01};
    const auto b=closure.bound();
    const auto field=N::seedField({b,closure.stamp(),packet.seed.frame},b,packet.seed,m->capsule,
        offer.scope,cap,coverage,[](const pwg::field::Material& x){return x.solid?uint64_t(x.traversal):0;},binding);
    std::vector<N::NativeObjectOwnerRecord> records;records.reserve(contract.objects.size());
    for(const auto& item:contract.objects)records.push_back(item.owner);
    const auto inventory=N::nativeObjectInventory(packet.seed,records);
    const auto moving=inventory?N::movingFrame(field,packet.seed,m->capsule,coverage,*inventory,true,binding):std::nullopt;
    const auto evidence=moving?N::historicalNativeTarget(*offer.nativeFront,contract,packet,*moving,
        offer.scope,offer.profile):std::nullopt;
    if(!evidence||evidence->anchor.nz<=0.)return {};
    return evidence->anchor;
}
}
