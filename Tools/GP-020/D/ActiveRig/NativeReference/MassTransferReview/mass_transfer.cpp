// Actual B010 anchor topology + explicit synthetic mass inputs.
// Actual native readback only on two separated/contacting projected parts.
// No complete assembled ragdoll, no real capsule removal or recovery.
#include "RigBoundary32.h"
#include "MassTransfer32.h"
#include <iostream>
using namespace d32;using namespace d32::p3;
struct Sample{const char* bone;ProjectedGeometry geom;XZ bind;};
struct MeasuredEdge{size_t parent,child;XZ a,b;};
#include "measured_shapes.inc"
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static bool close(double a,double b,double e=1e-6){return std::abs(a-b)<=e;}
static void allAnchors(){
    // Synthetic equal mass=3 kg per part except last=14 kg, total80;
    // no actual AST effective mass claim or normalization.
    std::vector<MassPartSample> parts;
    for(size_t i=0;i<samples.size();++i)
        parts.push_back({k(i+10),{samples[i].bind,{0,0},0,0},{i==22?14.:3.,{1.25f,-.75f},.07+.01*i}});
    const LockedCapsuleSample src{k(2),80,{123.5f,380.25f},{87,-15},0};
    auto p=planOffsetEntry(src,parts);
    check("23-node entry preserves source total mass and COM velocity",p&&p->parts.size()==23&&!p->solverAdmission&&
          close(p->total.massKg,80)&&close(p->total.vxCmS,87)&&close(p->total.vzCmS,-15)&&
          close(p->total.cxCm,src.centerCm.x,.001)&&close(p->total.czCm,src.centerCm.z,.001));
    if(!p)return;
    double closure=0;
    for(auto& e:allEdges){auto a=p->parts[e.parent].pose.p,b=p->parts[e.child].pose.p;
        closure=std::max(closure,std::hypot(double(a.x)+e.a.x-b.x-e.b.x,double(a.z)+e.a.z-b.z-e.b.z));}
    check("uniform COM shift preserves all 22 actual authored anchor pairs",allEdges.size()==22&&closure<.001);
    check("entry preserves linear/angular momentum and translation kinetic energy",
          close(p->total.pxKgMS,80*.87)&&close(p->total.pzKgMS,-80*.15)&&
          close(p->total.angularKgM2S,0,1e-7)&&close(p->total.kineticJ,.5*80*(.87*.87+.15*.15)));
    auto recovery=planOffsetRecovery(p->parts,80,.1,.5);
    check("COM recovery candidate returns original center without pose write",recovery&&!recovery->solverAdmission&&
          close(recovery->capsuleCenterCm.x,src.centerCm.x,.001)&&close(recovery->capsuleCenterCm.z,src.centerCm.z,.001));
    auto bad=parts;bad[0].mass.massKg+=1;check("mass mismatch denied, never renormalized",!planOffsetEntry(src,bad));
    bad=parts;bad[0].key=src.key;check("retired capsule identity cannot be reused",!planOffsetEntry(src,bad));
    bad=p->parts;bad[0].key=bad[1].key;check("duplicate body identity denied",!aggregateOffsetMass(bad));
    bad=p->parts;bad[0].pose.omega=.51f;check("excess body angular speed blocks recovery candidate",!planOffsetRecovery(bad,80,.1,.5));
    bad=p->parts;bad[0].pose.v.x+=100;check("orbital momentum considered, not just body spin",!planOffsetRecovery(bad,80,.01,.5));
    std::cout<<"MASS_B010 anchors="<<allEdges.size()<<" closure_max_cm="<<closure<<" mass_kg="<<p->total.massKg
             <<" COM_error_cm="<<std::hypot(p->total.cxCm-src.centerCm.x,p->total.czCm-src.centerCm.z)<<"\n";
}
static void nativeSample(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1200,20},0)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.setPawn(k(2))){check("fixture",false);return;}
    std::array<size_t,2> idx{calfIndex,footIndex};
    std::vector<MassPartSample> data;
    const std::array<ProjectedMass,2> mass{{{3,{1.25f,-.75f},.06},{4,{-1.f,.5f},.09}}};
    // Two actual authored parts, separate spatial positions to avoid
    // treating unmeasured self-collision policy as admitted.
    const std::array<Pose,2> pose{{{{-100,155},{40,-10},.3f,.2f},{{200,140},{-15,-20},-.4f,-.3f}}};
    for(size_t i=0;i<2;++i){
        if(!RigBoundary::reviewColdProjected(w,k(i+3),samples[idx[i]].geom,1,mass[i],pose[i],nullptr)){check("native part construction",false);return;}
    }
    Session session(w,9,{k(2)});Coordinator clock(session,9,500);std::vector<Event> ev;
    size_t floor=0;bool stepped=true;
    for(int i=0;i<60;++i){const auto n=clock.nextNative();if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev)){stepped=false;break;}
        floor+=w.pair(k(3),k(1)).points+w.pair(k(4),k(1)).points;}
    check("actual native mass sample after shared clock and floor contact",stepped&&w.tick()==60&&floor>0);
    double nativeMass=0,nx=0,nz=0,nvx=0,nvz=0;
    for(size_t i=0;i<2;++i){auto id=w.nativeBody(k(i+3));auto md=b2Body_GetMassData(id);auto center=b2Body_GetWorldCenter(id);auto v=b2Body_GetLinearVelocity(id);
        const auto p=w.pose(k(i+3));data.push_back({k(i+3),p,{md.mass,cm(md.center),md.rotationalInertia}});
        nativeMass+=md.mass;nx+=double(md.mass)*center.x*100;nz+=double(md.mass)*center.y*100;
        nvx+=double(md.mass)*v.x*100;nvz+=double(md.mass)*v.y*100;}
    nx/=nativeMass;nz/=nativeMass;nvx/=nativeMass;nvz/=nativeMass;
    auto agg=aggregateOffsetMass(data);
    check("offset aggregate agrees with actual native COM and velocity",agg&&close(agg->massKg,nativeMass)&&
          close(agg->cxCm,nx,.001)&&close(agg->czCm,nz,.001)&&close(agg->vxCmS,nvx,.001)&&close(agg->vzCmS,nvz,.001));
    if(!agg)return;
    double wrongX=0,wrongZ=0,L=0;
    for(auto& p:data){auto id=w.nativeBody(p.key);auto c=b2Body_GetWorldCenter(id);auto v=b2Body_GetLinearVelocity(id);
        wrongX+=p.mass.massKg*p.pose.p.x;wrongZ+=p.mass.massKg*p.pose.p.z;
        L+=p.mass.inertiaKgM2*b2Body_GetAngularVelocity(id)+p.mass.massKg*((c.x-nx*.01)*v.y-(c.y-nz*.01)*v.x);}
    const double originError=std::hypot(wrongX/nativeMass-nx,wrongZ/nativeMass-nz);
    check("old origin-weighted COM would be wrong on actual offset shapes",originError>.1);
    check("actual aggregate angular momentum agrees with native COM orbital plus spin",close(agg->angularKgM2S,L,1e-4));
    std::cout<<"MASS_NATIVE ticks="<<w.tick()<<" floor_samples="<<floor<<" COM_error_cm="
             <<std::hypot(agg->cxCm-nx,agg->czCm-nz)<<" origin_only_error_cm="<<originError<<" angular_error="<<std::abs(agg->angularKgM2S-L)<<"\n";
}
int main(){allAnchors();nativeSample();std::cout<<"MASS_TRANSFER_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
