#pragma once
// H-owned read-only physical witness for the future D8 structural barrier.
// No mutation, field/registry owner, clock, wire, snapshot or independent
// admission. All calls require D8's actual staged common world and trusted
// descriptor. Compare at the SAME completed tick before/after pivot removal.
// No native handles persisted in the witness.
#include "HybridPendulum.h"
#include <span>
namespace d32::hybrid {
struct RetainedBody {
    Key key;
    Pose pose;
    float mass=0,inertia=0,friction=0;
    XZ center;
    XZ half;
};
struct PhysicalSuccessorWitness {
    uint64_t epoch=0,frame=0,revision=0,high=0,group=0,generation=0,feature=0;
    Key anchor,upper,lower;
    std::array<RetainedBody,2> bodies;
    XZ lowerA,lowerB;
};
inline bool scalarNear(float a,float b,float tolerance=.001f){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=tolerance;}
inline bool vectorNear(XZ a,XZ b,float tolerance=.001f){return scalarNear(a.x,b.x,tolerance)&&scalarNear(a.z,b.z,tolerance);}
inline bool exactVec(XZ a,XZ b){return finite(a)&&finite(b)&&a.x==b.x&&a.z==b.z;}
inline bool exactPose(const Pose& a,const Pose& b){
    return topology::motion(a)&&topology::motion(b)&&exactVec(a.p,b.p)&&exactVec(a.v,b.v)&&a.angle==b.angle&&a.omega==b.omega;
}
inline bool exactBody(const RetainedBody& a,const RetainedBody& b){
    return a.key==b.key&&exactPose(a.pose,b.pose)&&a.mass==b.mass&&a.inertia==b.inertia&&a.friction==b.friction&&
           exactVec(a.center,b.center)&&exactVec(a.half,b.half);
}
inline bool exactHinge(const World& world,const topology::Joint& want){
    auto j=world.nativeJoint(want.key);
    auto a=world.nativeBody(want.a),b=world.nativeBody(want.b);
    if(!b2Joint_IsValid(j)||!b2Body_IsValid(a)||!b2Body_IsValid(b)||!world.bindingValid(want.key)||
       b2Joint_GetType(j)!=b2_revoluteJoint||!B2_ID_EQUALS(b2Joint_GetBodyA(j),a)||!B2_ID_EQUALS(b2Joint_GetBodyB(j),b)||
       b2Joint_GetCollideConnected(j)||b2RevoluteJoint_IsLimitEnabled(j)||b2RevoluteJoint_IsMotorEnabled(j)||b2RevoluteJoint_IsSpringEnabled(j))return false;
    auto A=b2Joint_GetLocalFrameA(j),B=b2Joint_GetLocalFrameB(j);
    return vectorNear(cm(A.p),want.localA)&&vectorNear(cm(B.p),want.localB)&&
           scalarNear(A.q.c,1)&&scalarNear(A.q.s,0)&&scalarNear(B.q.c,1)&&scalarNear(B.q.s,0);
}
inline bool exactJointCount(const World& world,Key body,std::span<const Key> expected){
    const auto id=world.nativeBody(body);
    if(!b2Body_IsValid(id)||!world.bindingValid(body)||b2Body_GetJointCount(id)!=int(expected.size())||expected.size()>2)return false;
    std::array<b2JointId,2> joints{};
    if(b2Body_GetJoints(id,joints.data(),int(joints.size()))!=int(expected.size()))return false;
    for(auto key:expected){
        auto j=world.nativeJoint(key);
        if(!b2Joint_IsValid(j)||std::count_if(joints.begin(),joints.begin()+expected.size(),[&](auto v){return B2_ID_EQUALS(v,j);})!=1)return false;
    }
    return true;
}
inline std::optional<RetainedBody> readRetained(const World& w,const topology::Body& want){
    const auto b=w.nativeBody(want.key);
    if(!b2Body_IsValid(b)||!w.bindingValid(want.key)||b2Body_GetType(b)!=b2_dynamicBody||!b2Body_IsEnabled(b)||
       b2Body_GetShapeCount(b)!=1)return {};
    auto locks=b2Body_GetMotionLocks(b);
    if(locks.linearX||locks.linearY||locks.angularZ||!scalarNear(b2Body_GetGravityScale(b),1)||
       !scalarNear(b2Body_GetLinearDamping(b),0)||!scalarNear(b2Body_GetAngularDamping(b),0))return {};
    b2ShapeId shape{};
    if(b2Body_GetShapes(b,&shape,1)!=1||!b2Shape_IsValid(shape)||b2Shape_IsSensor(shape)||b2Shape_GetType(shape)!=b2_polygonShape)return {};
    auto filter=b2Shape_GetFilter(shape),def=b2DefaultFilter();
    if(filter.categoryBits!=def.categoryBits||filter.maskBits!=def.maskBits||filter.groupIndex!=def.groupIndex)return {};
    auto poly=b2Shape_GetPolygon(shape);
    if(poly.count!=4||!scalarNear(poly.radius,0)||!vectorNear(cm(poly.centroid),{}))return {};
    XZ half{};unsigned mask=0;
    for(int i=0;i<poly.count;++i){auto v=cm(poly.vertices[i]);half.x=std::max(half.x,std::abs(v.x));half.z=std::max(half.z,std::abs(v.z));}
    for(int i=0;i<poly.count;++i){auto v=cm(poly.vertices[i]);if(!scalarNear(std::abs(v.x),half.x)||!scalarNear(std::abs(v.z),half.z))return {};
        mask|=1u<<((v.x>0?1:0)+(v.z>0?2:0));}
    if(mask!=15||!vectorNear(half,want.half))return {};
    RetainedBody actual{want.key,w.pose(want.key),b2Body_GetMass(b),b2Body_GetRotationalInertia(b),
                        b2Shape_GetFriction(shape),cm(b2Body_GetLocalCenter(b)),half};
    if(!topology::motion(actual.pose)||!scalarNear(actual.mass,want.mass)||
       !scalarNear(actual.inertia,inertiaSI(want.half,want.mass))||!vectorNear(actual.center,{})||
       !scalarNear(actual.friction,want.friction))return {};
    return actual;
}
inline std::optional<PhysicalSuccessorWitness> observeSuccessorPhysical(const World& world,const Descriptor& d,bool attached){
    auto l=describe(d);
    if(!l||!d.rodContact||!world.healthy()||!world.tick()||world.highWater()<d.first+4)return {};
    const auto anchor=l->bodies[0].key,rod=l->bodies[1].key,bob=l->bodies[2].key,upper=l->joints[0].key,lower=l->joints[1].key;
    if(!exactHinge(world,l->joints[1])||!exactJointCount(world,bob,std::array<Key,1>{lower}))return {};
    if(attached){
        auto a=world.nativeBody(anchor);
        if(!b2Body_IsValid(a)||!world.bindingValid(anchor)||b2Body_GetType(a)!=b2_staticBody||
           !vectorNear(world.pose(anchor).p,d.anchor)||!exactHinge(world,l->joints[0])||
           !exactJointCount(world,anchor,std::array<Key,1>{upper})||
           !exactJointCount(world,rod,std::array<Key,2>{upper,lower}))return {};
        b2ShapeId shape{};
        if(b2Body_GetShapeCount(a)!=1||b2Body_GetShapes(a,&shape,1)!=1||!b2Shape_IsValid(shape)||b2Shape_GetFilter(shape).maskBits!=0)return {};
    }else if(world.valid(anchor)||world.valid(upper)||!exactJointCount(world,rod,std::array<Key,1>{lower}))return {};
    auto R=readRetained(world,l->bodies[1]),P=readRetained(world,l->bodies[2]);
    if(!R||!P)return {};
    const auto j=world.nativeJoint(lower);
    return PhysicalSuccessorWitness{d.epoch,world.tick(),world.rev(),world.highWater(),d.group,d.generation,d.feature,
        anchor,upper,lower,{*R,*P},cm(b2Joint_GetLocalFrameA(j).p),cm(b2Joint_GetLocalFrameB(j).p)};
}
inline bool sameRetainedAtBoundary(const PhysicalSuccessorWitness& a,const PhysicalSuccessorWitness& b){
    // No revision/high-water assumption here: common terrain changes may
    // advance both. D8 separately owns exact overall structural closure.
    return a.epoch==b.epoch&&a.frame==b.frame&&a.group==b.group&&a.generation==b.generation&&a.feature==b.feature&&
           a.anchor==b.anchor&&a.upper==b.upper&&a.lower==b.lower&&exactBody(a.bodies[0],b.bodies[0])&&
           exactBody(a.bodies[1],b.bodies[1])&&exactVec(a.lowerA,b.lowerA)&&exactVec(a.lowerB,b.lowerB);
}
// Aggregate physical quantities about the SAME fixed world origin, SI.
// Centered payload/rod only (readRetained denies unsupported mass frame).
// At a zero-dt structural boundary all must remain exactly unchanged.
struct Aggregate {double px=0,pz=0,angular=0,kinetic=0;};
inline Aggregate aggregate(const PhysicalSuccessorWitness& w){
    Aggregate q;
    for(const auto& b:w.bodies){
        double x=b.pose.p.x*.01,z=b.pose.p.z*.01,vx=b.pose.v.x*.01,vz=b.pose.v.z*.01,omega=b.pose.omega;
        q.px+=b.mass*vx;q.pz+=b.mass*vz;q.angular+=b.inertia*omega+b.mass*(x*vz-z*vx);
        q.kinetic+=.5*b.mass*(vx*vx+vz*vz)+.5*b.inertia*omega*omega;
    }
    return q;
}
}
