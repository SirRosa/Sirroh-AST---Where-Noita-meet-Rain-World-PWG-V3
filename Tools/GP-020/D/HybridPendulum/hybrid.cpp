#include "HybridPendulum.h"
#include <iostream>
using namespace d32;
using namespace d32::hybrid;
static int total=0,fail=0;
static void check(const char* name,bool ok){++total;fail+=!ok;std::cout<<(ok?"PASS ":"FAIL ")<<name<<"\n";}
static Key k(uint64_t i){return {9,i};}
static Descriptor desc(){Descriptor d;d.epoch=9;d.first=10;d.group=1;d.generation=1;d.feature=42;d.geometryRevision=2;d.anchor={0,450};return d;}
static bool close(float a,float b,float tol){return std::isfinite(a)&&std::abs(a-b)<=tol;}
static double energy(const World& w,const Descriptor& d){
    double e=0;for(int i=1;i<=2;++i){
        auto b=w.nativeBody(k(d.first+i));auto p=w.pose(k(d.first+i));
        double m=b2Body_GetMass(b),I=b2Body_GetRotationalInertia(b);
        double z0=d.anchor.z-(i==1?d.rodHalf.z:2*d.rodHalf.z+d.payloadHalf.z);
        e+=.5*m*(double(p.v.x)*p.v.x+double(p.v.z)*p.v.z)/10000+.5*I*p.omega*p.omega+m*9.81*(p.p.z-z0)/100;
    }return e;
}
static float closure(const World& w){return std::max(w.jointErrorCm(k(13)),w.jointErrorCm(k(14)));}
static void massAndSwing(){
    auto d=desc();d.angle=.30f;World w(9);
    if(!stage(w,d,9)){check("stage swing",false);return;}
    auto l=*describe(d);bool mass=true,flags=true;
    for(int i=1;i<=2;++i){
        auto& b=l.bodies[i];auto id=w.nativeBody(b.key);
        mass &= close(b2Body_GetMass(id),b.mass,.001f)&&close(b2Body_GetRotationalInertia(id),inertiaSI(b.half,b.mass),.001f);
        auto com=b2Body_GetLocalCenter(id);mass &= close(com.x,0,.0001f)&&close(com.y,0,.0001f);
        b2ShapeId shape{};flags &= b2Body_GetShapes(id,&shape,1)==1&&b2Shape_GetFilter(shape).maskBits!=0;
        flags &= !b2Joint_GetCollideConnected(w.nativeJoint(l.joints[i-1].key));
    }
    check("actual mass inertia COM",mass);check("connected collisions off; both masses contact-enabled",flags);
    std::cout<<"initial_closure_cm="<<closure(w)<<" solver_angle="<<w.pose(k(11)).angle<<" requested_angle="<<d.angle<<"\n";
    check("closed authored initial hinge points",closure(w)<.01f);
    double e0=energy(w,d),maxE=e0,minE=e0;float err=0,minX=w.pose(k(12)).p.x;
    bool ok=true;for(int f=1;f<=360;++f){if(!w.step(f,{})){ok=false;break;}double e=energy(w,d);ok &= std::isfinite(e);maxE=std::max(maxE,e);minE=std::min(minE,e);err=std::max(err,closure(w));minX=std::min(minX,w.pose(k(12)).p.x);}
    std::cout<<"swing E0="<<e0<<" Emin="<<minE<<" Emax="<<maxE<<" closure_cm="<<err<<" min_x="<<minX<<"\n";
    check("gravity restores positive initial angle past vertical",ok&&minX<-10);
    check("bounded swing closure",ok&&err<=5);
    // Physical point velocity must include angular contribution exactly once.
    auto pose=w.pose(k(12));auto local=XZ{60,30};auto at=point(pose,local);auto v=w.pointVelocity(k(12),at);
    XZ expected{pose.v.x-pose.omega*(at.z-pose.p.z),pose.v.z+pose.omega*(at.x-pose.p.x)};
    check("support point velocity includes omega cross r once",ok&&close(v.x,expected.x,.01f)&&close(v.z,expected.z,.01f));
    // Initial engineering sanity envelope, not a product SLA or measured damping.
    check("no energy explosion in isolated swing",ok&&e0>0&&maxE<=e0*1.25+1&&minE>=-2);
}
static void staticLoad(){
    World w(9);auto d=desc();if(!stage(w,d,9)){check("stage load",false);return;}
    bool ok=true;for(int f=1;f<=120;++f)ok &= w.step(f,{});
    auto a=b2Joint_GetConstraintForce(w.nativeJoint(k(13))),b=b2Joint_GetConstraintForce(w.nativeJoint(k(14)));
    std::cout<<"static reaction top_N="<<std::hypot(a.x,a.y)<<" lower_N="<<std::hypot(b.x,b.y)<<"\n";
    check("independent weight oracle upper and lower hinge",ok&&close(std::hypot(a.x,a.y),63*9.81f,63*9.81f*.1f)&&close(std::hypot(b.x,b.y),60*9.81f,60*9.81f*.1f));
    check("vertical equilibrium",ok&&closure(w)<1&&std::abs(w.pose(k(12)).p.x)<.1f);
}
static void collision(bool rod,float mass){
    World w(9);auto d=desc();d.payloadMass=mass;
    float z=rod?300:120;Key striker=k(2);Key target=k(rod?11:12);
    if(!w.circle(striker,{-160,z},15,10,0)||!w.initialMotion(striker,{650,0})||!stage(w,d,9)){
        check("stage impact",false);return;
    }
    float impulse=0,err=0,dx=0,minVel=650;bool ok=true;int contacts=0;
    for(int f=1;f<=90;++f){std::vector<PairSample> ps{{striker,target,{},{}}};if(!w.step(f,{},nullptr,&ps)){ok=false;break;}
        impulse+=ps[0].contact.impulse;contacts+=ps[0].contact.points;err=std::max(err,closure(w));
        dx=std::max(dx,std::abs(w.pose(target).p.x));minVel=std::min(minVel,w.pose(striker).v.x);
    }
    std::cout<<"impact rod="<<rod<<" mass="<<mass<<" impulse="<<impulse<<" contacts="<<contacts<<" dx="<<dx<<" striker_min_v="<<minVel<<" closure="<<err<<"\n";
    check("physical reciprocal impact",ok&&contacts>0&&impulse>0&&dx>.1f&&minVel<640);
    check("impact closure bounded",ok&&err<=5);
}
static void players(bool wedge){
    World w(9);auto d=desc();bool ok=w.segment(k(1),{-5000,0},{5000,0});
    ok &= w.capsule(k(2),{-180,81},30,80,80)&&w.setPawn(k(2));
    ok &= w.capsule(k(3),{wedge?-285.f:180.f,81},30,80,80)&&w.setPawn(k(3));
    if(wedge)ok &= w.box(k(4),{135,100},{10,100},0,true,.4f);
    ok &= stage(w,d,9)&&w.capture();
    if(!ok){check("stage two pawns",false);return;}
    auto commands=[&](int f){return std::vector<Command>{{Command::Drive,k(2),f<=100?350.f:0.f},{Command::Drive,k(3),f<=100?(wedge?350.f:-350.f):0.f}};};
    float p1=0,p2=0,wall=0,err=0,sep=0;std::vector<uint64_t> hashes;
    for(int f=1;f<=150;++f){
        std::vector<PairSample> probes{{k(2),k(12),{},{}},{k(3),k(12),{},{}}};
        if(wedge)probes.push_back({k(4),k(12),{},{}});
        if(!w.step(f,commands(f),nullptr,&probes)||!w.capture()){ok=false;break;}
        p1+=probes[0].contact.impulse;p2+=probes[1].contact.impulse;
        if(wedge)wall+=probes[2].contact.impulse;
        for(auto& p:probes)sep=std::min(sep,p.contact.minSepCm);
        err=std::max(err,closure(w));hashes.push_back(w.stateHash());
    }
    std::cout<<"players wedge="<<wedge<<" p1="<<p1<<" p2="<<p2<<" wall="<<wall<<" sep_cm="<<sep<<" closure="<<err<<"\n";
    check("two real portable pawn bodies, bounded shared contact",ok&&p1>0&&(wedge?wall>0:p2>0)&&err<=5&&sep>=-10);
    bool replay=ok&&w.restore(130)&&w.stateHash()==hashes[129];
    for(int f=131;replay&&f<=150;++f)replay=w.step(f,commands(f))&&w.capture()&&w.stateHash()==hashes[f-1];
    check("20 exact same-domain replay hashes",replay);
}
static void validation(){
    auto d=desc();auto l=describe(d);check("valid descriptor",bool(l));
    auto neg=[&](const char* n,auto change){auto x=d;change(x);World w(9);check(n,!describe(x)&&!stage(w,x,9)&&w.highWater()==0);};
    neg("reject wrong version",[](auto& x){x.version=2;});
    neg("reject missing generation",[](auto& x){x.generation=0;});
    neg("reject missing anchor feature",[](auto& x){x.feature=0;});
    neg("reject overflowing ID",[](auto& x){x.first=UINT64_MAX-3;});
    neg("reject zero mass",[](auto& x){x.rodMass=0;});
    neg("reject NaN",[](auto& x){x.angle=std::numeric_limits<float>::quiet_NaN();});
    neg("reject unsupported damping",[](auto& x){x.angularDamping=.2f;});
    neg("reject unsupported motor",[](auto& x){x.motor=true;});
    neg("reject unsupported limit",[](auto& x){x.limit=true;});
    neg("reject unsupported spring",[](auto& x){x.spring=true;});
    topology::Seed s;s.epoch=9;s.nativeOrigin=100;s.revision=1;s.geometryRevision=2;s.originId=1;s.high=2;s.ownPlayer=1;
    s.segments={{k(1),{-5000,0},{5000,0}}};
    s.bodies={{k(2),topology::Shape::Capsule,{30,80},80,0,true,false,{{-800,81},{},0,0}}};
    s.members={{1,1,k(2),0,{k(2),0,0,false},0}};
    check("full-contact seed v1 refused without mutation",!appendV1(s,d)&&s.high==2&&s.bodies.size()==1);
    auto stale=d;stale.rodContact=false;stale.geometryRevision++;check("stale geometry refused",!appendV1(s,stale)&&s.high==2);
    d.rodContact=false;bool compatible=appendV1(s,d);
    check("explicit noncontact compatibility fixture only",compatible&&topology::valid(s)&&s.bodies[2].noContacts);
    auto frozen=topology::FrozenDomain::fromAuthority(s);
    check("existing frozen solver accepts compatible fixture",frozen&&frozen->step(1,{{k(2),0,0,false}}));
}
int main(){validation();massAndSwing();staticLoad();collision(false,60);collision(true,60);collision(false,3);collision(false,300);players(false);players(true);
    std::cout<<"HYBRID_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;}
