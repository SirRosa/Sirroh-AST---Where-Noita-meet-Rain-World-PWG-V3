// H2/H3 readiness proof, actual existing physics and Session journal only.
// No new runtime mutation authority, clock, wire or native diagnostics.
#include "HybridPendulum.h"
#include <iostream>
using namespace d32;
using namespace d32::hybrid;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static Descriptor desc(){Descriptor d;d.epoch=9;d.first=10;d.group=10;d.generation=1;d.feature=42;d.geometryRevision=2;d.anchor={0,550};d.angle=.15f;return d;}
static bool close(float a,float b,float tol){return std::isfinite(a)&&std::abs(a-b)<=tol;}
static bool setupRider(World& w,Descriptor d){
    auto l=describe(d);if(!l)return false;
    auto top=point(l->bodies[2].pose,{60,d.payloadHalf.z});
    // Real vertical capsule above an offset top surface, no overlap with rod.
    return w.segment(k(1),{-5000,0},{5000,0})&&
        w.capsule(k(2),{top.x,top.z+83},30,80,80)&&w.setPawn(k(2))&&
        w.capsule(k(3),{-900,81},30,80,80)&&w.setPawn(k(3))&&stage(w,d,9);
}
static void rider(){
    // Two actual standalone fixtures under the same test input stream; not MP.
    // Matched-frame control changes only the jump command.
    World w(9),control(9);auto d=desc();
    if(!setupRider(w,d)||!setupRider(control,d)){check("stage moving support fixture",false);return;}
    bool ok=true,found=false;int at=0;ContactView g{};float maxPoint=0;
    for(int f=1;f<=90;++f){
        if(!w.step(f,{})||!control.step(f,{})){ok=false;break;}
        g=w.ground(k(2));auto p=w.pose(k(12));
        if(g.support==k(12)){
            maxPoint=std::max(maxPoint,std::hypot(g.pointVelocity.x,g.pointVelocity.z));
            if(std::hypot(g.pointVelocity.x,g.pointVelocity.z)>2&&std::abs(p.omega)>.01f){found=true;at=f;break;}
        }
    }
    std::cout<<"support frame="<<at<<" max_point_cmps="<<maxPoint<<" support_id="<<g.support.id<<"\n";
    check("actual moving payload supports real capsule",ok&&found&&g.normalImpulse>0);
    if(!found)return;
    auto p=w.pose(k(12));auto pc=control.pose(k(12));
    XZ expected{p.v.x-p.omega*(g.point.z-p.p.z),p.v.z+p.omega*(g.point.x-p.p.x)};
    check("actual ground sample contains point velocity once",close(expected.x,g.pointVelocity.x,.02f)&&close(expected.z,g.pointVelocity.z,.02f));
    check("matched control payload position",close(p.p.x,pc.p.x,.001f)&&close(p.p.z,pc.p.z,.001f));
    auto riderBefore=w.pose(k(2));
    ok=w.step(at+1,{{Command::Jump,k(2),550}})&&control.step(at+1,{});
    auto a=w.pose(k(2)),b=control.pose(k(2)),pa=w.pose(k(12)),pb=control.pose(k(12));
    float diffV=a.v.z-b.v.z,react=std::hypot(pa.v.x-pb.v.x,pa.v.z-pb.v.z);
    std::cout<<"jump frame="<<at+1<<" before_vz="<<riderBefore.v.z<<" jump_vz="<<a.v.z<<" control_vz="<<b.v.z<<" payload_delta_v_cmps="<<react<<" payload_delta_omega="<<pa.omega-pb.omega<<"\n";
    check("existing jump command accelerates actual supported pawn vs control",ok&&diffV>10&&a.v.z>riderBefore.v.z);
    check("jump has reciprocal physical effect on payload",ok&&(react>1||std::abs(pa.omega-pb.omega)>.01f));
    bool detached=false;
    for(int f=at+2;ok&&f<=at+15;++f){
        ok=w.step(f,{});
        if(ok&&w.ground(k(2)).support!=k(12))detached=true;
    }
    check("actual rider leaves dynamic support after jump",ok&&detached);
}
static XZ momentum(const World& w){
    auto a=w.pose(k(11)),b=w.pose(k(12));auto m1=b2Body_GetMass(w.nativeBody(k(11))),m2=b2Body_GetMass(w.nativeBody(k(12)));
    return {(a.v.x*m1+b.v.x*m2)*.01f,(a.v.z*m1+b.v.z*m2)*.01f};
}
static void detach(){
    // Session::advance accepts a journaled Remove. This is a physical readiness
    // proof, NOT a new Coordinator ingress or Material Field owner integration.
    World w(9,4,16*1024*1024,121);auto d=desc();d.anchor={0,800};d.angle=.3f;
    if(!w.segment(k(1),{-5000,0},{5000,0})||!w.capsule(k(2),{-900,81},30,80,80)||!w.setPawn(k(2))||!stage(w,d,9)){
        check("stage detach fixture",false);return;
    }
    Session s(w,9,{k(2)});bool ok=true;
    auto tick=[&](uint64_t t,bool remove=false){Frame f{9,t,s.rev(),{{k(2),0,0,false}},{}};
        if(remove)f.mutations.push_back({Command::Remove,k(10)});
        return s.advance(std::move(f));
    };
    for(uint64_t f=1;f<=20;++f)if(!tick(f)){ok=false;break;}
    if(!ok){check("pre-detach frames",false);return;}
    const auto p0=momentum(w);const auto a0=w.pose(k(11));const auto b0=w.pose(k(12));const auto rev=s.rev();
    ok=tick(21,true);
    if(!ok){check("journaled anchor removal",false);return;}
    check("anchor and only upper hinge removed on owner session tick",!w.valid(k(10))&&!w.valid(k(13))&&w.valid(k(11))&&w.valid(k(12))&&w.valid(k(14))&&s.rev()==rev+1);
    check("physical bodies retain mass and binding",close(b2Body_GetMass(w.nativeBody(k(11))),3,.001f)&&close(b2Body_GetMass(w.nativeBody(k(12))),60,.001f)&&w.bindingValid(k(11))&&w.bindingValid(k(12))&&w.bindingValid(k(14)));
    auto p1=momentum(w);auto a1=w.pose(k(11)),b1=w.pose(k(12));
    std::cout<<"detach deltaP_kgmps="<<p1.x-p0.x<<","<<p1.z-p0.z<<" expected_gravity="<<-63.f*9.81f/60<<" joint_cm="<<w.jointErrorCm(k(14))<<"\n";
    check("internal joint conserves linear momentum plus external gravity",close(p1.x-p0.x,0,.2f)&&close(p1.z-p0.z,-63.f*9.81f/60,.2f));
    check("no teleport on detach",std::hypot(a1.p.x-a0.p.x,a1.p.z-a0.p.z)<20&&std::hypot(b1.p.x-b0.p.x,b1.p.z-b0.p.z)<20);
    float closure=w.jointErrorCm(k(14));for(uint64_t f=22;f<=35;++f){if(!tick(f)){ok=false;break;}closure=std::max(closure,w.jointErrorCm(k(14)));}
    check("remaining assembly falls with bounded lower joint",ok&&closure<=5&&w.pose(k(12)).p.z<b1.p.z-5);
    auto h=s.hash();std::vector<uint64_t> hashes;
    bool replay=ok&&s.correct(18,{k(2),0,0,false},&hashes);
    check("existing Session replays anchor removal exactly once",replay&&hashes.size()==18&&s.hash()==h&&!w.valid(k(10))&&!w.valid(k(13))&&w.valid(k(14))&&s.rev()==rev+1);
    // Detached topology remains unsupported by the original v1 group; no
    // fake anchor or packet is generated here.
}
int main(){rider();detach();std::cout<<"HYBRID_SUPPORT_DETACH_RESULT "<<total-fail<<"/"<<total<<(fail?" FAIL":" PASS")<<"\n";return fail?1:0;}
