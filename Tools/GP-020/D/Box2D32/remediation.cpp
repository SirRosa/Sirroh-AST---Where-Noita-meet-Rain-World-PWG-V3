// GP-020-D Decision-01 isolated feasibility probe; not an AST integration.
#include <box2d/box2d.h>
#include <box2d/math_functions.h>
#include "dynamic_mover.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <iomanip>
#include <vector>
#include <fstream>
#include <limits>
#include <cstdlib>
#include <string>

static constexpr float dt=1.f/60.f, drive=700.f, air=100.f;
static constexpr int subs=4;
static int refresh=1;
static bool referenceOnly=false;
static constexpr float penetrationGate=.025f, forceGate=drive+1.f;
static int fails=0;
static bool diagnosticCCD=false;
static std::ofstream micro;
static const char* currentPhase="setup";
static int currentFrame=-1;
static std::ofstream trace;
using Clock=std::chrono::steady_clock;
static double us(Clock::time_point a){return std::chrono::duration<double,std::micro>(Clock::now()-a).count();}
static void gate(const char* label,bool ok){std::cout<<(ok?"PASS ":"FAIL ")<<label<<"\n";if(!ok)++fails;}
static float absf(float x){return std::abs(x);}
static b2BodyId body(b2WorldId w,b2BodyType type,float x,float y,bool lock=true,float g=1.f){
    auto d=b2DefaultBodyDef();d.type=type;d.position={x,y};d.motionLocks.angularZ=lock;
    d.gravityScale=g;d.enableSleep=false;d.enableContactRecycling=false;
    return b2CreateBody(w,&d);
}
static b2ShapeId box(b2BodyId b,float hx,float hy,float mass,float friction=.25f){
    auto d=b2DefaultShapeDef();d.material.friction=friction;d.density=mass/(4*hx*hy);
    auto p=b2MakeBox(hx,hy);return b2CreatePolygonShape(b,&d,&p);
}
static b2ShapeId circle(b2BodyId b,float r,float mass){
    auto d=b2DefaultShapeDef();d.density=mass/(3.14159265358979323846f*r*r);d.material.friction=0;
    b2Circle c={{0,0},r};return b2CreateCircleShape(b,&d,&c);
}
static b2WorldId world(float gravity=-9.81f){
    auto d=b2DefaultWorldDef();d.gravity={0,gravity};d.workerCount=1;
    auto w=b2CreateWorld(&d);return w;
}
static std::vector<b2ContactData> contacts(b2BodyId b){
    int n=b2Body_GetContactCapacity(b);std::vector<b2ContactData> a(n);
    if(n)a.resize(b2Body_GetContactData(b,a.data(),n));
    std::sort(a.begin(),a.end(),[](auto& x,auto& y){return x.contactId.index1<y.contactId.index1;});
    return a;
}
struct Contact{float impulse=0,minSep=0;int points=0;};
static Contact contact(b2BodyId a,b2BodyId b){
    Contact r;
    for(auto& c:contacts(a)){
        auto ba=b2Shape_GetBody(c.shapeIdA),bb=b2Shape_GetBody(c.shapeIdB);
        if(!B2_ID_EQUALS(ba,b)&&!B2_ID_EQUALS(bb,b))continue;
        for(int i=0;i<c.manifold.pointCount;++i){
            auto& p=c.manifold.points[i];r.impulse+=p.totalNormalImpulse;
            r.minSep=std::min(r.minSep,p.separation);++r.points;
        }
    }return r;
}
// Fresh post-step collision manifold at the current transforms, distinct from
// cached/recycled contact manifold. Diagnostic only: original scored gates unchanged.
static b2LocalManifold freshManifold(b2BodyId pawn,b2BodyId other){
    b2ShapeId a,b;if(b2Body_GetShapes(pawn,&a,1)!=1||b2Body_GetShapes(other,&b,1)!=1)return {};
    auto cap=b2Shape_GetCapsule(a);auto xa=b2Body_GetTransform(pawn),xb=b2Body_GetTransform(other);
    b2LocalManifold m{};
    if(b2Shape_GetType(b)==b2_polygonShape){auto poly=b2Shape_GetPolygon(b);m=b2CollidePolygonAndCapsule(&poly,&cap,b2InvMulTransforms(xb,xa));}
    else if(b2Shape_GetType(b)==b2_circleShape){auto c=b2Shape_GetCircle(b);m=b2CollideCapsuleAndCircle(&cap,&c,b2InvMulTransforms(xa,xb));}
    return m;
}
static float freshSeparation(b2BodyId pawn,b2BodyId other){auto m=freshManifold(pawn,other);float sep=0;for(int i=0;i<m.pointCount;++i)sep=std::min(sep,m.points[i].separation);return sep;
}
static float len(b2Vec2 a){return std::sqrt(a.x*a.x+a.y*a.y);}
struct Scene{
    b2WorldId w; DynamicMover m;
    b2BodyId floor,wall=b2_nullBodyId,obj=b2_nullBodyId,bob=b2_nullBodyId,anchor=b2_nullBodyId,chunk=b2_nullBodyId;
    b2JointId hinge=b2_nullJointId;
    Scene(){
        w=world();floor=body(w,b2_staticBody,0,-.5f);box(floor,50,.5f,0,.4f);
        DynamicMoverDef d;d.position={0,1.4f};d.capsule={{0,-.5f},{0,.5f},.3f};
        d.density=80.f/(.6f+3.14159265358979323846f*.09f);
        d.filter.categoryBits=2;d.filter.maskBits=1;
        d.gravityScale=1;d.maxGroundForce=drive;d.maxAirForce=air;d.maxSpeed=4;
        d.pogoCompressionScale=3;d.pogoTensionScale=1;d.pogoRestLength=.9f;
        m.Create(w,&d);
    }
    ~Scene(){b2DestroyWorld(w);}
    void addBox(float mass,bool pinned){
        obj=body(w,b2_dynamicBody,pinned?2.75f:2.f,1.f);box(obj,.45f,1.f,mass);
        if(pinned){wall=body(w,b2_staticBody,3.5f,1.5f);box(wall,.25f,1.5f,0);}
    }
    void addBob(float x){
        anchor=body(w,b2_staticBody,x,4);
        bob=body(w,b2_dynamicBody,x,1.5f,false);circle(bob,.45f,80);
        auto d=b2DefaultRevoluteJointDef();d.base.bodyIdA=anchor;d.base.bodyIdB=bob;
        d.base.localFrameB.p={0,2.5f};hinge=b2CreateRevoluteJoint(w,&d);
        b2Body_SetLinearVelocity(bob,{1,0});
    }
    Contact observed{},observedWall{};float maxForce=0,postFresh=0,peakOtherSpeed=0,peakSep=0;int peakSub=-1;float minBefore=0,peakClosing=0;double correctionWork=0;float supportPeak=0;int samples=0;
    void step(float input){
        observed={};observedWall={};maxForce=0;postFresh=0;peakOtherSpeed=0;minBefore=0;peakClosing=0;correctionWork=0;supportPeak=0;peakSub=-1;peakSep=0;samples=0;
        m.Update(dt,input);
        b2BodyId other=b2Body_IsValid(obj)?obj:bob;
        for(int i=0;i<refresh;++i){
            float preSep=0,rel=0,preVx=b2Body_GetLinearVelocity(m.m_moverId).x,preOther=0;
            if(b2Body_IsValid(other)){
                preSep=freshSeparation(m.m_moverId,other);auto pa=b2Body_GetPosition(m.m_moverId),pb=b2Body_GetPosition(other);
                auto va=b2Body_GetLinearVelocity(m.m_moverId),vb=b2Body_GetLinearVelocity(other);auto d=b2Sub(pb,pa);auto n=b2Normalize(d);rel=b2Dot(b2Sub(vb,va),n);preOther=vb.x;
            }
            b2World_Step(w,dt/refresh,subs/refresh);++samples;
            float f=absf(b2Joint_GetConstraintForce(m.m_moverJointId).x);maxForce=std::max(maxForce,f);
            float support=b2Joint_IsValid(m.m_pogoJointId)?len(b2Joint_GetConstraintForce(m.m_pogoJointId)):0;supportPeak=std::max(supportPeak,support);
            if(b2Body_IsValid(other)){
                auto c=contact(m.m_moverId,other);float fresh=freshSeparation(m.m_moverId,other);
                observed.impulse+=c.impulse;observed.points=std::max(observed.points,c.points);observed.minSep=std::min(observed.minSep,c.minSep);
                postFresh=std::min(postFresh,fresh);peakOtherSpeed=std::max(peakOtherSpeed,len(b2Body_GetLinearVelocity(other)));minBefore=std::min(minBefore,preSep);peakClosing=std::min(peakClosing,rel);
                if(std::min(c.minSep,fresh)<peakSep){peakSep=std::min(c.minSep,fresh);peakSub=i;}
                float pv=b2Body_GetLinearVelocity(m.m_moverId).x,ov=b2Body_GetLinearVelocity(other).x;
                // Signed contact-work proxy from total normal impulse and center-relative speed, NOT exact internal bias work.
                auto d=b2Sub(b2Body_GetPosition(other),b2Body_GetPosition(m.m_moverId));auto n=b2Normalize(d);float postRel=b2Dot(b2Sub(b2Body_GetLinearVelocity(other),b2Body_GetLinearVelocity(m.m_moverId)),n);
                double work=c.impulse*.5*(rel+postRel);correctionWork+=work;
                if(currentFrame>=0)micro<<currentPhase<<','<<currentFrame<<','<<i<<','<<dt/refresh<<','<<subs/refresh<<','<<preSep<<','<<c.minSep<<','<<fresh<<','<<rel<<','<<postRel<<','<<preVx<<','<<pv<<','<<preOther<<','<<ov<<','<<f<<','<<support<<','<<c.impulse<<','<<work<<'\n';
            }
            if(b2Body_IsValid(obj)&&b2Body_IsValid(wall)){auto c=contact(obj,wall);observedWall.impulse+=c.impulse;observedWall.minSep=std::min(observedWall.minSep,c.minSep);observedWall.points=std::max(observedWall.points,c.points);}
        }
    }
    void taggedStep(float input,const char* phase,int frame){currentPhase=phase;currentFrame=frame;step(input);currentFrame=-1;}
    Contact measured(b2BodyId other){return B2_ID_EQUALS(other,obj)||B2_ID_EQUALS(other,bob)?observed:Contact{};}
    void settle(){for(int i=0;i<60;++i)step(0);}
    float force(){return maxForce;}
    float jointError(){
        if(B2_IS_NULL(hinge))return 0;
        auto a=b2Body_GetWorldPoint(anchor,{0,0}),b=b2Body_GetWorldPoint(bob,{0,2.5f});
        return std::hypot(a.x-b.x,a.y-b.y);
    }
};
static void row(const char* phase,int frame,Scene& s,float input,float pre,b2BodyId other){
    auto p=b2Body_GetPosition(s.m.m_moverId);auto v=b2Body_GetLinearVelocity(s.m.m_moverId);
    auto q=b2Body_GetPosition(other);auto u=b2Body_GetLinearVelocity(other);auto c=s.measured(other);
    trace<<phase<<','<<frame<<','<<input<<','<<pre<<','<<p.x<<','<<p.y<<','<<v.x<<','<<v.y<<','<<q.x<<','<<q.y<<','<<u.x<<','<<u.y<<','<<s.force()<<','<<c.impulse<<','<<c.minSep<<','<<s.postFresh<<','<<s.jointError()<<','<<b2World_GetStateHash(s.w)<<'\n';
}
struct Push{float dx30=0,peakForce=0,impulse=0,minSep=0,freshMin=0;int hit=-1,peakFrame=-1,peakSub=-1;};
static Push freePush(float mass){
    Scene s;s.addBox(mass,false);if(diagnosticCCD)b2Body_SetBullet(s.m.m_moverId,true);s.settle();Push r;float atHit=0;
    for(int i=0;i<180;++i){
        float pre=b2Body_GetLinearVelocity(s.m.m_moverId).x;
        s.taggedStep(i<120?1:0,mass<50?"light":"heavy",i);auto c=s.observed;
        r.peakForce=std::max(r.peakForce,s.force());r.impulse+=c.impulse;if(std::min(c.minSep,s.postFresh)<std::min(r.minSep,r.freshMin)){r.peakFrame=i;r.peakSub=s.peakSub;}r.minSep=std::min(r.minSep,c.minSep);r.freshMin=std::min(r.freshMin,s.postFresh);
        if(r.hit<0&&c.impulse>.01f){r.hit=i;atHit=b2Body_GetPosition(s.obj).x;}
        if(r.hit>=0&&i==r.hit+30)r.dx30=b2Body_GetPosition(s.obj).x-atHit;
        row(mass<50?"light":"heavy",i,s,i<120?1:0,pre,s.obj);
    }
    std::cout<<"free mass="<<mass<<" first_hit="<<r.hit<<" dx_after_30="<<r.dx30<<" impulse="<<r.impulse<<" peak_force="<<r.peakForce<<" min_sep="<<r.minSep<<" fresh_poststep_min="<<r.freshMin<<" peak_frame="<<r.peakFrame<<" peak_sub="<<r.peakSub<<"\n";
    gate("free body contacted and pushed",r.hit>=0&&r.dx30>.05f&&r.impulse>1);
    gate("free bounded drive/contact",r.peakForce<=forceGate&&r.minSep>=-penetrationGate&&r.freshMin>=-penetrationGate);
    return r;
}
// Direct dynamic-dynamic joint: no floor/gravity, isolates reciprocal motor impulse.
// A zero-force counterexample must fail the same positive-response predicate.
static bool reciprocal(float maxF){
    auto w=world(0);auto a=body(w,b2_dynamicBody,-4,0),b=body(w,b2_dynamicBody,4,0);
    box(a,.4f,.4f,100);box(b,.4f,.4f,80);
    auto d=b2DefaultMoverJointDef();d.base.bodyIdA=a;d.base.bodyIdB=b;
    d.linearVelocity={4,0};d.maxVelocityForce={maxF,0};
    auto j=b2CreateMoverJoint(w,&d);float peak=0,maxMomentumError=0;
    for(int i=0;i<15;++i){
        for(int k=0;k<refresh;++k)b2World_Step(w,dt/refresh,subs/refresh);peak=std::max(peak,absf(b2Joint_GetConstraintForce(j).x));
        maxMomentumError=std::max(maxMomentumError,absf(b2Body_GetMass(a)*b2Body_GetLinearVelocity(a).x+b2Body_GetMass(b)*b2Body_GetLinearVelocity(b).x));
    }
    float va=b2Body_GetLinearVelocity(a).x,vb=b2Body_GetLinearVelocity(b).x;
    std::cout<<"direct joint budget="<<maxF<<" va="<<va<<" vb="<<vb<<" peak_force="<<peak<<" max_momentum_error="<<maxMomentumError<<"\n";
    bool pass=va<-.1f&&vb>.1f&&peak<=maxF+1&&maxMomentumError<.05f;
    b2DestroyWorld(w);return pass;
}
static void reverse(){
    Scene s;s.settle();s.obj=body(s.w,b2_dynamicBody,2.2f,1.4f,false,0);circle(s.obj,.45f,120);
    if(diagnosticCCD)b2Body_SetBullet(s.obj,true);
    b2Body_SetLinearVelocity(s.obj,{-5,0});float minV=0,imp=0,minSep=0,peakF=0,freshMin=0;int peakFrame=-1;
    for(int i=0;i<90;++i){
        float pre=b2Body_GetLinearVelocity(s.m.m_moverId).x;s.taggedStep(0,"reverse",i);auto c=s.observed;
        minV=std::min(minV,b2Body_GetLinearVelocity(s.m.m_moverId).x);imp+=c.impulse;
        if(std::min(c.minSep,s.postFresh)<std::min(minSep,freshMin))peakFrame=i;minSep=std::min(minSep,c.minSep);freshMin=std::min(freshMin,s.postFresh);peakF=std::max(peakF,s.force());row("reverse",i,s,0,pre,s.obj);
    }
    std::cout<<"reverse min_pawn_v="<<minV<<" impulse="<<imp<<" min_sep="<<minSep<<" force="<<peakF<<" fresh_poststep_min="<<freshMin<<" peak_frame="<<peakFrame<<"\n";
    gate("reverse impact moves idle driven pawn",minV<-.1f&&imp>1&&minSep>=-penetrationGate&&freshMin>=-penetrationGate&&peakF<=forceGate);
}
static void airBudget(){
    Scene s;s.settle();float peakGround=0;for(int i=0;i<30;++i){s.step(0);if(b2Joint_IsValid(s.m.m_pogoJointId))peakGround=std::max(peakGround,len(b2Joint_GetConstraintForce(s.m.m_pogoJointId)));}
    bool jumped=s.m.Jump();float peakAir=0,peakVy=0;int airFrames=0;
    for(int i=0;i<90;++i){
        s.step(1);peakVy=std::max(peakVy,b2Body_GetLinearVelocity(s.m.m_moverId).y);
        if(!s.m.m_onGround){++airFrames;peakAir=std::max(peakAir,s.force());}
    }
    float mass=b2Body_GetMass(s.m.m_moverId);
    std::cout<<"jump jumped="<<jumped<<" mass="<<mass<<" air_frames="<<airFrames<<" peak_air_force="<<peakAir<<" peak_vy="<<peakVy<<" settled_pogo_force="<<peakGround<<" weight="<<mass*9.81f<<"\n";
    gate("actual sample jump and bounded air drive",jumped&&airFrames>5&&peakVy>1&&peakAir<=air+1);
    gate("settled pogo supports pawn within configured compression cap",peakGround>mass*9.81f*.5f&&peakGround<=3*mass*9.81f+1);
}
static void pendulum(){
    Scene s;s.addBob(2.4f);s.settle();float err=0,imp=0,maxV=0,minSep=0,minClearance=100;
    for(int i=0;i<150;++i){
        float pre=b2Body_GetLinearVelocity(s.m.m_moverId).x;s.taggedStep(i<90?1:0,"pendulum",i);
        auto c=s.observed;err=std::max(err,s.jointError());imp+=c.impulse;
        maxV=std::max(maxV,len(b2Body_GetLinearVelocity(s.bob)));minSep=std::min(minSep,std::min(c.minSep,s.postFresh));
        minClearance=std::min(minClearance,float(b2Body_GetPosition(s.bob).y)-.45f);
        row("pendulum",i,s,i<90?1:0,pre,s.bob);
    }
    std::cout<<"pendulum error="<<err<<" impulse="<<imp<<" peak_v="<<maxV<<" min_sep="<<minSep<<" clearance="<<minClearance<<"\n";
    gate("pendulum contact and stable constraint",imp>1&&err<=.05f&&maxV<12&&minSep>=-penetrationGate&&minClearance>.25f);
}
static void appendFloat(std::vector<uint64_t>& v,float f){uint32_t u;std::memcpy(&u,&f,4);v.push_back(u);}
static void appendBody(std::vector<uint64_t>& v,b2BodyId b){
    v.push_back(b2Body_IsValid(b));if(!b2Body_IsValid(b))return;
    auto p=b2Body_GetPosition(b);auto q=b2Body_GetRotation(b);auto u=b2Body_GetLinearVelocity(b);
    for(float f:{float(p.x),float(p.y),q.c,q.s,u.x,u.y,b2Body_GetAngularVelocity(b)})appendFloat(v,f);
    auto cs=contacts(b);v.push_back(cs.size());
    for(auto& c:cs){v.push_back(c.contactId.index1);v.push_back(c.contactId.generation);
        v.push_back(c.shapeIdA.index1);v.push_back(c.shapeIdB.index1);
        appendFloat(v,c.manifold.normal.x);appendFloat(v,c.manifold.normal.y);v.push_back(c.manifold.pointCount);
        for(int k=0;k<c.manifold.pointCount;++k){auto& p=c.manifold.points[k];for(float f:{p.separation,p.normalImpulse,p.tangentImpulse,p.totalNormalImpulse})appendFloat(v,f);}
    }
}
static std::vector<uint64_t> state(Scene& s){
    std::vector<uint64_t> v{b2World_GetStateHash(s.w)};
    for(auto b:{s.m.m_moverId,s.obj,s.bob,s.floor,s.wall,s.chunk})appendBody(v,b);
    for(auto j:{s.m.m_moverJointId,s.m.m_pogoJointId,s.hinge}){
        v.push_back(b2Joint_IsValid(j));if(b2Joint_IsValid(j)){auto f=b2Joint_GetConstraintForce(j);appendFloat(v,f.x);appendFloat(v,f.y);appendFloat(v,b2Joint_GetConstraintTorque(j));}
    }
    for(float f:{s.m.m_velocity.x,s.m.m_velocity.y,s.m.m_pogoImpulse,s.m.m_pogoVelocity,s.m.m_pogoLength})appendFloat(v,f);
    v.push_back(s.m.m_onGround);v.push_back(s.m.m_walkable);v.push_back(s.m.m_jumping);v.push_back(s.m.m_jumpTicks);
    return v;
}
static std::vector<uint8_t> snapshot(b2WorldId w){
    int n=b2World_GetSnapshot(w,nullptr,0);if(n<=0)return {};
    std::vector<uint8_t> b(n);if(b2World_GetSnapshot(w,b.data(),n)!=n)return {};return b;
}
static void pinnedReplay(){
    Scene s;s.addBox(100,true);s.addBob(12);if(diagnosticCCD)b2Body_SetBullet(s.m.m_moverId,true);s.settle();float minSep=0,wallPen=0,peakF=0,peakSpeed=0,imp=0,lastV=0,freshMin=0;int peakFrame=-1;
    for(int i=0;i<180;++i){
        float pre=b2Body_GetLinearVelocity(s.m.m_moverId).x;s.taggedStep(1,"pinned",i);
        auto c=s.observed,cw=s.observedWall;
        if(std::min(c.minSep,s.postFresh)<std::min(minSep,freshMin))peakFrame=i;minSep=std::min(minSep,c.minSep);freshMin=std::min(freshMin,s.postFresh);wallPen=std::min(wallPen,cw.minSep);imp+=c.impulse;
        peakF=std::max(peakF,s.force());peakSpeed=std::max(peakSpeed,s.peakOtherSpeed);
        if(i>=150)lastV=std::max(lastV,absf(b2Body_GetLinearVelocity(s.m.m_moverId).x));
        row("pinned",i,s,1,pre,s.obj);
    }
    float edge=b2Body_GetPosition(s.obj).x+.45f;auto touching=contact(s.m.m_moverId,s.obj);
    std::cout<<"pinned impulse="<<imp<<" sep="<<minSep<<" wall_sep="<<wallPen<<" edge="<<edge<<" peak_force="<<peakF<<" peak_box_speed="<<peakSpeed<<" last_pawn_v="<<lastV<<" live_contact="<<touching.impulse<<" fresh_poststep_min="<<freshMin<<"\n";
    gate("pinned sustained contact blocks pawn without ejection",imp>1&&touching.impulse>0&&lastV<.15f&&edge<=3.25f+penetrationGate&&peakSpeed<2&&peakF<=forceGate&&minSep>=-penetrationGate&&freshMin>=-penetrationGate&&wallPen>=-penetrationGate);
    if(referenceOnly)return; // reference and intermediate sensitivity only
    int applicationTag=42;b2Body_SetUserData(s.obj,&applicationTag);b2Joint_SetUserData(s.hinge,&applicationTag);
    auto savedMover=s.m;auto savedWall=s.wall;auto savedChunk=s.chunk;auto original=state(s);
    auto a=Clock::now();auto image=snapshot(s.w);double captureUs=us(a);
    gate("nonempty snapshot at active contact and hinge",!image.empty()&&touching.points>0&&b2Joint_IsValid(s.hinge));
    if(image.empty())return;
    constexpr int frames=120;std::vector<std::vector<uint64_t>> expected;expected.reserve(frames);
    std::vector<double> stepTimes;stepTimes.reserve(frames);
    auto advance=[&](int i,const char* phase){
        if(i==30){b2DestroyBody(s.wall);s.wall=b2_nullBodyId;}
        if(i==75){s.chunk=body(s.w,b2_staticBody,8,.35f);box(s.chunk,.35f,.35f,0);}
        float input=i<90?1:0;float pre=b2Body_GetLinearVelocity(s.m.m_moverId).x;
        s.taggedStep(input,phase,i);row(phase,i,s,input,pre,s.obj);
    };
    float heldX=b2Body_GetPosition(s.obj).x;
    for(int i=0;i<frames;++i){auto t=Clock::now();advance(i,"forward");stepTimes.push_back(us(t));expected.push_back(state(s));}
    gate("frame-indexed topology mutation affects forward world",B2_IS_NULL(s.wall)&&b2Body_IsValid(s.chunk)&&b2Body_GetPosition(s.obj).x>heldX+.2f);
    auto bad=image;bad[0]^=0xff;uint64_t beforeBad=b2World_GetStateHash(s.w);
    gate("bad snapshot header rejected without state change",!b2World_RestoreFromSnapshot(s.w,bad.data(),int(bad.size()))&&beforeBad==b2World_GetStateHash(s.w));
    auto t=Clock::now();bool restored=b2World_RestoreFromSnapshot(s.w,image.data(),int(image.size()));double restoreUs=us(t);
    gate("restore succeeds",restored);if(!restored)return;
    s.m=savedMover;s.wall=savedWall;s.chunk=savedChunk;
    gate("application userdata requires rebinding",b2Body_GetUserData(s.obj)==nullptr&&b2Joint_GetUserData(s.hinge)==nullptr);
    b2Body_SetUserData(s.obj,&applicationTag);b2Joint_SetUserData(s.hinge,&applicationTag);
    gate("initial restored hash and explicit contact/body/joint state",original==state(s));
    int mismatch=0,first=-1;double replayUs=0;
    for(int i=0;i<frames;++i){auto r=Clock::now();advance(i,"replay");replayUs+=us(r);if(state(s)!=expected[i]){++mismatch;if(first<0)first=i;}}
    std::sort(stepTimes.begin(),stepTimes.end());
    std::cout<<"snapshot bytes="<<image.size()<<" capture_us="<<captureUs<<" restore_us="<<restoreUs<<" replay_120_us="<<replayUs<<" forward_step_p50_us="<<stepTimes[60]<<" forward_step_p95_us="<<stepTimes[113]<<" history_120_bytes="<<image.size()*120<<" mismatch_frames="<<mismatch<<" first="<<first<<"\n";
    gate("all 120 replay frames bitwise explicit state and deep world hash",mismatch==0);
}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    refresh=std::atoi(argv[1]);if(refresh!=1&&refresh!=2&&refresh!=4)return 2;
    referenceOnly=refresh!=4;
    std::string prefix="d02-refresh"+std::to_string(refresh);
    trace.open(prefix+"-frames.csv");micro.open(prefix+"-micro.csv");if(!trace||!micro)return 2;
    float hz,dr,ps;auto w=world();b2World_GetContactTuning(w,&hz,&dr,&ps);b2DestroyWorld(w);
    std::cout<<std::setprecision(9)<<"Decision02 refresh="<<refresh<<" outer_hz="<<60*refresh<<" substeps_per_outer="<<subs/refresh<<" effective_h="<<dt/subs<<" hertz="<<hz<<" damping="<<dr<<" pushSpeed="<<ps<<"\n";
    trace<<std::setprecision(9)<<"phase,frame,input,pre_vx,pawn_x,pawn_y,pawn_vx,pawn_vy,body_x,body_y,body_vx,body_vy,peak_drive_force,contact_total_normal_impulse,cached_min_separation,fresh_poststep_min_separation,joint_error,world_hash\n";
    micro<<std::setprecision(9)<<"phase,frame,micro,outer_dt,substeps,pre_fresh_sep,post_cached_sep,post_fresh_sep,pre_center_relative_normal_v,post_center_relative_normal_v,pre_pawn_vx,post_pawn_vx,pre_other_vx,post_other_vx,drive_force,support_force,total_normal_impulse,signed_contact_work_proxy\n";
    gate("direct reciprocal mover joint with bounded motor",reciprocal(drive));
    gate("negative oracle zero-force rejects positive response",!reciprocal(0));
    auto l=freePush(35),h=freePush(100);
    gate("light moves farther than heavy after equal contact duration",l.dx30>h.dx30+.05f);
    reverse();airBudget();pendulum();pinnedReplay();
    std::cout<<"RESULT refresh="<<refresh<<" failures="<<fails<<"\n";return fails?1:0;
}
