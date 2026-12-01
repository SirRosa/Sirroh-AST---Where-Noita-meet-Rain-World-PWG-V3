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
};
class AuthorityReceipt {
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
        if(type!=b2_dynamicBody&&type!=b2_staticBody)return {};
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
            b.half=cm({hx,hz});b.shape=type==b2_staticBody?Shape::StaticBox:Shape::Box;break;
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
    // Called after the completed common tick, before any topology or input
    // ownership change. Refuses omitted world records, extra native shape,
    // foreign session, unowned joint, and input ledger disagreement.
    static std::optional<Seed> capture(const Coordinator& clock,const Registry& registry,uint64_t ownPlayer){
        const auto& session=clock.session;const auto& w=session.world;
        if(!clock.healthy()||!clock.departures.empty()||w.history.empty()||w.history.back().frame!=w.frame||
           w.history.back().revision!=w.revision||session.confirmed!=w.confirmed||
           registry.terrain.size()+registry.bodies.size()+registry.joints.size()!=w.records.size())return {};
        Seed s;s.epoch=w.epoch;s.frame=w.frame;s.revision=w.revision;s.high=w.high;s.nativeOrigin=clock.origin();
        s.geometryRevision=registry.geometryRevision;s.originId=registry.originId;s.ownPlayer=ownPlayer;
        s.members=registry.members;s.groups=registry.groups;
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
                auto x=body(w,rec);if(!x)return {};s.bodies.push_back(*x);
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
        std::sort(s.groups.begin(),s.groups.end(),[](auto& a,auto& b){return a.id<b.id;});
        std::sort(s.members.begin(),s.members.end(),[](auto& a,auto& b){return a.player<b.player;});
        std::vector<Key> caps;
        for(auto& m:s.members)if(!m.rig){
            auto i=std::find_if(w.intents.begin(),w.intents.end(),[&](const Intent& x){return x.pawn==m.capsule;});
            if(i==w.intents.end()||m.last.pawn!=i->pawn||m.last.targetX!=i->relativeSpeedCm||m.last.jump!=i->jumpCm||m.last.active!=i->active)return {};
            caps.push_back(m.capsule);
        }
        std::sort(caps.begin(),caps.end(),[](auto a,auto b){return a.id<b.id;});
        if(caps!=session.players||caps.size()!=w.intents.size()||!valid(s))return {};
        return s;
    }
};
}
