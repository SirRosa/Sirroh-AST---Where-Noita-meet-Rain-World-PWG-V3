#include "ReferenceSubset.h"
#include "RoleGate.h"
#include <box2d/box2d.h>
#include <array>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <limits>
#include <vector>
using trace_ref::Point;
namespace {
int total=0,failed=0;
void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
constexpr double Pi=3.1415926535897932384626433832795;
constexpr float Dt=1.f/60.f;
constexpr int Sub=4;
struct World {
    b2WorldId id;
    World(){auto d=b2DefaultWorldDef();d.gravity={0,-9.81f};d.workerCount=1;id=b2CreateWorld(&d);}
    ~World(){b2DestroyWorld(id);}
    World(const World&)=delete;
};
struct Drag {float l,r,b;};
b2BodyId body(World& w,const Point& p,int offset,Drag c){
    bool rod=offset==0;
    auto d=b2DefaultBodyDef();d.type=b2_dynamicBody;
    d.position={float(.01*p.x[offset]),float(.01*p.x[offset+1])};
    double a=p.x[offset+2]*Pi/180;
    d.rotation=b2MakeRotFromUnitVector({float(std::cos(a)),float(std::sin(a))});
    d.enableSleep=false;d.enableContactRecycling=false;
    d.linearDamping=c.l;d.angularDamping=rod?c.r:c.b;
    auto b=b2CreateBody(w.id,&d);
    auto s=b2DefaultShapeDef();const float x=rod?.04f:1.00099998f,z=rod?1.5f:1.00125f;
    const float mass=rod?3.000000238f:60.f;s.density=mass/(4*x*z);s.filter.maskBits=0;
    auto shape=b2MakeBox(x,z);b2CreatePolygonShape(b,&s,&shape);
    b2MassData md{};md.mass=mass;md.center={rod?0.f:-1.88184e-15f,rod?0.f:2.086315796e-5f};
    md.rotationalInertia=rod?2.251600195f:40.04343125f;
    b2Body_SetMassData(b,md);
    b2Body_SetAngularVelocity(b,float(p.x[offset+5]));
    b2Body_SetLinearVelocity(b,{float(.01*p.x[offset+3]),float(.01*p.x[offset+4])});
    return b;
}
b2JointId hinge(World& w,b2BodyId a,b2BodyId b,b2Vec2 la,b2Vec2 lb){
    auto d=b2DefaultRevoluteJointDef();d.base.bodyIdA=a;d.base.bodyIdB=b;
    d.base.localFrameA.p=la;d.base.localFrameB.p=lb;d.base.collideConnected=false;return b2CreateRevoluteJoint(w.id,&d);
}
double gap(b2JointId j){
    auto a=b2Body_GetWorldPoint(b2Joint_GetBodyA(j),b2Joint_GetLocalFrameA(j).p);
    auto b=b2Body_GetWorldPoint(b2Joint_GetBodyB(j),b2Joint_GetLocalFrameB(j).p);
    return 100*std::hypot(double(a.x-b.x),double(a.y-b.y));
}
std::array<double,12> read(b2BodyId rod,b2BodyId bob){
    std::array<double,12> a{};
    for(int i=0;i<2;++i){
        auto b=i?bob:rod;auto p=b2Body_GetPosition(b),v=b2Body_GetLinearVelocity(b);auto q=b2Body_GetRotation(b);
        int k=i*6;
        a[k]=100*p.x;a[k+1]=100*p.y;a[k+2]=std::atan2(double(q.s),double(q.c))*180/Pi;
        a[k+3]=100*v.x;a[k+4]=100*v.y;a[k+5]=b2Body_GetAngularVelocity(b);
    }
    return a;
}
// Fixed diagnostic normalizations, chosen before scoring. These are not acceptance tolerances.
constexpr std::array<double,12> scale{20,3,10,50,40,.35,40,4,3,100,40,.08};
struct Error {
    std::array<double,12> sum{};
    int n=0;
    double maxGap=0;
    bool valid=true;
    void add(const std::array<double,12>& a,const Point& b){
        for(int i=0;i<12;++i){
            if(!std::isfinite(a[i])||!std::isfinite(b.x[i])){valid=false;return;}
            double d=a[i]-b.x[i];sum[i]+=d*d;
        }
        ++n;
    }
    double score()const{
        if(!valid||!n)return std::numeric_limits<double>::infinity();
        double v=0;for(int i=0;i<12;++i)v+=sum[i]/(scale[i]*scale[i]);
        return std::sqrt(v/(12*n));
    }
};
template<size_t N> bool goodTrace(const std::array<Point,N>& data){
    if(N<2||data[0].t!=0||data[0].nativeIndex!=7)return false;
    for(size_t i=0;i<N;++i){
        for(double x:data[i].x)if(!std::isfinite(x))return false;
        if(i&&(data[i].t<=data[i-1].t||data[i].nativeIndex<=data[i-1].nativeIndex||data[i].t-data[i-1].t>.11))return false;
    }
    return true;
}
// Train only receives a bounded prefix. Held-out and B001 are evaluated once
// after choosing the lowest training error; neither can select a coefficient.
template<size_t N> Error evaluate(const std::array<Point,N>& data,size_t begin,size_t end,Drag c){
    Error e{};
    if(begin<1||begin>=end||end>N||!goodTrace(data)){e.valid=false;return e;}
    World w;auto ad=b2DefaultBodyDef();ad.position={0,5};auto a=b2CreateBody(w.id,&ad);
    auto rod=body(w,data[0],0,c),bob=body(w,data[0],6,c);
    auto ja=hinge(w,a,rod,{0,0},{0,1.5f}),jb=hinge(w,rod,bob,{0,-1.5f},{0,1});
    if(!b2Joint_IsValid(ja)||!b2Joint_IsValid(jb)){e.valid=false;return e;}
    auto before=read(rod,bob),after=before;int step=0;
    e.maxGap=std::max(gap(ja),gap(jb));
    for(size_t i=1;i<end;++i){
        double t=data[i].t;
        while(double(step)*Dt<t){
            before=after;b2World_Step(w.id,Dt,Sub);++step;after=read(rod,bob);
            e.maxGap=std::max({e.maxGap,gap(ja),gap(jb)});
        }
        double f=std::clamp((t-double(step-1)*Dt)/Dt,0.,1.);
        std::array<double,12> interp{};
        for(int k=0;k<12;++k)interp[k]=before[k]+f*(after[k]-before[k]);
        if(i>=begin)e.add(interp,data[i]);
    }
    return e;
}
void print(const char* label,Drag c,const Error& e){
    std::cout<<label<<" l="<<c.l<<" r="<<c.r<<" b="<<c.b<<" n="<<e.n<<" score="<<e.score()<<" max_joint_gap_cm="<<e.maxGap<<" rmse=";
    for(int i=0;i<12;++i){if(i)std::cout<<",";std::cout<<(e.n?std::sqrt(e.sum[i]/e.n):-1);}
    std::cout<<"\n";
}
void fit(){
    using namespace trace_ref;
    check("verified derived SP subset monotonic finite",goodTrace(SP)&&SP.size()==30);
    check("verified derived B001 authority subset monotonic finite",goodTrace(B001Authority)&&B001Authority.size()==20);
    constexpr size_t trainEnd=15; // idx0 seed, idx1..14 train, idx15..29 heldout
    Drag best{};Error bestE;bestE.valid=false;int count=0,valid=0;
    // Wider predeclared hypothesis grid including DEC005 literal/peak fit.
    for(float l:{0.f,.01f,.1f,.25f,.5f,1.f,2.f})
        for(float r:{0.f,.15f,.5f,1.f,2.f,5.f,10.f,20.f})
            for(float b:{0.f,.15f,.5f,1.f,2.f,5.f,10.f,20.f,50.f,100.f,200.f,500.f}){
                Drag c{l,r,b};auto e=evaluate(SP,1,trainEnd,c);++count;
                if(std::isfinite(e.score()))++valid;
                if(e.score()<bestE.score()){best=c;bestE=e;}
            }
    check("672 bounded candidates and all finite training traces",count==672&&valid==672&&bestE.n==14);
    auto hs=evaluate(SP,trainEnd,SP.size(),best);
    auto hm=evaluate(B001Authority,1,B001Authority.size(),best);
    check("untuned SP tail and independent authority holdout evaluated",hs.valid&&hm.valid&&hs.n==15&&hm.n==19&&std::isfinite(hs.score())&&std::isfinite(hm.score()));
    std::cout<<"FIT_CANDIDATES "<<count<<" VALID "<<valid<<"\n";
    print("FIT_SP_PREFIX",best,bestE);print("HOLDOUT_SP_TAIL",best,hs);print("HOLDOUT_B001_AUTHORITY",best,hm);
    for(auto c:{Drag{.01f,.15f,500.f},Drag{.1f,2.f,50.f}}){
        print("BASELINE_SP_PREFIX",c,evaluate(SP,1,trainEnd,c));
        print("BASELINE_SP_TAIL",c,evaluate(SP,trainEnd,SP.size(),c));
        print("BASELINE_B001_AUTHORITY",c,evaluate(B001Authority,1,B001Authority.size(),c));
    }
    std::cout<<"FIT_APPROVAL DENIED_MASS_FRAME_SHAPE_DRAG_IDENTIFIABILITY_CONTACT_AND_ROLE\n";
}
using namespace role_review;
RoleSpec spec(Role role){
    // Synthetic external identities, not actual asset paths/approved templates.
    RoleSpec s{role,3,77,"fixture.ExternalPayload","fixture-policy-v3-64",ClientActionPolicy::AuthorityOnlyChildren,{},FilterLayout::UE58_Channel64};
    bool a=role==Role::Authority;
    auto add=[&](std::string slot,std::string parent,Kind k,uint32_t ch=0,ChannelMask block=0,ChannelMask overlap=0,bool ev=false,bool local=false,bool primitive=false){
        const auto applicable=primitive||k==Kind::Root||k==Kind::Trigger||k==Kind::Grip?FilterApplicability::Primitive64:FilterApplicability::NonPrimitive;
        s.parts.push_back({slot,parent,"fixture."+slot,"template."+slot,k,ch,block,overlap,ev,local,applicable});
    };
    add("payload","",Kind::Actor,0,0,0,false,a);
    s.parts.back().exactClass=s.approvedClass;
    add("payload/root","payload",Kind::Root,0,0,0,false,a);
    add("payload/traversal","payload",Kind::Inert);
    for(auto d:Directions){
        std::string dir=d,park="payload/parkour/"+dir;
        add("payload/trigger/"+dir,"payload",Kind::Trigger,1,0,Pawn,true,a);
        add("payload/parkour-slot/"+dir,"payload",Kind::Inert);
        add("payload/interaction-slot/"+dir,"payload",Kind::Inert);
        add("payload/warp/"+dir,"payload",Kind::Inert);
        add(park,"payload",Kind::Actor,0,0,0,false,true);
        add(park+"/scene",park,Kind::Inert);
        add(park+"/spline",park,Kind::Inert,0,0,0,false,false,true);
        add(park+"/generated/0",park,Kind::Inert,0,0,0,false,false,true);
        add(park+"/generated/1",park,Kind::Inert,0,0,0,false,false,true);
        add(park+"/grip",park,Kind::Grip,17,Parkour);
        if(a){std::string p="payload/interaction/"+dir;add(p,"payload",Kind::Actor,0,0,0,false,true);
            for(auto name:{"scene","sphere","skeletal","staticmesh","widget"})add(p+"/"+name,p,Kind::Inert,0,0,0,false,false,std::string(name)!="scene");
        }
    }
    add("pendulum","",Kind::Actor,0,0,0,false,a);
    for(auto n:{"anchor","rod","joint/anchor","joint/payload","link/0","link/1","link/2","link/3","link/4","link/5"})
        add(std::string("pendulum/")+n,"pendulum",Kind::Inert,0,0,0,false,false,!std::string(n).starts_with("joint/"));
    return s;
}
RoleObservation observed(const RoleSpec& s){
    RoleObservation o{s.role,s.version,s.owner,s.approvedClass,s.immutablePolicyDigest,{},FilterLayout::UE58_Channel64};
    // Synthetic complete readback only. No live evidence is generated here.
    for(auto p:s.parts){ObservedPart row{p};row.observedChannels=p.filters==FilterApplicability::Primitive64?AllChannels:ChannelMask{0};o.parts.push_back(row);}
    return o;
}
TrustedPhysical physical(){return {3,77,"fixture-authority-hash","fixture-shape","fixture-calibration",true,true,true,3,60,2.251600195,40.04343125,0,0,0,2.086315796e-5};}
void roles(){
    const auto a=spec(Role::Authority),c=spec(Role::Proxy);
    const auto aa=observed(a),cc=observed(c);const auto p=physical();
    const Permit permit{true,true,true,true,true};const Stamp g{9,3,10,77};
    auto make=[&](){return Gate(a,c,p,permit,g);};
    check("distinct explicit role-specific manifests valid",validSpec(a)&&validSpec(c)&&a.parts.size()!=c.parts.size());
    check("observed native role asymmetry alone does not authorize omitted client policy",[]{auto s=spec(Role::Proxy);s.clientActionPolicy=ClientActionPolicy::Unreviewed;return !validSpec(s);}());
    auto missing=cc;missing.parts.pop_back();check("missing client pendulum link rejected",!make().stage(aa,missing,p));
    auto eraseSlot=[](RoleSpec s,const std::string& slot){
        s.parts.erase(std::remove_if(s.parts.begin(),s.parts.end(),[&](const SpecPart& p){return p.slot==slot;}),s.parts.end());
        return s;
    };
    check("trusted manifest cannot omit rod or joint",!validSpec(eraseSlot(a,"pendulum/rod"))&&!validSpec(eraseSlot(c,"pendulum/joint/payload")));
    check("trusted manifest cannot omit grip or generated mesh",!validSpec(eraseSlot(c,"payload/parkour/back/grip"))&&!validSpec(eraseSlot(a,"payload/parkour/front/generated/1")));
    check("authority manifest cannot omit interaction static mesh",!validSpec(eraseSlot(a,"payload/interaction/left/staticmesh")));
    auto unreviewedMirror=c;unreviewedMirror.clientActionPolicy=ClientActionPolicy::MirroredChildren;
    check("mirrored client policy needs actual full reviewed closure",!validSpec(unreviewedMirror));
    auto extra=cc;extra.parts.push_back({{"extra","payload","wrong","wrong",Kind::Inert}});check("unreviewed generated collider rejected",!make().stage(aa,extra,p));
    auto wrong=cc;wrong.parts[0].identityAndFilter.templateFingerprint="other";check("class/template identity exact",!make().stage(aa,wrong,p));
    wrong=cc;wrong.role=Role::Authority;check("wrong actual world role denied",!make().stage(aa,wrong,p));
    wrong=cc;wrong.owner=88;check("wrong assembly owner denied",!make().stage(aa,wrong,p));
    wrong=cc;wrong.immutablePolicyDigest="mutable";check("untrusted policy denied",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[1].collision=Collision::Physics;check("proxy physics collision denied before stage",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[1].nativeSim=true;check("native client payload sim denied",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[1].nativeConstraint=true;check("native joint activation denied",!make().stage(aa,wrong,p));
    wrong=cc;auto rodPart=std::find_if(wrong.parts.begin(),wrong.parts.end(),[](auto& p){return p.identityAndFilter.slot=="pendulum/rod";});rodPart->nativeSim=true;
    check("actual pendulum rod simulation denied on proxy",!make().stage(aa,wrong,p));
    wrong=aa;auto jPart=std::find_if(wrong.parts.begin(),wrong.parts.end(),[](auto& p){return p.identityAndFilter.slot=="pendulum/joint/anchor";});jPart->nativeConstraint=true;
    check("actual pendulum native joint denied on authority",!make().stage(wrong,cc,p));
    wrong=cc;wrong.parts[0].movementWriter=true;check("native movement replication writer denied",!make().stage(aa,wrong,p));
    wrong=aa;wrong.parts[2].registeredBeforeGuard=true;check("late filter configuration denied",!make().stage(wrong,cc,p));
    wrong=aa;wrong.parts[2].legacyCallback=true;check("legacy callbacks during staging denied",!make().stage(wrong,cc,p));
    wrong=aa;wrong.parts[2].nativeIntent=true;check("legacy intent denied",!make().stage(wrong,cc,p));
    wrong=cc;wrong.parts[2].collision=Collision::Query;check("query exposure during stage denied",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[2].identityAndFilter.blocks=Pawn;check("unreviewed Pawn block denied",!make().stage(aa,wrong,p));
    constexpr ChannelMask High=ChannelMask{1}<<63;
    static_assert(sizeof(ChannelMask)==8 && ChannelCount==64);
    auto highA=a,highC=c;highA.parts[1].objectChannel=63;highA.parts[1].blocks=High;
    highC.parts[1].objectChannel=63;highC.parts[1].blocks=High;
    check("explicit independently reviewed channel63 root policy survives 64-bit oracle",
          validSpec(highA)&&validSpec(highC)&&Gate(highA,highC,p,permit,g).stage(observed(highA),observed(highC),p));
    auto outOfRange=highA;outOfRange.parts[1].objectChannel=64;
    auto truncatedIndex=highA;truncatedIndex.parts[1].objectChannel=256;
    check("channel64 and narrowing-to-zero channel256 denied",!validSpec(outOfRange)&&!validSpec(truncatedIndex));
    auto unproved=c;unproved.filterLayout=FilterLayout::Unverified;
    check("unverified filter layout denied",!validSpec(unproved));
    wrong=cc;wrong.filterLayout=FilterLayout::Unverified;
    check("actual unverified filter layout denied",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[1].observedChannels=0xffffffffULL;
    check("legacy lower32 observations cannot stand in for all64",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[1].observedChannels=AllChannels^High;
    check("missing channel63 readback denied even for all-ignore spec",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[1].observedChannels=0;
    check("unobserved all-zero response cannot be admitted",!make().stage(aa,wrong,p));
    wrong=cc;wrong.parts[1].identityAndFilter.blocks=High;
    check("unreviewed channel63 root block rejected",!make().stage(aa,wrong,p));
    wrong=observed(highC);wrong.parts[1].identityAndFilter.blocks=0;
    check("truncated high mask rejected despite complete64 claim",!Gate(highA,highC,p,permit,g).stage(observed(highA),wrong,p));
    auto highOverlap=highA;highOverlap.parts[1].overlaps=High;
    check("conflicting high block/overlap denied",!validSpec(highOverlap));
    auto highInert=a;highInert.parts[2].blocks=High;
    auto highTrigger=a;auto highGrip=a;
    for(auto& row:highTrigger.parts)if(row.kind==Kind::Trigger){row.overlaps|=High;break;}
    for(auto& row:highGrip.parts)if(row.kind==Kind::Grip){row.blocks|=High;break;}
    check("high bits cannot broaden inert trigger or grip policy",!validSpec(highInert)&&!validSpec(highTrigger)&&!validSpec(highGrip));
    wrong=cc;wrong.parts[0].observedChannels=AllChannels;
    check("nonprimitive actor cannot claim fabricated filter readback",!make().stage(aa,wrong,p));
    auto rootNA=a;rootNA.parts[1].filters=FilterApplicability::NonPrimitive;
    check("query root cannot hide behind nonprimitive classification",!validSpec(rootNA));
    auto unknown=a;unknown.parts[2].filters=FilterApplicability::Unverified;
    check("unverified inert filter applicability denied",!validSpec(unknown));
    wrong=cc;
    for(auto& row:wrong.parts)if(row.identityAndFilter.kind==Kind::Inert&&row.identityAndFilter.filters==FilterApplicability::Primitive64){row.observedChannels=0;break;}
    check("inert primitive still needs full observed filter coverage",!make().stage(aa,wrong,p));
    auto cp=p;cp.fromAuthority=false;cp.rodMass=177.8279266357422;cp.rodI=29.6379875;
    check("B001 proxy rod getter cannot seed physical descriptor",!make().stage(aa,cc,cp));
    cp=p;cp.bobCz=0;check("zeroing measured COM denied",!make().stage(aa,cc,cp));
    cp=p;cp.approvedDrag=false;check("unapproved drag denied",!make().stage(aa,cc,cp));
    auto badPermit=permit;badPermit.userApproved=false;
    check("no shared approval means fail closed",!Gate(a,c,p,badPermit,g).stage(aa,cc,p));
    Gate gate=make();Pair f{{9,3,11,77},1,{1,2,3,4,5,6},{7,8,9,10,11,12}};
    check("no queries or publication before staging",!gate.query(Role::Proxy,"payload/root",f.stamp,QueryUse::Inspect)&&gate.publish(Role::Authority,f)==Publish::Denied);
    check("two-role stage with independent fixture manifests accepted",gate.stage(aa,cc,p));
    check("stage does not expose query without canonical pair",!gate.query(Role::Authority,"payload/root",f.stamp,QueryUse::Inspect));
    check("proxy cannot publish even local child authority",gate.publish(Role::Proxy,f)==Publish::Denied);
    check("canonical authority pair commits",gate.publish(Role::Authority,f)==Publish::Accepted);
    check("identical pair duplicate no effect",gate.publish(Role::Authority,f)==Publish::Duplicate);
    auto conflict=f;conflict.bob[0]+=1;check("conflicting duplicate denied",gate.publish(Role::Authority,conflict)==Publish::Denied);
    auto future=f;future.sequence=2;future.stamp.frame++;future.rod[0]=std::numeric_limits<double>::quiet_NaN();check("nonfinite pair denied",gate.publish(Role::Authority,future)==Publish::Denied);
    const std::string grip="payload/parkour/back/grip";
    check("exact tick client query only",gate.query(Role::Proxy,grip,f.stamp,QueryUse::LocalPredict)&&!gate.query(Role::Proxy,grip,f.stamp,QueryUse::AuthorityCandidate));
    Stamp stale=f.stamp;stale.frame--;check("stale render frame cannot answer gameplay query",!gate.query(Role::Proxy,grip,stale,QueryUse::Inspect));
    stale=f.stamp;stale.owner++;check("wrong owner rejected",!gate.query(Role::Authority,grip,stale,QueryUse::AuthorityCandidate));
    check("inert generated mesh cannot be a support",!gate.query(Role::Proxy,"payload/parkour/back/generated/0",f.stamp,QueryUse::Inspect));
    Stamp loss{9,4,12,77};check("proxy cannot retire",!gate.retire(Role::Proxy,loss));
    check("authority retirement invalidates both roles",gate.retire(Role::Authority,loss)&&!gate.query(Role::Authority,grip,f.stamp,QueryUse::Inspect)&&!gate.query(Role::Proxy,grip,f.stamp,QueryUse::Inspect));
    check("late pair and restage cannot resurrect",gate.publish(Role::Authority,f)==Publish::Denied&&!gate.stage(aa,cc,p));
}
}
int main(){std::cout<<std::setprecision(9);fit();roles();std::cout<<"ROLE_TRACE_RESULT "<<total-failed<<"/"<<total<<" PASS\n";return failed?1:0;}
