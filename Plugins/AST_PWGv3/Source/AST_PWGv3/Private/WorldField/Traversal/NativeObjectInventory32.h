#pragma once
#include "NativeMovingTraversal32.h"
namespace pwg::field::traversal32 {
// Immutable native spawn-owner record. The key is minted by the existing
// domain, not the query. A shape change must get a new revision. Capability
// must be explicitly supplied by the existing owner; solidity is not permission.
using NativeObjectOwnerRecord=d::topology::NativeObjectOwnerRecord;
inline std::optional<std::vector<MovingTargetBinding>> nativeObjectInventory(
        const d::topology::Seed& seed,const std::vector<NativeObjectOwnerRecord>& owner){
    using Shape=d::topology::Shape;
    if(!d::topology::valid(seed)||owner.size()>64||!seed.groups.empty()||!seed.joints.empty())return {};
    // If the authority receipt has owner metadata, it must agree exactly with the owner ledger.
    if(!seed.objectOwners.empty()&&seed.objectOwners!=owner)return {};
    std::vector<MovingTargetBinding> out;
    for(const auto& record:owner){
        if(!record.key.id||record.key.epoch!=seed.epoch||!record.shapeRevision||
           (record.shape!=Shape::Box&&record.shape!=Shape::StaticBox&&record.shape!=Shape::Circle&&record.shape!=Shape::RidePlatform)||
           !std::isfinite(record.half.x)||!std::isfinite(record.half.z)||record.half.x<=0||record.half.z<=0||
           std::count_if(owner.begin(),owner.end(),[&](const auto& other){return record.key==other.key;})!=1)return {};
        const auto body=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& o){return o.key==record.key;});
        if(body==seed.bodies.end()||body->shape!=record.shape||body->half.x!=record.half.x||
           body->half.z!=record.half.z||body->noContacts)return {};
        if(!record.ledgeCapabilities)continue;
        if(record.shape==Shape::Circle||2.*record.half.x<1.||out.size()>=256)return {};
        // Only the exact authored rectangle top surface is exposed here.
        // Query/chooser and relative sweep still decide whether an action is feasible.
        const double x=record.half.x,z=record.half.z;
        out.push_back({{T::Source::Body,record.key.id,record.key.epoch,1,record.shapeRevision,0},
            record.key,record.shape,record.half,{-x,z},{x,z},{0,1},record.ledgeCapabilities});
    }
    for(const auto& body:seed.bodies){
        const auto member=std::find_if(seed.members.begin(),seed.members.end(),[&](const auto& m){return m.capsule==body.key&&!m.rig;});
        if(member!=seed.members.end()){
            if(body.shape!=Shape::Capsule||body.noContacts||
               std::any_of(owner.begin(),owner.end(),[&](const auto& r){return r.key==body.key;}))return {};
        }else if(std::none_of(owner.begin(),owner.end(),[&](const auto& r){return r.key==body.key;}))return {};
    }
    return out;
}
// NP10 owner-contract inventory: Body and POI are distinct authored
// semantic capabilities. Never infer a POI from a native shape or a wire Ref.
inline std::optional<std::vector<MovingTargetBinding>> nativeObjectInventory(
        const d::topology::Seed& seed,const d::terrain::j3::ObjectAdmission& contract){
    if(!contract.valid()||seed.epoch!=contract.domainEpoch)return {};
    std::vector<NativeObjectOwnerRecord> owners;owners.reserve(contract.objects.size());
    for(const auto& x:contract.objects)owners.push_back(x.owner);
    if(seed.objectOwners!=owners)return {};
    auto out=nativeObjectInventory(seed,owners);
    if(!out||out->size()+contract.poiFeatures.size()>256)return {};
    for(const auto& p:contract.poiFeatures){
        const auto b=std::find_if(contract.objects.begin(),contract.objects.end(),[&](const auto& x){return x.owner.key==p.body;});
        if(b==contract.objects.end())return {};
        out->push_back({p.ref,p.body,b->owner.shape,b->owner.half,p.a,p.b,p.normal,p.capabilities});
    }
    return out;
}
// Revalidate a network target on an independently built local historical
// inventory. A matching descriptor is only a binding, not clearance or ACK.
inline std::optional<T::Evidence> historicalNativeTarget(
        const d::terrain::j3::NativeActionTarget32& target,
        const d::terrain::j3::ObjectAdmission& contract,
        const d::wire::Packet& historical,const NativeMovingFrame& frame,
        const T::Scope& scope,uint64_t profile){
    if(!target.valid()||!contract.matchesOwners(historical)||!frame.targets||
       !frame.lease||frame.lease->id!=target.activation||
       stampOf(frame.lease)!=historical.geometry||frame.view.tick!=historical.seed.frame||
       frame.view.scope!=scope||frame.view.profile!=profile||
       frame.view.receipt!=frame.lease->id.content.job||!frame.view.coherent)return {};
    const auto owner=std::find_if(contract.objects.begin(),contract.objects.end(),[&](const auto& x){
        return x.owner.key==target.body;});
    if(owner==contract.objects.end()||owner->owner.shapeRevision!=target.shapeRevision)return {};
    if(target.ref.source==T::Source::Body&&owner->owner.ledgeCapabilities!=target.capabilities)return {};
    const auto* poi=target.ref.source==T::Source::POI?contract.poiFeature(target.ref):nullptr;
    if(target.ref.source==T::Source::POI&&(!poi||poi->body!=target.body||
       poi->shapeRevision!=target.shapeRevision||poi->capabilities!=target.capabilities))return {};
    const auto binding=std::find_if(frame.bindings.begin(),frame.bindings.end(),[&](const auto& x){
        return T::featureKey(x.ref)==T::featureKey(target.ref);});
    if(binding==frame.bindings.end()||binding->body!=target.body||
       binding->shape!=owner->owner.shape||!d::wire::eq(binding->half,owner->owner.half)||
       binding->capabilities!=target.capabilities)return {};
    if(poi&&(binding->a.x!=poi->a.x||binding->a.z!=poi->a.z||binding->b.x!=poi->b.x||
       binding->b.z!=poi->b.z||binding->normal.x!=poi->normal.x||binding->normal.z!=poi->normal.z))return {};
    const auto local=frame.support(target.ref,frame.view);
    if(!local||local->first!=target.body||local->second.x!=target.localAnchor.x||
       local->second.z!=target.localAnchor.z)return {};
    const auto evidence=frame.targets->resolve(target.ref,frame.view);
    if(evidence.status!=T::Availability::Valid)return {};
    return evidence;
}
// The authored POI contract, not the physical box silhouette, identifies Mantle.
inline const d::terrain::j3::ObjectAdmission::POIFeature* nativeMantleFeature(
        const d::terrain::j3::ObjectAdmission& contract,
        const d::terrain::j3::NativeActionTarget32& target,int side){
    if((side!=-1&&side!=1)||target.ref.source!=T::Source::POI||
       target.ref.parameter!=0.||target.capabilities!=4)return nullptr;
    const auto* p=contract.poiFeature(target.ref);
    if(!p||!p->lane||p->lane->kind!=2||p->lane->style!=0||p->capabilities!=4||
       p->body!=target.body||p->shapeRevision!=target.shapeRevision||
       p->a.x!=target.localAnchor.x||p->a.z!=target.localAnchor.z||
       p->a.x!=p->b.x||p->a.z!=p->b.z||side*p->a.x<=0.)return nullptr;
    return p;
}
struct NativeMantleMeasure {
    T::Anchor front,back;
    double heightCm=0.,depthCm=0.;
};
// For an independently authored wide Mantle use the actual opposite
// authored point, rather than a terrain-cell width or the legacy trace's
// no-hit zero vector. This is a POI adapter, not a generic Body capability.
inline std::optional<NativeMantleMeasure> nativeMantleMeasure(
        const d::terrain::j3::NativeActionTarget32& target,
        const d::terrain::j3::ObjectAdmission& contract,const d::wire::Packet& packet,
        const NativeMovingFrame& frame,const T::Scope& scope,uint64_t profile,
        T::Vec2 center,double halfHeight,int side){
    const auto* p=nativeMantleFeature(contract,target,side);
    if(!p||!center.finite()||!std::isfinite(halfHeight)||halfHeight<=0.)return {};
    const auto front=historicalNativeTarget(target,contract,packet,frame,scope,profile);
    if(!front||front->anchor.nz<=0.||side*(center.x-front->anchor.x)<=0.)return {};
    const d::terrain::j3::ObjectAdmission::POIFeature* opposite=nullptr;
    for(const auto& q:contract.poiFeatures){
        if(q.body!=p->body||q.instanceId!=p->instanceId||q.localId!=p->localId||
           q.ref.owner!=p->ref.owner||q.ref.generation!=p->ref.generation||
           q.ref.bundle!=p->ref.bundle||q.ref.feature==p->ref.feature)continue;
        d::terrain::j3::NativeActionTarget32 other{target.activation,q.ref,q.body,q.shapeRevision,q.capabilities,q.a};
        if(!nativeMantleFeature(contract,other,-side))continue;
        if(opposite)return {};
        opposite=&q;
    }
    if(!opposite)return {};
    d::terrain::j3::NativeActionTarget32 other{target.activation,opposite->ref,opposite->body,
        opposite->shapeRevision,opposite->capabilities,opposite->a};
    const auto back=historicalNativeTarget(other,contract,packet,frame,scope,profile);
    if(!back||back->anchor.nz<=0.)return {};
    const double depth=side*(front->anchor.x-back->anchor.x);
    const double height=front->anchor.z-(center.z-halfHeight);
    if(!std::isfinite(depth)||depth<=60.||depth>2000.||!std::isfinite(height)||height<=0.)return {};
    return NativeMantleMeasure{front->anchor,back->anchor,height,depth};
}
// Project the existing AST Catch foot probe into the actual support
// body. An upright pawn tests a world-down point, even when the box
// is rotated. Do not equate box height with Braced or infer Free from
// unavailable occupancy. Ambiguous contact/another body is denied.
inline std::optional<int> nativeCatchStyle(const FieldFrame& field,const NativeMovingFrame& frame,
        const d::terrain::j3::NativeActionTarget32& target,double halfHeight,int side){
    if(!field.field||!frame.targets||field.field->lease()!=frame.lease||
       field.field->view().scope!=frame.view.scope||field.field->view().tick!=frame.view.tick||
       field.field->view().profile!=frame.view.profile||field.field->view().receipt!=frame.view.receipt||
       !frame.view.coherent||!target.valid()||target.activation!=frame.lease->id||
       target.ref.source!=T::Source::Body||target.ref.feature!=1||
       (side!=-1&&side!=1)||target.ref.parameter!=(side>0?1.:0.)||
       !std::isfinite(halfHeight)||halfHeight<=0.)return {};
    const auto evidence=frame.targets->resolve(target.ref,frame.view);
    const auto local=frame.support(target.ref,frame.view);
    if(evidence.status!=T::Availability::Valid||!local||local->first!=target.body||
       local->second.x!=target.localAnchor.x||local->second.z!=target.localAnchor.z)return {};
    const T::Vec2 probe{evidence.anchor.x-side,evidence.anchor.z-halfHeight};
    // Terrain covering the probe is not part of this independently
    // admitted native support. Never grant a Body grip from that material.
    if(field.field->geometry().interior(probe,frame.view)!=T::Interior::Air)return {};
    constexpr double tolerance=.001; // boundary ambiguity, not gameplay reach
    std::optional<int> style;
    for(const auto& body:frame.obstacles){
        const auto delta=probe-T::Vec2{body.pose.p.x,body.pose.p.z};
        const double c=std::cos(body.pose.angle),s=std::sin(body.pose.angle);
        const T::Vec2 localPoint{c*delta.x+s*delta.z,-s*delta.x+c*delta.z};
        double margin=0.;
        switch(body.shape){
        case d::topology::Shape::Box:case d::topology::Shape::StaticBox:case d::topology::Shape::RidePlatform:
            margin=std::min(double(body.half.x)-std::abs(localPoint.x),double(body.half.z)-std::abs(localPoint.z));break;
        case d::topology::Shape::Circle:
            margin=body.half.x-std::hypot(localPoint.x,localPoint.z);break;
        case d::topology::Shape::Capsule:{
            const double stem=double(body.half.z)-body.half.x;
            margin=body.half.x-std::hypot(localPoint.x,std::max(0.,std::abs(localPoint.z)-stem));break;
        }
        default:return {};
        }
        if(!std::isfinite(margin)||std::abs(margin)<=tolerance)return {};
        if(body.key==target.body){
            if(style||(body.shape!=d::topology::Shape::Box&&body.shape!=d::topology::Shape::StaticBox))return {};
            style=margin>0.?0:1;
        }else if(margin>0.)return {};
    }
    return style;
}
}
