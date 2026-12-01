// Isolated review experiment; never installed in UE or on the shared wire.
#include <box2d/box2d.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <vector>
namespace {
constexpr double Pi=3.1415926535897932384626433832795;
constexpr float Dt=1.f/60.f;
constexpr int Substeps=4;
struct Raw {
    double mass,cxCm,cyCm,czCm,iyKgCm2,linearGetter,angularGetter;
    double halfXcm,halfZcm;
};
constexpr Raw Rod{3.000000238418579,0,0,0,22516.001953125,.009999999776482582,.15000000596046448,4,150};
constexpr Raw Bob{60,-1.8818409507840102e-13,.0031295387633214415,.0020863157955646945,400434.3125,.009999999776482582,500,100.099998,100.125};
// This is the REVIEW v2 body payload, NOT a new production packet.
// Inertia is about the candidate planar COM; basis/shape and native getter
// semantics need independent proof. Damping values are explicit hypotheses.
struct Physical {
    float mass, cx, cz, inertia, linear, angular;
};
struct Coeff { double linear,angular; };
bool finite(double v){return std::isfinite(v);}
bool near(double a,double b,double e){return finite(a)&&finite(b)&&std::abs(a-b)<=e;}
std::optional<Physical> project(Raw a,Coeff c) {
    for(double v:{a.mass,a.cxCm,a.cyCm,a.czCm,a.iyKgCm2,a.linearGetter,a.angularGetter,a.halfXcm,a.halfZcm,c.linear,c.angular})
        if(!finite(v))return {};
    // Experiment bounds, not product acceptance or an authorization to clamp.
    if(a.mass<=0||a.mass>500||a.iyKgCm2<=0||a.iyKgCm2>1.e8||
       a.halfXcm<1||a.halfZcm<1||a.halfXcm>200||a.halfZcm>200||
       std::abs(a.cxCm)>=a.halfXcm||std::abs(a.czCm)>=a.halfZcm||
       std::abs(a.cyCm)>.01||a.linearGetter<0||a.angularGetter<0||
       c.linear<0||c.angular<0||c.linear>1000||c.angular>1000)return {};
    Physical p{float(a.mass),float(a.cxCm*.01),float(a.czCm*.01),
               float(a.iyKgCm2*.0001),float(c.linear),float(c.angular)};
    if(!(p.mass>0&&p.inertia>0))return {};
    return p;
}
bool actualMatches(b2BodyId b,const Physical& p) {
    if(!b2Body_IsValid(b)||b2Body_GetType(b)!=b2_dynamicBody)return false;
    auto m=b2Body_GetMassData(b);
    return near(m.mass,p.mass,1.e-5)&&near(m.center.x,p.cx,1.e-8)&&
        near(m.center.y,p.cz,1.e-8)&&near(m.rotationalInertia,p.inertia,1.e-5)&&
        near(b2Body_GetLinearDamping(b),p.linear,1.e-6)&&
        near(b2Body_GetAngularDamping(b),p.angular,1.e-6);
}
// Explicit production admission is false: no approved descriptor/shape/drag/role receipt.
struct AdmissionEvidence { bool approvedVersion=false, verifiedMassFrame=false, exactShape=false,
                            calibratedLaw=false, twoRoleClosure=false, trustedOwner=false; };
bool eligible(AdmissionEvidence e) {
    return e.approvedVersion&&e.verifiedMassFrame&&e.exactShape&&e.calibratedLaw&&e.twoRoleClosure&&e.trustedOwner;
}
struct World {
    b2WorldId id;
    explicit World(float gravity) {
        auto d=b2DefaultWorldDef();d.gravity={0,gravity};d.workerCount=1;id=b2CreateWorld(&d);
    }
    ~World(){b2DestroyWorld(id);}
    World(const World&)=delete;
};
b2BodyId makeStatic(World& w,float x,float z) {
    auto d=b2DefaultBodyDef();d.position={x,z};return b2CreateBody(w.id,&d);
}
struct Start {double xCm,zCm,pitchDeg,vxCm,vzCm,omegaY;};
constexpr Start RodStart{6.123526167153363,348.91071814985276,2.2667458477658715,
                         45.23213195800781,16.134395599365234,-.31191393733024597};
constexpr Start BobStart{12.339680956425648,99.02324834231449,.0839101462821691,
                         93.5225830078125,10.412519454956055,-.020452400669455528};
b2BodyId makeBody(World& w,const Raw& raw,const Physical& p,Start s,bool noContacts=true) {
    auto d=b2DefaultBodyDef();d.type=b2_dynamicBody;d.position={float(.01*s.xCm),float(.01*s.zCm)};
    // The pinned b2MakeRot uses deterministic approximate sin/cos and biases
    // small input angles. Here generate a candidate canonical unit vector once
    // from the native sample, not independently on network peers.
    const double radians=s.pitchDeg*Pi/180;
    d.rotation=b2MakeRotFromUnitVector({float(std::cos(radians)),float(std::sin(radians))});
    d.enableSleep=false;
    d.enableContactRecycling=false;
    d.linearDamping=p.linear;d.angularDamping=p.angular;
    auto b=b2CreateBody(w.id,&d);
    auto sd=b2DefaultShapeDef();
    float hx=float(raw.halfXcm*.01),hz=float(raw.halfZcm*.01);
    sd.density=p.mass/(4*hx*hz);
    if(noContacts)sd.filter.maskBits=0;
    auto sh=b2MakeBox(hx,hz);
    b2CreatePolygonShape(b,&sd,&sh);
    // Set custom data AFTER all shapes, before joints or first solver step.
    // The pinned implementation updates COM velocity when center changes.
    b2MassData md{};md.mass=p.mass;md.center={p.cx,p.cz};md.rotationalInertia=p.inertia;
    b2Body_SetMassData(b,md);
    // Install explicit candidate COM velocity only AFTER mass data. UE getter
    // assumed COM velocity in this experiment, still a production prerequisite.
    b2Body_SetAngularVelocity(b,float(-s.omegaY));
    b2Body_SetLinearVelocity(b,{float(.01*s.vxCm),float(.01*s.vzCm)});
    return b;
}
b2JointId hinge(World& w,b2BodyId a,b2BodyId b,b2Vec2 la,b2Vec2 lb) {
    auto d=b2DefaultRevoluteJointDef();d.base.bodyIdA=a;d.base.bodyIdB=b;
    d.base.localFrameA.p=la;d.base.localFrameB.p=lb;d.base.collideConnected=false;
    return b2CreateRevoluteJoint(w.id,&d);
}
double pointGap(b2JointId j) {
    auto a=b2Body_GetWorldPoint(b2Joint_GetBodyA(j),b2Joint_GetLocalFrameA(j).p);
    auto b=b2Body_GetWorldPoint(b2Joint_GetBodyB(j),b2Joint_GetLocalFrameB(j).p);
    return 100*std::hypot(double(a.x-b.x),double(a.y-b.y));
}
double angleDeg(b2BodyId b) {
    auto q=b2Body_GetRotation(b);return std::atan2(double(q.s),double(q.c))*180/Pi;
}
int total=0,failed=0;
void check(const char* label,bool pass) {
    ++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";
}
struct Peak {double t=0,a=0;};
struct Trace {
    Peak rp,rn,bp,bn;
    double jointCm=0,rxMin=0,rxMax=0,bxMin=0,bxMax=0;
    bool valid=false;
};
constexpr double ReferenceStart=.12616509199142456;
constexpr double Duration=3.506225999444723-ReferenceStart;
constexpr std::array<Peak,4> Target{{
    {.8562075980007648-ReferenceStart,7.055739835701519},
    {2.372884400188923-ReferenceStart,-6.166642327534987},
    {1.4895449988543987-ReferenceStart,1.9923609323689269},
    {3.1228899993002415-ReferenceStart,-.65862969197849}
}};
Trace trajectory(double linear,double rodAngular,double bobAngular) {
    auto r=project(Rod,{linear,rodAngular}),p=project(Bob,{linear,bobAngular});
    if(!r||!p)return {};
    World w(-9.81f);
    auto anchor=makeStatic(w,0,5),rod=makeBody(w,Rod,*r,RodStart),bob=makeBody(w,Bob,*p,BobStart);
    if(!actualMatches(rod,*r)||!actualMatches(bob,*p))return {};
    auto ja=hinge(w,anchor,rod,{0,0},{0,1.5f});
    auto jb=hinge(w,rod,bob,{0,-1.5f},{0,1});
    if(!b2Joint_IsValid(ja)||!b2Joint_IsValid(jb))return {};
    Trace t{};
    std::vector<Peak> rr,bb;
    auto add=[&](double time){
        auto rp=b2Body_GetPosition(rod),bp=b2Body_GetPosition(bob);
        double ra=angleDeg(rod),ba=angleDeg(bob),gap=std::max(pointGap(ja),pointGap(jb));
        if(!finite(ra)||!finite(ba)||!finite(gap)||!finite(rp.x)||!finite(bp.x))return false;
        rr.push_back({time,ra});bb.push_back({time,ba});t.jointCm=std::max(t.jointCm,gap);
        double rx=100*rp.x,bx=100*bp.x;
        if(rr.size()==1){t.rxMin=t.rxMax=rx;t.bxMin=t.bxMax=bx;}
        else{t.rxMin=std::min(t.rxMin,rx);t.rxMax=std::max(t.rxMax,rx);t.bxMin=std::min(t.bxMin,bx);t.bxMax=std::max(t.bxMax,bx);}
        return true;
    };
    if(!add(0))return {};
    for(int i=1;i<=int(std::floor(Duration/Dt));++i){b2World_Step(w.id,Dt,Substeps);if(!add(i*double(Dt)))return {};}
    // Dominant positive peak and subsequent dominant negative peak, both
    // interior turning points. Missing peaks are not invented.
    auto peaks=[](const std::vector<Peak>& v,Peak& pos,Peak& neg){
        bool p=false,n=false;size_t pi=0;
        for(size_t i=1;i+1<v.size();++i)
            if(v[i].a>0&&v[i].a>=v[i-1].a&&v[i].a>v[i+1].a&&(!p||v[i].a>pos.a)){
                p=true;pos=v[i];pi=i;
            }
        if(!p)return false;
        for(size_t i=pi+1;i+1<v.size();++i)
            if(v[i].a<0&&v[i].a<=v[i-1].a&&v[i].a<v[i+1].a&&(!n||v[i].a<neg.a)){
                n=true;neg=v[i];
            }
        return n;
    };
    t.valid=peaks(rr,t.rp,t.rn)&&peaks(bb,t.bp,t.bn);
    return t;
}
double score(const Trace& t){
    if(!t.valid)return std::numeric_limits<double>::infinity();
    const std::array<Peak,4> q{t.rp,t.rn,t.bp,t.bn};
    double err=0;
    for(size_t i=0;i<q.size();++i){
        double amplitude=(q[i].a-Target[i].a)/std::abs(Target[i].a);
        double time=(q[i].t-Target[i].t)/Duration;
        err+=amplitude*amplitude+time*time;
    }
    return std::sqrt(err/8);
}
struct Trial {double l,r,b,s;Trace t;};
void printTrial(const char* label,const Trial& a){
    std::cout<<label<<" linear="<<a.l<<" rod="<<a.r<<" bob="<<a.b<<" valid="<<a.t.valid<<" score="<<a.s
       <<" rod_peaks="<<a.t.rp.t<<","<<a.t.rp.a<<";"<<a.t.rn.t<<","<<a.t.rn.a
       <<" bob_peaks="<<a.t.bp.t<<","<<a.t.bp.a<<";"<<a.t.bn.t<<","<<a.t.bn.a
       <<" max_joint_gap_cm="<<a.t.jointCm<<" rod_x="<<a.t.rxMin<<","<<a.t.rxMax<<" bob_x="<<a.t.bxMin<<","<<a.t.bxMax<<"\n";
}
}
int main(){
    std::cout<<std::setprecision(10);
    auto rod=project(Rod,{.01,.15}),bob=project(Bob,{.01,500});
    if(!rod||!bob)return 2;
    check("measured kg and cm^2 to kg m^2 conversion",near(rod->inertia,2.2516001953125,1.e-6)&&near(bob->inertia,40.04343125,1.e-5));
    check("nonzero projected COM preserved; no implicit snapping",bob->cz!=0&&near(bob->cz,.0000208631579556,1.e-10)&&near(bob->cx,-1.88184095e-15,1.e-18));
    check("raw damping is retained separately from hypothesis",Bob.angularGetter==500&&project(Bob,{0,10})->angular==10);
    auto bad=Bob;bad.iyKgCm2=0;check("zero inertia rejected",!project(bad,{0,0}));
    bad=Bob;bad.mass=-1;check("negative mass rejected",!project(bad,{0,0}));
    bad=Bob;bad.cyCm=.1;check("out-of-scope lateral COM rejected, not clamped",!project(bad,{0,0}));
    bad=Bob;bad.czCm=1000;check("out-of-shape COM rejected",!project(bad,{0,0}));
    bad=Bob;bad.cxCm=std::numeric_limits<double>::quiet_NaN();check("nonfinite reference rejected",!project(bad,{0,0}));
    check("nonfinite and negative coefficients rejected",!project(Bob,{0,-1})&&!project(Bob,{std::numeric_limits<double>::infinity(),0}));
    check("literal native getters do not authorize mapping",!eligible({}));
    check("all but calibration remains denied",!eligible({true,true,true,false,true,true}));
    check("all but client closure remains denied",!eligible({true,true,true,true,false,true}));
    {
        World w(0);
        auto b=makeBody(w,Bob,*bob,BobStart);
        check("actual Box2D mass/COM/inertia/drag readback",actualMatches(b,*bob));
        auto q=b2Body_GetRotation(b);auto v=b2Body_GetLinearVelocity(b);auto center=b2Body_GetWorldCenter(b);auto origin=b2Body_GetPosition(b);
        const auto oldRot=b2MakeRot(float(BobStart.pitchDeg*Pi/180));
        const double oldAngle=std::atan2(double(oldRot.s),double(oldRot.c))*180/Pi;
        std::cout<<"ANGLE_SEED native_deg="<<BobStart.pitchDeg<<" b2MakeRot_deg="<<oldAngle<<" canonical_unit_deg="<<angleDeg(b)<<" omega="<<b2Body_GetAngularVelocity(b)<<"\n";
        check("pinned angle approximation differs; original tight test detects gap",!near(oldAngle,BobStart.pitchDeg,1.e-5));
        check("canonical unit vector preserves pitch and negative UE Y mapping",near(angleDeg(b),BobStart.pitchDeg,1.e-5)&&near(b2Body_GetAngularVelocity(b),-BobStart.omegaY,1.e-7));
        check("seed position stays component origin; COM velocity explicit",near(origin.x,BobStart.xCm*.01,1.e-6)&&near(origin.y,BobStart.zCm*.01,1.e-6)&&near(v.x,BobStart.vxCm*.01,1.e-6)&&near(v.y,BobStart.vzCm*.01,1.e-6));
        check("COM is transformed from local physical metres",near(center.x,origin.x+q.c*bob->cx-q.s*bob->cz,1.e-6)&&near(center.y,origin.y+q.s*bob->cx+q.c*bob->cz,1.e-6));
        auto wp=b2Body_GetWorldPoint(b,{.5f,-.2f});
        auto pv=b2Body_GetWorldPointVelocity(b,wp);
        const double omega=b2Body_GetAngularVelocity(b);
        check("point velocity uses COM lever exactly once",near(pv.x,v.x-omega*(wp.y-center.y),1.e-6)&&near(pv.y,v.y+omega*(wp.x-center.x),1.e-6));
        b2Body_ApplyAngularImpulse(b,4.f,true);
        check("actual torque impulse follows measured I",near(b2Body_GetAngularVelocity(b),omega+4/bob->inertia,1.e-6));
        auto w0=b2Body_GetAngularVelocity(b);
        auto c0=b2Body_GetWorldCenter(b);
        b2Body_ApplyLinearImpulse(b,{6,0},c0,true);
        check("center impulse preserves angular velocity and respects mass",near(b2Body_GetAngularVelocity(b),w0,1.e-7)&&near(b2Body_GetLinearVelocity(b).x,v.x+.1,1.e-6));
        auto v0=b2Body_GetLinearVelocity(b);auto wc=b2Body_GetWorldCenter(b);auto spin0=b2Body_GetAngularVelocity(b);
        auto off=b2Body_GetWorldPoint(b,{.5f,-.2f});
        b2Body_ApplyLinearImpulse(b,{0,6},off,true);
        check("off-center impulse uses actual COM lever and inertia",near(b2Body_GetAngularVelocity(b),spin0+6*(off.x-wc.x)/bob->inertia,1.e-6)&&near(b2Body_GetLinearVelocity(b).y,v0.y+.1,1.e-6));
        auto md=b2Body_GetMassData(b);md.rotationalInertia*=1.1f;b2Body_SetMassData(b,md);
        check("custom inertia mismatch denied by readback",!actualMatches(b,*bob));
        md.rotationalInertia=bob->inertia;md.center={0,0};b2Body_SetMassData(b,md);
        check("silent COM zeroing denied by readback",!actualMatches(b,*bob));
    }
    for(float c:{0.f,.15f,10.f,500.f}){
        World w(0);auto p=project(Bob,{0,c});auto b=makeBody(w,Bob,*p,{0,0,0,0,0,-1});
        b2World_Step(w.id,Dt,Substeps);
        const double expected=std::pow(1.0/(1+c*double(Dt)/Substeps),Substeps);
        const double observed=b2Body_GetAngularVelocity(b);
        check("pinned free-body discrete angular drag",near(observed,expected,3.e-6));
        std::cout<<"FREE_DRAG c="<<c<<" actual="<<observed<<" predicted="<<expected<<"\n";
    }
    for(float c:{0.f,.01f,10.f}){
        World w(0);auto p=project(Bob,{c,0});auto b=makeBody(w,Bob,*p,{0,0,0,100,0,0});
        b2World_Step(w.id,Dt,Substeps);
        const double expected=std::pow(1.0/(1+c*double(Dt)/Substeps),Substeps);
        const double observed=b2Body_GetLinearVelocity(b).x;
        check("pinned free-body discrete linear drag",near(observed,expected,3.e-6));
        std::cout<<"FREE_LINEAR_DRAG c="<<c<<" actual="<<observed<<" predicted="<<expected<<"\n";
    }
    {
        World w(-9.81f);
        auto a=makeStatic(w,0,5),r=makeBody(w,Rod,*rod,{0,350,0,0,0,0}),b=makeBody(w,Bob,*bob,{0,100,0,0,0,0});
        auto ja=hinge(w,a,r,{0,0},{0,1.5f}),jb=hinge(w,r,b,{0,-1.5f},{0,1});
        check("exact two measured local frames create both real joints",b2Joint_IsValid(ja)&&b2Joint_IsValid(jb)&&pointGap(ja)<.001&&pointGap(jb)<.001);
        check("local frames are origin-relative, not COM-relative",near(b2Joint_GetLocalFrameB(jb).p.y,1,1.e-7)&&b2Body_GetLocalCenter(b).y!=0);
        const double mass=b2Body_GetMass(r)+b2Body_GetMass(b);
        check("dynamic assembly mass 63 kg, anchor static",near(mass,63,1.e-5)&&b2Body_GetType(a)==b2_staticBody);
    }
    std::cout<<"REFERENCE_COUPLED_PEAK_RATIOS rod="<<std::abs(Target[1].a/Target[0].a)<<" bob="<<std::abs(Target[3].a/Target[2].a)<<"\n";
    std::vector<Trial> fits;int attempted=0;
    for(double l:{0.,.01,.1})for(double r:{0.,.15,.5,1.,2.})for(double b:{0.,.15,.5,1.,2.,5.,10.,20.,50.,100.,200.,500.}){
        ++attempted;auto t=trajectory(l,r,b);auto s=score(t);if(finite(s))fits.push_back({l,r,b,s,t});
    }
    std::sort(fits.begin(),fits.end(),[](auto& a,auto& b){return a.s<b.s;});
    check("bounded 180 candidate experiments complete",attempted==180);
    check("at least one finite trace has both dominant signed peaks",!fits.empty());
    std::cout<<"GRID attempted="<<attempted<<" scored="<<fits.size()<<" missing_peaks="<<attempted-fits.size()<<"\n";
    for(size_t i=0;i<std::min<size_t>(5,fits.size());++i)printTrial("EXPLORATORY_RANK",fits[i]);
    auto literal=trajectory(.01,.15,500);printTrial("LITERAL_GETTERS_HYPOTHESIS",{.01,.15,500,score(literal),literal});
    // Nonidentifiability: this summary-only score cannot certify the damping law.
    // No threshold from this grid is a gameplay acceptance gate.
    std::cout<<"CALIBRATION_APPROVAL BLOCKED_RAW_TRACE_MASS_FRAME_SHAPE_ROLE\n";
    std::cout<<"MEASURED_MAPPING_RESULT "<<total-failed<<"/"<<total<<" PASS\n";
    return failed?1:0;
}
