// GP-031-C: read-only native standing support. No movement, history owner,
// authority, wire schema, or solver mutation. Only synchronous domain-thread calls.
#pragma once
#include "WorldField/ActiveSetA.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#include <cmath>

namespace pwg::field::traversal32 {
namespace j=pwg::j1;
namespace d=d32;
using Stamp=d::wire::GeometryStamp;
enum class Status {Ready, NoGround, NonTerrain, Pending, NeedResync,
                   LostHandle, Invalid, Unsupported, MissingHalo, BudgetExceeded};
enum class Space {Clear, Blocked, Unknown, Invalid, BudgetExceeded};
struct FrameRequest {
    j::BoundLease expected; // supplied by the existing local owner, never a remote pointer
    Stamp stamp{};
    uint64_t frame=0; // domain tick of the actual contact/pose
};
struct Capsule { double radius=0,halfHeight=0; }; // actual AST standing dimensions, cm
struct Handle {
    std::weak_ptr<const j::BoundView> lease; // does NOT extend geometry history lifetime
    j::FeatureKey feature;
    Run run; // full descriptor incl. ghosts; not a new identity
};
struct Result {
    Status status=Status::Invalid;
    std::optional<Handle> handle;
    d::Key localSupport{}; // local only; not a stable feature or wire identifier
    d::XZ point{},normal{};
    Space space=Space::Unknown;
};
inline Stamp stampOf(const j::BoundLease& b) {
    if(!b)return {};
    const auto& id=b->id.content;
    return {id.request.world,id.request.fieldEpoch,id.nextTx,id.job,b->id.activationTick,
            id.origin.chunk.x,id.origin.chunk.z,id.digest};
}
inline bool validLease(const j::BoundLease& b) {
    if(!b||!b->source||!b->finalRoot||b->id.content!=b->source->id)return false;
    const auto& id=b->id.content;const auto& cfg=b->finalRoot->config();
    return cfg.valid()&&id.request.world==cfg.world&&id.request.fieldEpoch&&id.request.domainEpoch&&
        id.origin.revision&&id.origin.radius>=0&&id.origin.radius<=8&&id.job&&id.geometryRevision&&
        id.nextTx&&id.nextTx==b->finalRoot->transaction()&&
        b->id.activationTick&&b->id.activationTick==b->finalRoot->tick()&&
        b->id.completedDomainTick==b->id.activationTick-1&&
        std::any_of(id.digest.begin(),id.digest.end(),[](auto n){return n!=0;})&&
        b->source->owners.size()<=4&&b->source->totalRuns<=512&&
        ((cfg.side==128&&uint64_t(cfg.cellCmNumerator)==10ULL*cfg.cellCmDenominator)||
         (cfg.side==256&&uint64_t(cfg.cellCmNumerator)==5ULL*cfg.cellCmDenominator));
}
inline Status exactView(const FrameRequest& q,const j::BoundLease& actual,uint64_t actualFrame) {
    if(!actual||!q.expected||q.expected!=actual||q.frame!=actualFrame||
       q.stamp!=stampOf(actual)||q.frame<actual->id.activationTick)return Status::NeedResync;
    return validLease(actual)?Status::Ready:Status::Invalid;
}
inline bool sameRun(const Run& a,const Run& b) {
    return a.a==b.a&&a.b==b.b&&a.ghostBefore==b.ghostBefore&&
           a.ghostAfter==b.ghostAfter&&a.direction==b.direction;
}
inline bool haloMatches(const j::BoundLease& b,const Contour& c) {
    const auto& root=*b->finalRoot;const auto epoch=b->id.content.request.fieldEpoch;
    if(c.owner.epoch!=epoch)return false;
    for(const auto& s:c.dependencies){
        auto it=root.chunks().find(s.key);
        if(it==root.chunks().end()||!it->second||it->second->stamp()!=s||s.epoch!=epoch)return false;
    }
    return true;
}
inline std::optional<Run> exactRun(const j::BoundLease& b,const j::FeatureKey& k) {
    if(!validLease(b)||k.fieldEpoch!=b->id.content.request.fieldEpoch||
       k.originRevision!=b->id.content.origin.revision)return {};
    const auto c=b->finalRoot->derived(k.owner);
    if(!c||!haloMatches(b,*c)||c->dependencies!=k.halo||c->runs.size()>512)return {};
    const auto& owners=b->source->owners;
    if(std::count_if(owners.begin(),owners.end(),[&](const auto& o){
        return o.key==k.owner&&o.owner==c->owner&&o.halo==k.halo;})!=1)return {};
    const Run* found=nullptr;
    for(const auto& r:c->runs)if(r.a==k.start&&r.direction==k.direction){
        if(found)return {};found=&r;
    }
    return found?std::optional<Run>(*found):std::nullopt;
}
inline Status validate(const FrameRequest& q,const j::BoundLease& actual,uint64_t actualFrame,const Handle& h) {
    auto state=exactView(q,actual,actualFrame);if(state!=Status::Ready)return state;
    if(h.lease.lock()!=actual)return Status::LostHandle;
    const auto r=exactRun(actual,h.feature);
    return r&&sameRun(*r,h.run)?Status::Ready:Status::LostHandle;
}
inline bool capsuleValid(Capsule c) {
    return std::isfinite(c.radius)&&std::isfinite(c.halfHeight)&&
           c.radius>0&&c.halfHeight>=c.radius&&c.halfHeight<=640;
}
inline bool sameCapsule(Capsule a,Capsule b) {
    return capsuleValid(a)&&capsuleValid(b)&&std::abs(a.radius-b.radius)<=.01&&
           std::abs(a.halfHeight-b.halfHeight)<=.01;
}
// Exact capsule-vs-cell interior test on the existing canonical snapshot.
// Tangent boundary contact is not penetration. Unknown/residency is never air.
// Limit counts inspected cells, not arbitrary geometry/actor count.
inline Space clearance(const j::BoundLease& b,d::XZ center,Capsule capsule) {
    if(!validLease(b)||!d::finite(center)||!capsuleValid(capsule))return Space::Invalid;
    const auto& root=*b->finalRoot;const auto& cfg=root.config();
    const auto& origin=b->id.content.origin;
    const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    const double extent=double(origin.radius+1)*cfg.side*cell;
    const double x=center.x,z=center.z,r=capsule.radius,h=capsule.halfHeight;
    if(x-r< -extent||x+r>extent||z-h< -extent||z+h>extent)return Space::Unknown;
    const auto minX=int64_t(std::floor((x-r)/cell)),maxX=int64_t(std::ceil((x+r)/cell));
    const auto minZ=int64_t(std::floor((z-h)/cell)),maxZ=int64_t(std::ceil((z+h)/cell));
    if(maxX<=minX||maxZ<=minZ)return Space::Invalid;
    if(uint64_t(maxX-minX)*uint64_t(maxZ-minZ)>8192)return Space::BudgetExceeded;
    const double lo=z-(h-r),hi=z+(h-r);
    bool unknown=false,blocked=false;
    for(auto cx=minX;cx<maxX;++cx)for(auto cz=minZ;cz<maxZ;++cz){
        const double left=double(cx)*cell,right=left+cell,bottom=double(cz)*cell,top=bottom+cell;
        const double dx=std::max({left-x,x-right,0.0});
        const double dz=std::max({bottom-hi,lo-top,0.0});
        if(dx*dx+dz*dz>=r*r)continue;
        // Exact local integer split + overflow-checked chunk origin (existing contract).
        const auto address=a2::addressFromLocalCm(cfg,origin,left+cell*.5,bottom+cell*.5);
        if(!address){unknown=true;continue;}
        const auto it=root.chunks().find(address->chunk);
        if(it==root.chunks().end()||!it->second||!root.derivedReady(address->chunk)||
           it->second->stamp().epoch!=b->id.content.request.fieldEpoch){unknown=true;continue;}
        const auto* material=root.registry().find(it->second->at(address->x,address->z));
        if(!material){unknown=true;continue;}
        if(material->solid)blocked=true;
    }
    return unknown?Space::Unknown:(blocked?Space::Blocked:Space::Clear);
}
inline Result failure(Status s){Result out;out.status=s;return out;}
inline bool groundContact(const d::ContactView& c) {
    return c.support.id&&c.support.epoch&&d::finite(c.point)&&
        std::isfinite(c.nx)&&std::isfinite(c.nz)&&c.nz>=.7f&&
        std::isfinite(c.normalImpulse)&&c.normalImpulse>0;
}
// Convert exactly as GeometryClosure and JointBoundary; no nearest edge.
// The local key is first selected by actual Box2D contact, not by geometry.
inline d::XZ cm(a1::Metres p){return d::cm({float(p.x),float(p.z)});}
inline bool matchesShape(const d::topology::Segment& s,const a1::MetreRun& r) {
    return s.oneSided&&s.friction==.7f&&d::wire::eq(s.a,cm(r.a))&&
        d::wire::eq(s.b,cm(r.b))&&d::wire::eq(s.ghostBefore,cm(r.ghostBefore))&&
        d::wire::eq(s.ghostAfter,cm(r.ghostAfter));
}
inline std::optional<j::FeatureKey> featureForShape(const j::BoundLease& b,const d::topology::Segment& s) {
    if(!validLease(b)||s.key.epoch!=b->id.content.request.domainEpoch)return {};
    const auto& id=b->id.content;const auto& owners=b->source->owners;
    std::optional<j::FeatureKey> found;size_t inspected=0;
    for(const auto& o:owners){
        auto c=b->finalRoot->derived(o.key);
        if(!c||o.halo!=c->dependencies||o.owner!=c->owner||!haloMatches(b,*c)||
           c->runs.size()>512-inspected)return {};
        inspected+=c->runs.size();
        auto g=a1::geometry(b->finalRoot,o.key,id.origin,id.job,512);
        if(!g.value||g.value->runs.size()!=c->runs.size())return {};
        for(size_t i=0;i<c->runs.size();++i)if(matchesShape(s,g.value->runs[i])){
            if(found)return {};
            const auto& r=c->runs[i];
            found=j::FeatureKey{id.request.fieldEpoch,o.key,o.halo,r.a,r.direction,id.origin.revision};
        }
    }
    return found;
}
inline Result resolve(const FrameRequest& q,const j::BoundLease& actual,uint64_t frame,
                      const d::ContactView& ground,const j::FeatureKey& key,
                      d::XZ center,Capsule profile) {
    const auto exact=exactView(q,actual,frame);if(exact!=Status::Ready)return failure(exact);
    if(!groundContact(ground))return failure(Status::NoGround);
    if(ground.support.epoch!=actual->id.content.request.domainEpoch||!capsuleValid(profile)||!d::finite(center))
        return failure(Status::Invalid);
    const auto r=exactRun(actual,key);
    if(!r)return failure(Status::LostHandle);
    if(r->direction!=2||r->a.z!=r->b.z||r->a.x<=r->b.x)return failure(Status::NonTerrain);
    const auto& cfg=actual->finalRoot->config();const auto& o=actual->id.content.origin;
    const auto x=relativeAxis(key.owner.x,o.chunk.x,0,cfg.side,o.radius);
    const auto z=relativeAxis(key.owner.z,o.chunk.z,0,cfg.side,o.radius);
    if(!x||!z)return failure(Status::MissingHalo);
    const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    const double floor=double(*z+r->a.z)*cell;
    // Existing solver permits .005 m separation. Allow 1cm numeric/skin
    // tolerance on the already selected segment; never search nearby geometry.
    if(std::abs(ground.point.z-floor)>1.0||ground.point.x<double(*x+r->b.x)*cell-1.0||
       ground.point.x>double(*x+r->a.x)*cell+1.0)return failure(Status::LostHandle);
    Result out;out.status=Status::Ready;out.handle=Handle{actual,key,*r};
    out.localSupport=ground.support;out.point=ground.point;out.normal={ground.nx,ground.nz};
    // Prospective upright standing at the contact plane, not a second solver.
    out.space=clearance(actual,{center.x,float(floor+profile.halfHeight)},profile);
    return out;
}
// Host: existing authoritative World and exact current JointRuntime bundle.
// No query into raw unrelated world; no physics step, no input, no mutation.
inline Result hostCurrent(const FrameRequest& q,const d::terrain::JointRuntime& runtime,d::Key pawn,Capsule standing){
    auto bundle=runtime.bundle();const auto* world=runtime.authorityWorld();
    if(!bundle||!world)return failure(Status::Pending);
    auto state=exactView(q,bundle->bound,world->tick());if(state!=Status::Ready)return failure(state);
    if(!runtime.interactive())return failure(Status::Pending);
    const auto body=world->nativeBody(pawn);
    b2ShapeId shape{};
    if(!b2Body_IsValid(body)||!world->bindingValid(pawn)||b2Body_GetShapeCount(body)!=1||
       b2Body_GetShapes(body,&shape,1)!=1||!b2Shape_IsValid(shape)||
       b2Shape_GetType(shape)!=b2_capsuleShape)return failure(Status::Unsupported);
    const auto c=b2Shape_GetCapsule(shape);
    const Capsule actual{double(c.radius)*100.,double(c.radius)*100.+50.*std::abs(c.center2.y-c.center1.y)};
    if(!sameCapsule(actual,standing))return failure(Status::Unsupported);
    const auto ground=world->ground(pawn);if(!groundContact(ground))return failure(Status::NoGround);
    const auto it=std::find_if(bundle->features.begin(),bundle->features.end(),
        [&](const auto& f){return f.key==ground.support;});
    if(it==bundle->features.end())return failure(Status::NonTerrain);
    if(std::count_if(bundle->features.begin(),bundle->features.end(),[&](const auto& f){return f.key==ground.support;})!=1||
       runtime.support(it->feature,bundle)!=std::optional<d::Key>(ground.support)||
       !world->bindingValid(ground.support))return failure(Status::LostHandle);
    const auto run=exactRun(bundle->bound,it->feature);
    if(!run||!sameRun(*run,it->descriptor))return failure(Status::LostHandle);
    return resolve(q,bundle->bound,world->tick(),ground,it->feature,world->pose(pawn).p,standing);
}
// Client core: actual local receipt + contact after the existing NP/presentation
// gate. Binding callback MUST be existing local World/FrozenDomain::binding,
// not a remote receipt or an unconditional true. No host-native ID shortcut.
template<class Binding>
Result clientView(const FrameRequest& q,const j::BoundLease& local,const d::topology::Seed& seed,
                  const d::ContactView& contact,d::Key pawn,Capsule standing,Binding&& binding){
    auto state=exactView(q,local,seed.frame);if(state!=Status::Ready)return failure(state);
    const auto& id=local->id.content;
    if(seed.epoch!=id.request.domainEpoch||seed.geometryRevision!=id.geometryRevision||
       seed.originId!=id.origin.revision)return failure(Status::NeedResync);
    if(!groundContact(contact))return failure(Status::NoGround);
    const auto body=std::find_if(seed.bodies.begin(),seed.bodies.end(),[&](const auto& b){return b.key==pawn;});
    if(body==seed.bodies.end()||body->shape!=d::topology::Shape::Capsule||
       !sameCapsule({body->half.x,body->half.z},standing)||!binding(pawn))
        return failure(Status::Unsupported);
    if(seed.segments.size()>512)return failure(Status::BudgetExceeded);
    const auto segment=std::find_if(seed.segments.begin(),seed.segments.end(),[&](const auto& s){return s.key==contact.support;});
    if(segment==seed.segments.end())return failure(Status::NonTerrain);
    if(std::count_if(seed.segments.begin(),seed.segments.end(),[&](const auto& s){return s.key==contact.support;})!=1||
       !binding(contact.support))return failure(Status::LostHandle);
    const auto key=featureForShape(local,*segment);
    if(!key)return failure(Status::LostHandle);
    return resolve(q,local,seed.frame,contact,*key,body->pose.p,standing);
}
// Actual FReplica wrapper contract. A supplies local binding read from the
// existing ClientDomain/FrozenDomain on the same thread, not another world.
// For historical queries, existing owner first restores the exact frame and
// lease; these calls reject unavailable history and never fall back to newest.
template<class Replica,class Roster,class Binding>
Result clientCurrent(const FrameRequest& q,Replica& replica,const Roster& roster,
                     d::Key pawn,Capsule standing,Binding&& binding){
    if(!replica.Interactive())return failure(Status::Pending);
    auto bound=replica.Bound();
    if(!bound||q.expected!=bound||q.stamp!=stampOf(bound))return failure(Status::NeedResync);
    const auto* seed=replica.Gameplay(roster);
    if(!seed||seed->frame!=q.frame)return failure(Status::NeedResync);
    const auto contact=replica.Ground(pawn,roster);
    if(replica.Bound()!=bound||!replica.Interactive())return failure(Status::NeedResync);
    return clientView(q,bound,*seed,contact,pawn,standing,std::forward<Binding>(binding));
}
} // namespace pwg::field::traversal32