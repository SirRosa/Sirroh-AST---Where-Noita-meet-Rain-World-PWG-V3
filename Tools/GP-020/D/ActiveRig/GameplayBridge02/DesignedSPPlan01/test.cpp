#include "RigDesignedPlanar32.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace d32::p3::designedSP;
#include "capture.inc"
int main(){
 auto r=build(capturedCapsule,capturedBodies,capturedJoints);assert(r.ok);
 auto p=r.plan;assert(p.mass>79.999999&&p.mass<80.000001&&norm(p.momentum)<1e-10&&std::abs(p.angularMomentum)<1e-10);
 assert(!p.selfCollision&&p.terrainOnly&&!p.drivesEnabled);
 for(size_t i=0;i<23;++i){assert(p.bodies[i].center.x==capturedBodies[i].center.x&&p.bodies[i].center.z==capturedBodies[i].center.z);assert(p.bodies[i].mass>0&&p.bodies[i].inertia>0);}
 for(size_t i=0;i<22;++i){assert(p.joints[i].rule.name==capturedJoints[i].name&&p.joints[i].rule.child==capturedJoints[i].child&&p.joints[i].rule.parent==capturedJoints[i].parent);assert(p.joints[i].anchorA.x==capturedJoints[i].anchorA.x&&p.joints[i].anchorA.z==capturedJoints[i].anchorA.z&&p.joints[i].anchorB.x==capturedJoints[i].anchorB.x&&p.joints[i].anchorB.z==capturedJoints[i].anchorB.z);assert(p.joints[i].rule.halfRange>0&&p.joints[i].rule.halfRange<3&&p.joints[i].rule.maxTorque>0&&p.joints[i].rule.maxWork>0);}
 std::printf("CP53 capture: bodies=23 joints=22 mass=%.12g scale=%.12g max_anchor_mm=%.12g center=(%.12g,%.12g)\n",p.mass,p.scale,p.maxResidual*1000,p.center.x,p.center.z);
 auto c=capturedCapsule;c.velocity={2,-1};r=build(c,capturedBodies,capturedJoints);assert(r.ok&&norm(r.plan.momentum-Vec{160,-80})<1e-9&&std::abs(r.plan.angularMomentum)<1e-9);
 std::printf("moving control: momentum=(%.12g,%.12g) angular=%.12g omega=%.12g\n",r.plan.momentum.x,r.plan.momentum.z,r.plan.angularMomentum,r.plan.bodies[0].omega);
 int rejected=0;for(int i=0;i<23;++i){auto b=capturedBodies;b[i].bone="other";r=build(capturedCapsule,b,capturedJoints);assert(!r.ok&&r.index==i&&r.plan.mass==0);++rejected;}
 for(int i=0;i<22;++i){auto j=capturedJoints;j[i].parent=j[i].child;r=build(capturedCapsule,capturedBodies,j);assert(!r.ok&&r.index==i&&r.plan.mass==0);++rejected;}
 for(int i=0;i<22;++i){auto j=capturedJoints;j[i].anchorA.x+=.01;r=build(capturedCapsule,capturedBodies,j);assert(!r.ok&&r.index==i&&std::string_view(r.gap)=="ANCHOR_CLOSURE");++rejected;}
 {auto b=capturedBodies;b[9].kinematic=false;assert(!build(capturedCapsule,b,capturedJoints).ok);++rejected;}
 {auto j=capturedJoints;j[0].sourceBound=false;assert(!build(capturedCapsule,capturedBodies,j).ok);++rejected;}
 {auto b=capturedBodies;b[0].inertia=0;assert(!build(capturedCapsule,b,capturedJoints).ok);++rejected;}
 {auto j=capturedJoints;j[0].anchorB.z=std::numeric_limits<double>::quiet_NaN();assert(!build(capturedCapsule,capturedBodies,j).ok);++rejected;}
 {auto v=capturedCapsule;v.omega=1;assert(!build(v,capturedBodies,capturedJoints).ok);++rejected;}
 {auto v=capturedCapsule;v.mass=1;assert(!build(v,capturedBodies,capturedJoints).ok);++rejected;}
 {auto v=capturedCapsule;v.velocity={100,0};assert(!build(v,capturedBodies,capturedJoints).ok);++rejected;}
 std::printf("negative_refusals=%d/74 no_world_mutation=1\n",rejected);assert(rejected==74);
}
