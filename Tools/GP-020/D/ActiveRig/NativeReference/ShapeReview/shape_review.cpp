// Actual B010 shape bytes, actual Box2D through existing World/Session/Coordinator.
// Synthetic mass/COM/fixture collision policy, not production/native calibration.
#include "RigBoundary32.h"
#include <iostream>
using namespace d32;using namespace d32::p3;
struct Sample{const char* bone;ProjectedGeometry geom;XZ bind;};
#include "measured_shapes.inc"
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static bool close(double a,double b,double e=1e-5){return std::abs(a-b)<=e;}
static bool close2(b2Vec2 a,b2Vec2 b,double e=1e-5){return close(a.x,b.x,e)&&close(a.y,b.y,e);}
static void massMath(){
    MassProjectionInput m;m.massKg=5;m.bodyOriginWorldCm={100,50,200};m.comWorldCm={110,52,220};
    m.plane={Vec3{1,0,0},Vec3{0,0,1},Vec3{0,-1,0}};
    m.principalAxesWorld={Vec3{1,0,0},Vec3{0,1,0},Vec3{0,0,1}};
    m.principalInertiaKgCm2={100,200,300};m.solverAngleRad=1.5707963267948966;
    auto x=projectEffectiveMass(m);check("mass projection uses center-relative local frame and SI inertia",x&&close(x->massKg,5)&&close(x->localComCm.x,20)&&close(x->localComCm.z,-10)&&close(x->inertiaKgM2,.02));
    const double s=std::sqrt(.5);m.principalAxesWorld={Vec3{s,s,0},Vec3{-s,s,0},Vec3{0,0,1}};
    x=projectEffectiveMass(m);check("oblique principal axes projected without parallel-axis double count",x&&close(x->inertiaKgM2,.015));
    m.principalAxesWorld[2]={0,0,-1};check("reflected principal basis denied",!projectEffectiveMass(m));
    m.principalAxesWorld={Vec3{1,0,0},Vec3{0,1,0},Vec3{0,0,1}};
    m.principalInertiaKgCm2[0]=0;check("missing effective inertia denied",!projectEffectiveMass(m));
}
static bool sameNative(b2BodyId id,const ProjectedShape& p){
    b2ShapeId sh=b2_nullShapeId;if(b2Body_GetShapes(id,&sh,1)!=1||!b2Shape_IsValid(sh))return false;
    if(p.kind==ProjectedKind::Circle){if(b2Shape_GetType(sh)!=b2_circleShape)return false;const auto s=b2Shape_GetCircle(sh);return close2(s.center,p.circle.center)&&s.radius==p.circle.radius;}
    if(p.kind==ProjectedKind::Capsule){if(b2Shape_GetType(sh)!=b2_capsuleShape)return false;const auto s=b2Shape_GetCapsule(sh);return close2(s.center1,p.capsule.center1)&&close2(s.center2,p.capsule.center2)&&s.radius==p.capsule.radius;}
    if(b2Shape_GetType(sh)!=b2_polygonShape)return false;
    const auto s=b2Shape_GetPolygon(sh);if(s.count!=p.polygon.count||s.radius!=p.polygon.radius)return false;
    for(int i=0;i<s.count;++i)if(!close2(s.vertices[i],p.polygon.vertices[i]))return false;return true;
}
static void actualShapes(){
    // Individual projected parts separated except ONE existing measured
    // calf/foot hinge. Do not silently allow all self-collision pairs.
    // The .35 friction and masses/offsets below are explicit fixture values.
    World w(9,4,32*1024*1024,121);
    if(!w.box(k(1),{0,-20},{4500,20},0)||!w.capsule(k(2),{-3000,80.3f},30,80,80)||
       !w.capsule(k(3),{-2700,80.3f},30,80,80)||!w.setPawn(k(2))||!w.setPawn(k(3))){check("fixture setup",false);return;}
    std::vector<ProjectedShape> shapes;std::vector<ProjectedMass> masses;
    size_t strict=0,converted=0,created=0;double worstLoss=0,worstExpansion=0;
    const auto baseHash=w.stateHash(),baseHigh=w.highWater(),baseRev=w.rev();
    check("invalid geometry budget and missing mass denied before mutation",
          !RigBoundary::reviewColdProjected(w,k(4),samples[0].geom,-1,{5,{1,-1},.05},{{0,150},{0,0},0,0},nullptr)&&
          !RigBoundary::reviewColdProjected(w,k(4),samples[0].geom,1,{0,{0,0},.05},{{0,150},{0,0},0,0},nullptr)&&
          w.stateHash()==baseHash&&w.highWater()==baseHigh&&w.rev()==baseRev);
    bool nativeRead=true,com=true,velocity=true,bindings=true;
    for(size_t i=0;i<samples.size();++i){
        auto& s=samples[i];const auto exact=prepareProjected(s.geom,0.);
        const auto bounded=prepareProjected(s.geom,1.); // explicitly provisional <=1 cm
        strict+=bool(exact);if(!bounded){std::cout<<"SHAPE_BLOCKED "<<s.bone<<"\n";break;}
        converted+=!exact;worstLoss=std::max(worstLoss,bounded->inwardLossCm);worstExpansion=std::max(worstExpansion,bounded->conservativeExpansionCm);
        std::cout<<"SHAPE "<<s.bone<<" strict="<<bool(exact)<<" vertices="<<bounded->inputVertices<<"/"<<bounded->nativeVertices
                 <<" loss_cm="<<bounded->inwardLossCm<<" rounding_cm="<<bounded->conservativeExpansionCm<<"\n";
        // Exact measured calf -> foot relative origins, all others isolated.
        XZ pos{float(-2100+200*int(i)),160};
        if(i==calfIndex)pos={3000,150};
        if(i==footIndex)pos={3000+calfAnchor.x-footAnchor.x,150+calfAnchor.z-footAnchor.z};
        // Explicit synthetic COM offset & inertia for API preservation only.
        const ProjectedMass mass{2.+.1*i,{1.25f,-.75f},.05+.01*i};
        Pose motion{pos,{3,-1},0,.03f};if(i==calfIndex||i==footIndex){motion.v={0,0};motion.omega=0;}
        ProjectedShape receipt{};
        if(!RigBoundary::reviewColdProjected(w,k(i+4),s.geom,1.,mass,motion,&receipt))break;
        ++created;shapes.push_back(receipt);masses.push_back(mass);auto id=w.nativeBody(k(i+4));
        nativeRead&=sameNative(id,*bounded);
        const auto md=b2Body_GetMassData(id);
        com&=close(md.mass,mass.massKg)&&close(md.rotationalInertia,mass.inertiaKgM2)&&
             close2(md.center,meters(mass.localComCm))&&
             close2(b2Body_GetWorldCenter(id),b2Body_GetWorldPoint(id,meters(mass.localComCm)));
        velocity&=close2(b2Body_GetLinearVelocity(id),meters(motion.v))&&close(b2Body_GetAngularVelocity(id),motion.omega);
        const auto expectedOriginV=b2Sub(meters(motion.v),b2CrossSV(motion.omega,meters(mass.localComCm)));
        velocity&=close2(b2Body_GetWorldPointVelocity(id,b2Body_GetPosition(id)),expectedOriginV);
        bindings&=w.bindingValid(k(i+4));
    }
    check("all actual authored geometry constructed or explicitly rejected",created==23&&strict+converted==23);
    check("native shape readback and stable key bindings",created==23&&nativeRead&&bindings);
    check("explicit conservative hull budget not a silent shrink",created==23&&worstExpansion<=1&&worstExpansion>=worstLoss);
    check("native mass inertia COM and COM versus origin velocity readback",created==23&&com&&velocity);
    std::cout<<"SHAPE_SUMMARY strict="<<strict<<" rounded="<<converted<<" created="<<created<<" loss_max_cm="<<worstLoss<<" rounding_max_cm="<<worstExpansion<<"\n";
    if(created!=23)return;
    const Key hinge=k(27);
    check("actual authored calf-foot hinge closure before simulation",w.hinge(hinge,k(calfIndex+4),k(footIndex+4),calfAnchor,footAnchor)&&w.jointErrorCm(hinge)<.001f);
    if(!w.valid(hinge))return;
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    std::vector<Event> ev;std::vector<uint64_t> original;
    bool step=true;size_t floor=0;double maxClosure=0;
    for(int i=0;i<75;++i){
        const auto next=clock.nextNative();
        if(clock.submit(next,{k(2),0,0,false})!=SubmitResult::Accepted||
           clock.submit(next,{k(3),0,0,false})!=SubmitResult::Accepted||!clock.advance(next,ev)){step=false;break;}
        original.push_back(w.stateHash());maxClosure=std::max(maxClosure,double(w.jointErrorCm(hinge)));
        for(size_t j=0;j<created;++j)floor+=w.pair(k(j+4),k(1)).points;
    }
    check("75 existing domain ticks with actual projected parts",step&&w.tick()==75&&clock.nextNative()==575);
    check("real terrain contact and connected hinge remains bounded",floor>0&&maxClosure<2.);
    if(!step||w.tick()!=75)return;
    const auto h=w.stateHash(),high=w.highWater(),revision=w.rev();
    check("cold-only constructor denies live mutation",!RigBoundary::reviewColdProjected(w,k(28),samples[0].geom,1.,masses[0],{{0,150},{0,0},0,0},nullptr)&&
          w.stateHash()==h&&w.highWater()==high&&w.rev()==revision);
    std::vector<uint64_t> replay;
    bool replayOK=session.correct(66,{k(3),0,0,false},&replay)&&replay.size()==10&&
        std::equal(replay.begin(),replay.end(),original.begin()+65)&&w.stateHash()==h;
    bool readback=true;
    for(size_t i=0;i<created;++i){auto id=w.nativeBody(k(i+4));const auto md=b2Body_GetMassData(id);
        readback&=w.bindingValid(k(i+4))&&sameNative(id,shapes[i])&&close(md.mass,masses[i].massKg)&&
          close(md.rotationalInertia,masses[i].inertiaKgM2)&&close2(md.center,meters(masses[i].localComCm));}
    check("same input 10-frame replay preserves exact native hash",replayOK);
    check("native geometry and offset mass data preserved across restore",readback&&w.bindingValid(hinge));
    std::cout<<"SHAPE_NATIVE ticks="<<w.tick()<<" floor_contact_samples="<<floor<<" hinge_error_max_cm="<<maxClosure<<" replay="<<replay.size()<<"\n";
}
int main(){massMath();actualShapes();std::cout<<"SHAPE_REVIEW_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
