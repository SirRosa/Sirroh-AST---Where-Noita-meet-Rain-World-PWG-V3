#include "RigPlan32.h"
#include <iostream>
#include <vector>
#include <stdexcept>
using namespace d32;using namespace d32::p3;
static int failures=0,checks=0;
static void check(const char* name,bool pass){++checks;failures+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<name<<"\n";}
static bool near(double a,double b,double e=.005){return std::abs(a-b)<=e;}
struct Fixture {
    b2WorldId world=b2_nullWorldId;
    b2BodyId capsule=b2_nullBodyId,floor=b2_nullBodyId,prop=b2_nullBodyId;
    std::array<b2BodyId,3> parts{};std::array<b2JointId,2> joints{};
    State state{{7,0,1,256,1,0},Owner::Capsule,{7,3},{},{},3,30,80,80};
    Fixture(){
        auto wd=b2DefaultWorldDef();wd.gravity={0,-9.81f};wd.workerCount=1;
        world=b2CreateWorld(&wd);
        floor=box({0,-50},{500,50},0,{});
        prop=box({120,45},{30,45},20,{});
        capsule=makeCapsule({{0,250},{180,0},0,0});
    }
    ~Fixture(){b2DestroyWorld(world);}
    b2BodyId box(XZ pos,XZ half,float mass,XZ v){
        auto d=b2DefaultBodyDef();d.type=mass>0?b2_dynamicBody:b2_staticBody;d.position=meters(pos);d.linearVelocity=meters(v);d.enableSleep=false;d.enableContactRecycling=false;
        auto id=b2CreateBody(world,&d);auto h=meters(half);
        auto sh=b2DefaultShapeDef();sh.density=mass/(4*h.x*h.y);sh.material.friction=.35f;
        auto shape=b2MakeBox(h.x,h.y);b2CreatePolygonShape(id,&sh,&shape);return id;
    }
    b2BodyId makeCapsule(Pose p){
        auto d=b2DefaultBodyDef();d.type=b2_dynamicBody;d.position=meters(p.p);d.linearVelocity=meters(p.v);d.motionLocks.angularZ=true;d.enableSleep=false;
        auto id=b2CreateBody(world,&d);float r=state.radius*.01f,h=(state.halfHeight-state.radius)*.01f;
        b2Capsule cap{{0,-h},{0,h},r};auto s=b2DefaultShapeDef();s.density=state.mass/(4*r*h+3.14159265358979323846f*r*r);b2CreateCapsuleShape(id,&s,&cap);return id;
    }
    Pose pose(b2BodyId id)const{auto q=b2Body_GetRotation(id);return {cm(b2Body_GetPosition(id)),cm(b2Body_GetLinearVelocity(id)),std::atan2(q.s,q.c),b2Body_GetAngularVelocity(id)};}
    std::array<Part,3> actual(const EnterPlan& p)const{
        auto a=p.parts;for(size_t i=0;i<3;++i){a[i].pose=pose(parts[i]);a[i].mass=b2Body_GetMass(parts[i]);a[i].inertia=b2Body_GetRotationalInertia(parts[i]);}return a;
    }
    std::vector<uint8_t> snapshot()const{int n=b2World_GetSnapshot(world,nullptr,0);if(n<=0)throw std::runtime_error("snapshot size");std::vector<uint8_t> data(n);if(b2World_GetSnapshot(world,data.data(),n)!=n)throw std::runtime_error("snapshot");return data;}
    bool clearance(const Stamp& stamp,XZ center,float radius,float hh,const std::array<Key,3>& ignore)const{
        if(stamp!=state.stamp||ignore!=state.links)return false;
        float r=radius*.01f,h=(hh-radius)*.01f;
        b2Capsule cap{{0,-h},{0,h},r};b2Transform x{meters(center),b2MakeRot(0)};
        // Exact fixture closure: these are all non-rig bodies. Runtime adapter
        // must enumerate the complete domain registry, not hardcode two bodies.
        for(auto id:{floor,prop}){
            b2ShapeId shape{};if(b2Body_GetShapes(id,&shape,1)!=1)return false;
            auto p=b2Shape_GetPolygon(shape);
            auto m=b2CollidePolygonAndCapsule(&p,&cap,b2InvMulTransforms(b2Body_GetTransform(id),x));
            for(int i=0;i<m.pointCount;++i)if(m.points[i].separation<-.005f)return false;
        }
        return true;
    }
    bool commitEnter(const EnterPlan& p,bool failAfterRemove=false){
        if(p.before!=state||!b2Body_IsValid(capsule))return false;
        const auto pre=snapshot();const auto old=capsule;
        b2DestroyBody(capsule); // no step while representation is incomplete
        if(failAfterRemove){
            if(!b2World_RestoreFromSnapshot(world,pre.data(),int(pre.size())))throw std::runtime_error("restore");
            capsule=old;return false;
        }
        for(size_t i=0;i<3;++i)parts[i]=box(p.parts[i].pose.p,p.parts[i].half,p.parts[i].mass,p.parts[i].pose.v);
        for(size_t i=0;i<2;++i){
            auto d=b2DefaultRevoluteJointDef();d.base.bodyIdA=parts[i];d.base.bodyIdB=parts[i+1];
            d.base.localFrameA.p=meters(p.hinges[i].localA);d.base.localFrameB.p=meters(p.hinges[i].localB);
            joints[i]=b2CreateRevoluteJoint(world,&d);
        }
        if(b2Body_IsValid(old))throw std::runtime_error("dual owner");
        capsule=b2_nullBodyId;state=p.after;return true;
    }
    bool commitRecover(const RecoveryPlan& p){
        if(p.before!=state||!clearance(state.stamp,p.capsulePose.p,state.radius,state.halfHeight,state.links))return false;
        auto old=parts;auto oldJ=joints;
        for(auto j:joints)b2DestroyJoint(j);
        for(auto id:parts)b2DestroyBody(id);
        capsule=makeCapsule(p.capsulePose);state=p.after;
        for(auto id:old)if(b2Body_IsValid(id))return false;
        for(auto j:oldJ)if(b2Joint_IsValid(j))return false;
        parts={};joints={};return b2Body_IsValid(capsule);
    }
    void step(){for(int i=0;i<4;++i)b2World_Step(world,1.f/240,1);++state.stamp.tick;}
};
int main(){
    {
        Fixture f;auto original=f.pose(f.capsule);auto p=enter(f.state,f.state.stamp,true,original);
        check("valid capsule entry",p.has_value());if(!p)return 1;
        auto stale=f.state.stamp;stale.revision++;
        check("stale revision rejected",!enter(f.state,stale,true,original));
        check("client authority rejected",!enter(f.state,f.state.stamp,false,original));
        auto bad=original;bad.omega=1;
        check("locked capsule angular mismatch rejected",!enter(f.state,f.state.stamp,true,bad));
        auto h=f.state.high;auto hash=b2World_GetStateHash(f.world);
        check("injected partial transition restores actual solver",!f.commitEnter(*p,true)&&f.state.high==h&&b2Body_IsValid(f.capsule)&&b2World_GetStateHash(f.world)==hash);
        check("single owner at boundary",f.commitEnter(*p)&&f.state.owner==Owner::Rig&&B2_IS_NULL(f.capsule)&&f.state.stamp.tick==0);
        check("duplicate plan rejected",!f.commitEnter(*p));
        auto a=f.actual(*p);auto m=massState(f.state,a);
        check("actual mass COM and linear momentum conserved",m&&near(m->mass,80)&&near(m->center.x,original.p.x)&&near(m->center.z,original.p.z)&&near(m->velocity.x,original.v.x)&&near(m->velocity.z,original.v.z)&&near(m->angular,0));
        check("both real joints valid",b2Joint_IsValid(f.joints[0])&&b2Joint_IsValid(f.joints[1]));
        auto clear=[&](auto... args){return f.clearance(args...);};
        auto wrong=a;wrong[0].key.id++;
        check("wrong rig receipt rejected",!recover(f.state,f.state.stamp,true,wrong,.1,clear));
        auto rotating=a;rotating[1].pose.omega=3;
        check("excess rotation rejected",!recover(f.state,f.state.stamp,true,rotating,.1,clear));
        check("client recovery rejected",!recover(f.state,f.state.stamp,false,a,.1,clear));
        auto blocked=a;for(auto& part:blocked)part.pose.p.z-=240;
        check("actual floor overlap rejects recovery",!recover(f.state,f.state.stamp,true,blocked,.1,clear));
        auto rec=recover(f.state,f.state.stamp,true,a,.1,clear);
        check("clear upright recovery receipt",rec.has_value());if(!rec)return 1;
        check("single capsule new key after recovery",f.commitRecover(*rec)&&f.state.owner==Owner::Capsule&&f.state.capsule.id==h+6&&f.state.stamp.sequence==2&&f.state.stamp.tick==0);
        auto now=f.pose(f.capsule);
        check("recovery no artificial relocation or linear impulse",near(now.p.x,original.p.x)&&near(now.p.z,original.p.z)&&near(now.v.x,original.v.x)&&near(now.v.z,original.v.z));
        check("replayed recovery rejected",!f.commitRecover(*rec));
    }
    {
        Fixture f;auto p=enter(f.state,f.state.stamp,true,f.pose(f.capsule));if(!p||!f.commitEnter(*p))return 1;
        float maxTorque=0,maxJoint=0;int contacts=0;auto prop0=f.pose(f.prop);
        for(int frame=0;frame<120;++frame){
            for(int micro=0;micro<4;++micro){
                for(size_t i=0;i<2;++i){
                    auto a=f.pose(f.parts[i]),b=f.pose(f.parts[i+1]);
                    auto t=motor(b.angle-a.angle,b.omega-a.omega,0,20,3,15);if(!t)return 1;
                    maxTorque=std::max(maxTorque,std::abs(*t));
                    b2Body_ApplyTorque(f.parts[i],-*t,true);b2Body_ApplyTorque(f.parts[i+1],*t,true);
                }
                b2World_Step(f.world,1.f/240,1);
                for(auto id:f.parts){
                    int n=b2Body_GetContactCapacity(id);std::vector<b2ContactData> c(n);
                    if(n)c.resize(b2Body_GetContactData(id,c.data(),n));
                    for(auto& q:c){auto a=b2Shape_GetBody(q.shapeIdA),b=b2Shape_GetBody(q.shapeIdB);if(B2_ID_EQUALS(a,f.prop)||B2_ID_EQUALS(b,f.prop))contacts+=q.manifold.pointCount;}
                }
                for(auto j:f.joints){
                    auto a=b2Body_GetWorldPoint(b2Joint_GetBodyA(j),b2Joint_GetLocalFrameA(j).p);
                    auto b=b2Body_GetWorldPoint(b2Joint_GetBodyB(j),b2Joint_GetLocalFrameB(j).p);
                    maxJoint=std::max(maxJoint,100*b2Length(b2Sub(a,b)));
                }
            }
            ++f.state.stamp.tick;
        }
        auto moved=f.pose(f.prop);auto parts=f.actual(*p);
        std::cout<<"contacts="<<contacts<<" prop_dx_cm="<<moved.p.x-prop0.p.x<<" torque_nm="<<maxTorque<<" max_joint_cm="<<maxJoint<<"\n";
        check("real ragdoll prop contacts and displacement",contacts>0&&std::abs(moved.p.x-prop0.p.x)>1);
        check("bounded motor and actual joint closure",maxTorque<=15.001f&&maxJoint<=5);
        check("finite actual body states",massState(f.state,parts).has_value());
        check("nonfinite motor rejected",!motor(0,0,std::numeric_limits<float>::quiet_NaN(),1,1,1));
        check("motor saturation",motor(0,0,3,5000,0,15)==15.f);
        check("negative cap rejected",!motor(0,0,0,1,1,-1));
    }
    std::cout<<"P3_RESULT "<<checks-failures<<"/"<<checks<<" PASS\n";return failures?1:0;
}
