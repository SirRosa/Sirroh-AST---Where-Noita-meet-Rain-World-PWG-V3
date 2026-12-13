// Exact authority-side closure inspection of the existing World/Session/Clock.
// Registry must come from the trusted owner, not a received seed. Native
// handles are inspected locally and never included in the exported receipt.
// No runtime transport/version change; unsupported features fail closed.
#pragma once
#include "JointedSeed32.h"
#include "../GP020D32/Coordinator32.h"
namespace d32::topology {
struct Registry {
    uint64_t geometryRevision=0,originId=0;
    std::vector<Key> terrain,bodies,joints;
    std::vector<Group> groups;
    std::vector<Member> members;
    transport::Profile transportProfile=transport::Profile::Legacy;
    std::vector<NativeObjectOwnerRecord> objectOwners;
};
class AuthorityReceipt {
    friend class d32::terrain::j3::JoinAdmission;
    static bool near(float a,float b,float e=.0001f){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=e;}
    static bool identity(b2Rot r){return near(r.c,1)&&near(r.s,0);}
    static bool zeroVec(b2Vec2 v){return near(v.x,0)&&near(v.y,0);}
    static bool in(const std::vector<Key>& keys,Key k){return std::find(keys.begin(),keys.end(),k)!=keys.end();}
    static bool material(b2ShapeId shape,bool& hidden,float& friction){
        if(!b2Shape_IsValid(shape)||b2Shape_IsSensor(shape))return false;
        const auto f=b2Shape_GetFilter(shape),d=b2DefaultFilter();
        if(f.categoryBits!=d.categoryBits||f.groupIndex!=d.groupIndex||(f.maskBits!=d.maskBits&&f.maskBits!=0))return false;
        hidden=f.maskBits==0;
        auto m=b2Shape_GetSurfaceMaterial(shape),def=b2DefaultSurfaceMaterial();
        if(!near(m.restitution,def.restitution)||!near(m.rollingResistance,def.rollingResistance)||
           !near(m.tangentSpeed,def.tangentSpeed)||m.userMaterialId!=def.userMaterialId)return false;
        friction=m.friction;return std::isfinite(friction)&&friction>=0&&friction<=2;
    }
    static bool bodyBase(const Record& r){
        if(!b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape)||!b2Body_IsEnabled(r.body)||
           b2Body_GetShapeCount(r.body)!=1||!B2_ID_EQUALS(b2Shape_GetBody(r.shape),r.body))return false;
        const auto locks=b2Body_GetMotionLocks(r.body);
        return !locks.linearX&&!locks.linearY&&near(b2Body_GetGravityScale(r.body),1)&&
               near(b2Body_GetLinearDamping(r.body),0)&&near(b2Body_GetAngularDamping(r.body),0);
    }
    static std::optional<Segment> segment(const Record& r){
        bool hidden=false;float friction=0;
        if(!bodyBase(r)||!material(r.shape,hidden,friction)||hidden||b2Body_GetType(r.body)!=b2_staticBody)return {};
        const auto t=b2Body_GetTransform(r.body);
        if(!zeroVec(b2Body_GetPosition(r.body))||!identity(t.q))return {};
        Segment s;s.key=r.key;s.friction=friction;
        if(b2Shape_GetType(r.shape)==b2_segmentShape){
            auto g=b2Shape_GetSegment(r.shape);s.a=cm(g.point1);s.b=cm(g.point2);
        }else if(b2Shape_GetType(r.shape)==b2_chainSegmentShape){
            if(B2_IS_NON_NULL(b2Shape_GetParentChain(r.shape)))return {};
            auto g=b2Shape_GetChainSegment(r.shape);
            s.oneSided=true;s.a=cm(g.segment.point1);s.b=cm(g.segment.point2);s.ghostBefore=cm(g.ghost1);s.ghostAfter=cm(g.ghost2);
        }else return {};
        return s;
    }
    static std::optional<Body> body(const World& world,const Record& r){
        bool hidden=false;float friction=0;
        if(!bodyBase(r)||!material(r.shape,hidden,friction))return {};
        Body b;b.key=r.key;b.pose=world.pose(r.key);b.mass=b2Body_GetMass(r.body);
        b.lock=b2Body_GetMotionLocks(r.body).angularZ;b.friction=friction;b.noContacts=hidden;
        auto type=b2Body_GetType(r.body);
        if(type!=b2_dynamicBody&&type!=b2_staticBody&&type!=b2_kinematicBody)return {};
        switch(b2Shape_GetType(r.shape)){
        case b2_polygonShape:{
            auto g=b2Shape_GetPolygon(r.shape);
            if(g.count!=4||!near(g.radius,0)||!zeroVec(g.centroid))return {};
            float hx=0,hz=0;
            for(int i=0;i<4;++i){hx=std::max(hx,std::abs(g.vertices[i].x));hz=std::max(hz,std::abs(g.vertices[i].y));}
            unsigned mask=0;
            for(int i=0;i<4;++i){
                auto v=g.vertices[i];if(!near(std::abs(v.x),hx)||!near(std::abs(v.y),hz))return {};
                mask|=1u<<((v.x>0?1:0)+(v.y>0?2:0));
            }
            if(mask!=15)return {};
            b.half=cm({hx,hz});b.shape=type==b2_staticBody?Shape::StaticBox:type==b2_kinematicBody?Shape::RidePlatform:Shape::Box;break;
        }
        case b2_circleShape:{
            auto g=b2Shape_GetCircle(r.shape);if(type!=b2_dynamicBody||!zeroVec(g.center))return {};
            b.half=cm({g.radius,g.radius});b.shape=Shape::Circle;break;
        }
        case b2_capsuleShape:{
            auto g=b2Shape_GetCapsule(r.shape);
            if(type!=b2_dynamicBody||!near(g.center1.x,0)||!near(g.center2.x,0)||!near(g.center1.y,-g.center2.y))return {};
            b.half=cm({g.radius,std::abs(g.center1.y)+g.radius});b.shape=Shape::Capsule;break;
        }
        default:return {};
        }
        return b;
    }
public:
    // Static-only prepared-field evidence, deliberately NOT a Seed.
    // The local non-stepping world has no actors, inputs, joints or clock.
    struct TerrainOnly {
        uint64_t epoch=0,revision=0,high=0;
        size_t records=0;
        std::vector<Segment> segments;
    };
    static std::optional<TerrainOnly> captureTerrainOnly(const World& w,transport::Profile profile=transport::Profile::Legacy){
        if(!w.healthy()||w.frame||!w.intents.empty()||!w.pending.empty()||
           w.records.empty()||!transport::valid(profile)||w.records.size()>(profile==transport::Profile::Scaled?512u:128u)||!w.revision)return {};
        auto counts=b2World_GetCounters(w.w);
        if(counts.bodyCount!=int(w.records.size())||counts.shapeCount!=counts.bodyCount||counts.jointCount)return {};
        TerrainOnly out{w.epoch,w.revision,w.high,w.records.size(),{}};
        uint64_t prior=0;
        for(const auto& r:w.records){
            if(r.key.epoch!=w.epoch||r.key.id<=prior||B2_IS_NON_NULL(r.joint)||
               !b2Body_IsValid(r.body)||!b2Shape_IsValid(r.shape)||!w.bindingValid(r.key))return {};
            auto native=segment(r);if(!native||!native->oneSided)return {};
            out.segments.push_back(*native);prior=r.key.id;
        }
        if(prior!=w.high)return {};
        return out;
    }
private:
    // Same native inspection for the live authority and a detached
    // candidate. The explicit local member ledger must match native intents.
    static std::optional<Seed> captureWorld(const World& w,const Registry& registry,uint64_t ownPlayer,
            int64_t nativeOrigin,const std::vector<Key>& players){
        if(!w.healthy()||w.history.empty()||w.history.back().frame!=w.frame||
           w.history.back().revision!=w.revision||
           registry.terrain.size()+registry.bodies.size()+registry.joints.size()!=w.records.size())return {};
        Seed s;s.transportProfile=registry.transportProfile;s.epoch=w.epoch;s.frame=w.frame;s.revision=w.revision;s.high=w.high;s.nativeOrigin=nativeOrigin;
        s.geometryRevision=registry.geometryRevision;s.originId=registry.originId;s.ownPlayer=ownPlayer;
        s.members=registry.members;s.groups=registry.groups;s.objectOwners=registry.objectOwners;
        std::set<uint64_t> seen;
        for(auto& rec:w.records){
            if(rec.key.epoch!=w.epoch||!seen.insert(rec.key.id).second)return {};
            // Native validity must precede user-data access.
            if(B2_IS_NON_NULL(rec.body)){
                if(!b2Body_IsValid(rec.body)||!b2Shape_IsValid(rec.shape)||B2_IS_NON_NULL(rec.joint))return {};
            }else if(B2_IS_NON_NULL(rec.shape)||!b2Joint_IsValid(rec.joint))return {};
            if(!w.bindingValid(rec.key))return {};
            int category=int(in(registry.terrain,rec.key))+int(in(registry.bodies,rec.key))+int(in(registry.joints,rec.key));
            if(category!=1)return {};
            if(in(registry.terrain,rec.key)){
                auto x=segment(rec);if(!x)return {};s.segments.push_back(*x);
            }else if(in(registry.bodies,rec.key)){
                auto x=body(w,rec);if(!x)return {};
                const bool hybrid=std::any_of(registry.groups.begin(),registry.groups.end(),[&](const auto& g){
                    return (g.kind==Assembly::HybridPendulum||g.kind==Assembly::DetachedHybridPendulum)&&
                        std::find(g.bodies.begin(),g.bodies.end(),rec.key)!=g.bodies.end();});
                if(hybrid){
                    const auto center=b2Body_GetLocalCenter(rec.body);
                    if(!zeroVec(center))return {};
                    if(x->shape==Shape::Box){
                        const auto expected=x->mass*(x->half.x*x->half.x+x->half.z*x->half.z)/30000.f;
                        if(!near(b2Body_GetRotationalInertia(rec.body),expected,.001f))return {};
                    }
                }
                s.bodies.push_back(*x);
            }else{
                auto j=rec.joint;
                if(!b2Joint_IsValid(j)||b2Joint_GetType(j)!=b2_revoluteJoint||b2Joint_GetCollideConnected(j)||
                   b2RevoluteJoint_IsMotorEnabled(j)||b2RevoluteJoint_IsSpringEnabled(j)||b2RevoluteJoint_IsLimitEnabled(j)||
                   !B2_ID_EQUALS(b2Joint_GetBodyA(j),w.nativeBody(rec.a))||!B2_ID_EQUALS(b2Joint_GetBodyB(j),w.nativeBody(rec.b)))return {};
                auto a=b2Joint_GetLocalFrameA(j),b=b2Joint_GetLocalFrameB(j);
                if(!identity(a.q)||!identity(b.q))return {};
                s.joints.push_back({rec.key,rec.a,rec.b,cm(a.p),cm(b.p)});
            }
        }
        auto counts=b2World_GetCounters(w.w);
        if(counts.bodyCount!=int(s.segments.size()+s.bodies.size())||counts.shapeCount!=counts.bodyCount||
           counts.jointCount!=int(s.joints.size()))return {};
        auto order=[](const auto& a,const auto& b){return a.key.id<b.key.id;};
        std::sort(s.segments.begin(),s.segments.end(),order);std::sort(s.bodies.begin(),s.bodies.end(),order);std::sort(s.joints.begin(),s.joints.end(),order);
        std::sort(s.objectOwners.begin(),s.objectOwners.end(),order);
        std::sort(s.groups.begin(),s.groups.end(),[](auto& a,auto& b){return a.id<b.id;});
        std::sort(s.members.begin(),s.members.end(),[](auto& a,auto& b){return a.player<b.player;});
        std::vector<Key> caps;
        for(auto& m:s.members)if(!m.rig){
            auto i=std::find_if(w.intents.begin(),w.intents.end(),[&](const Intent& x){return x.pawn==m.capsule;});
            if(i==w.intents.end()||m.last.pawn!=i->pawn||m.last.targetX!=i->relativeSpeedCm||m.last.jump!=i->jumpCm||m.last.active!=i->active)return {};
            m.action=w.traversalAction(m.capsule);
            caps.push_back(m.capsule);
        }
        std::sort(caps.begin(),caps.end(),[](auto a,auto b){return a.id<b.id;});
        if(caps!=players||caps.size()!=w.intents.size()||!valid(s))return {};
        return s;
    }
    // Never restore another world's snapshot image or copy native handles.
    // Reconstruct ALL actual native records from the current host receipt,
    // transfer only value state, and verify exact native pose readback.
    // This world has no Coordinator/Session, no step and no live owner.
    static std::unique_ptr<World> detachedHost(const Coordinator& clock,const Seed& host){
        const auto& source=clock.session.world;
        if(!clock.healthy()||!clock.departures.empty()||host.members.size()!=1||
           host.bodies.size()!=4||host.groups.size()!=1||host.joints.size()!=2||
           host.epoch!=source.epoch||host.frame!=source.frame||host.revision!=source.revision||
           host.high!=source.high||host.nativeOrigin!=clock.origin()||
           source.intents.size()!=1||source.records.size()!=host.segments.size()+host.bodies.size()+host.joints.size())return {};
        auto frozen=FrozenDomain::fromAuthority(host);
        if(!frozen||!frozen->world)return {};
        auto candidate=std::move(frozen->world);
        // Existing reconstruction converts cm/metres. Preserve the exact
        // live native dynamic transform and velocities, not rounded poses.
        // Setters below operate solely on the detached handles.
        for(const auto& B:host.bodies){
            const auto from=source.nativeBody(B.key),to=candidate->nativeBody(B.key);
            if(!b2Body_IsValid(from)||!b2Body_IsValid(to)||B2_ID_EQUALS(from,to)||
               !candidate->bindingValid(B.key)||b2Body_GetType(from)!=b2Body_GetType(to))return {};
            if(B.shape!=Shape::StaticBox){
                const auto t=b2Body_GetTransform(from);
                b2Body_SetTransform(to,t.p,t.q);
                b2Body_SetLinearVelocity(to,b2Body_GetLinearVelocity(from));
                b2Body_SetAngularVelocity(to,b2Body_GetAngularVelocity(from));
            }
            const auto P=candidate->pose(B.key);
            if(P.p.x!=B.pose.p.x||P.p.z!=B.pose.p.z||P.v.x!=B.pose.v.x||P.v.z!=B.pose.v.z||
               P.angle!=B.pose.angle||P.omega!=B.pose.omega)return {};
        }
        // No host history, contact cache or events are cloned or claimed.
        // Logical stamp is that of the completed common tick, never a
        // simulated future tick. Preserve ID tombstones and actual intents.
        candidate->frame=host.frame;candidate->revision=host.revision;candidate->high=host.high;
        candidate->confirmed=host.frame;candidate->intents=source.intents;
        candidate->pending.clear();candidate->history.clear();candidate->bytes=0;
        if(!candidate->capture())return {};
        return candidate;
    }
public:
    // Existing live authority prerequisites unchanged.
    static std::optional<Seed> capture(const Coordinator& clock,const Registry& registry,uint64_t ownPlayer,
            ContinuousDomainState* steps=nullptr){
        const auto& session=clock.session;const auto& w=session.world;
        if(steps)*steps={};
        if(!clock.healthy()||session.limitedRig()||!clock.departures.empty()||session.confirmed!=w.confirmed||
           (steps&&!w.continuousSteps))return {};
        auto seed=captureWorld(w,registry,ownPlayer,clock.origin(),session.players);
        if(seed&&steps)*steps=FrozenDomain::stepSidecar(*seed,w);
        return seed;
    }
};
}
