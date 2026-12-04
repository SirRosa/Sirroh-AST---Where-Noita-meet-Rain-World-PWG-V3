#include <box2d/box2d.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cmath>
namespace d32::p3 {
#include "body-probe.inc"
}
#include "selected-helper.inc"
using d32::p3::DisabledRigBodyProbe;
static bool eq(b2Vec2 a,b2Vec2 b){return a.x==b.x&&a.y==b.y;}
static bool unchanged(const DisabledRigBodyProbe& a,const DisabledRigBodyProbe& b,bool checkGeometry=true){
 if(a.body!=b.body||a.shape!=b.shape||a.sourceHandle!=b.sourceHandle||!eq(a.center,b.center)||
 a.radius!=b.radius||a.mass!=b.mass||a.inertia!=b.inertia||a.friction!=b.friction||a.restitution!=b.restitution||
 a.filter.categoryBits!=b.filter.categoryBits||a.filter.maskBits!=b.filter.maskBits||a.filter.groupIndex!=b.filter.groupIndex)return false;
 if(checkGeometry){if(a.count!=b.count)return false;for(int i=0;i<8;++i)if(!eq(a.core[i],b.core[i]))return false;}
 return true;
}
static bool pointsEqual(const b2Vec2* a,const b2Vec2* b,int n){
 for(int i=0;i<n;++i){int found=0;for(int j=0;j<n;++j)found+=eq(a[i],b[j]);if(found!=1)return false;}
 return true;
}
static int fail(const char* label){std::printf("FAIL %s\n",label);return 2;}
int main(){
 const auto v=b2GetVersion();if(v.major!=3||v.minor!=2||v.revision!=0)return fail("version");
 DisabledRigBodyProbe before;
 before.body=9;before.shape=0;before.sourceHandle=257;before.center={float(-955.20861949369396*.01),float(78.299509301570964*.01)};
 before.count=6;before.radius=float(0.27500000596046448*.01);
 before.mass=float(0.49999997);before.inertia=float(0.00116732172);before.friction=3.0625f;before.restitution=0;
 before.filter.categoryBits=0x400;before.filter.maskBits=0;before.filter.groupIndex=0;
 before.core={{{float(-6.9695665861570433*.01),float(5.0322639605300452*.01)},
 {float(-2.7863178205398071*.01),float(-8.0798525577585281*.01)},
 {float(4.74594736825577*.01),float(-6.4674414798925568*.01)},
 {float(6.9695665861569296*.01),float(-5.0322639605300594*.01)},
 {float(2.7863178205396935*.01),float(8.0798525577585139*.01)},
 {float(-4.7459473682558837*.01),float(6.4674414798925426*.01)}}};
 int unaffected=0;
 for(int i=0;i<23;++i){if(i==9)continue;auto a=before;a.body=i;auto b=a;
  if(SelectHandLQuad49(true,false,true,b)||!unchanged(a,b))return fail("other bone");++unaffected;}
 for(int c=0;c<7;++c){
  auto a=before;bool opt=true,hand=true,bare=true;
  switch(c){case 0:opt=false;break;case 1:hand=false;break;case 2:bare=false;break;
   case 3:a.body=8;break;case 4:a.shape=1;break;case 5:a.count=4;break;case 6:a.radius=0.01f;break;}
  auto b=a;if(SelectHandLQuad49(opt,hand,bare,b)||!unchanged(a,b))return fail("negative selector");++unaffected;
 }
 auto x=before;if(!SelectHandLQuad49(true,true,true,x)||!unchanged(before,x,false)||x.count!=4)return fail("selected fields");
 int selected[]={0,1,3,4};for(int i=0;i<4;++i)if(!eq(x.core[i],before.core[selected[i]]))return fail("selected coordinates");
 for(int i=4;i<8;++i)if(!eq(x.core[i],{0,0}))return fail("zero tail");
 std::printf("selector positive=1 unchanged_negatives=%d nongeometry_exact=1\n",unaffected);
 auto h=b2ComputeHull(x.core.data(),x.count);
 if(h.count!=x.count||!pointsEqual(x.core.data(),h.points,x.count))return fail("strict hull");
 auto p=b2MakePolygon(&h,x.radius);
 if(p.count!=4||p.radius!=x.radius||!pointsEqual(x.core.data(),p.vertices,4))return fail("strict polygon");
 auto wd=b2DefaultWorldDef();wd.gravity={0,-9.81f};wd.workerCount=1;
 auto w=b2CreateWorld(&wd);
 auto bd=b2DefaultBodyDef();bd.type=b2_dynamicBody;bd.position=x.center;bd.isEnabled=false;bd.enableSleep=false;bd.isAwake=false;bd.enableContactRecycling=false;
 auto id=b2CreateBody(w,&bd);
 auto sd=b2DefaultShapeDef();sd.filter=x.filter;sd.material.friction=x.friction;sd.material.restitution=x.restitution;sd.density=0;sd.updateBodyMass=false;
 sd.enableContactEvents=false;sd.enableSensorEvents=false;sd.enableHitEvents=false;sd.enablePreSolveEvents=false;sd.enableCustomFiltering=false;
 auto sh=b2CreatePolygonShape(id,&sd,&p);
 b2MassData md{};md.mass=x.mass;md.center={0,0};md.rotationalInertia=x.inertia;b2Body_SetMassData(id,md);
 auto m=b2Body_GetMassData(id);auto g=b2Shape_GetPolygon(sh);auto mat=b2Shape_GetSurfaceMaterial(sh);auto fil=b2Shape_GetFilter(sh);
 if(!b2Shape_IsValid(sh)||b2Body_IsEnabled(id)||!eq(b2Body_GetPosition(id),x.center)||b2Body_GetContactCapacity(id)!=0||
    g.count!=4||g.radius!=x.radius||!pointsEqual(x.core.data(),g.vertices,4)||
    m.mass!=md.mass||m.rotationalInertia!=md.rotationalInertia||!eq(m.center,md.center)||
    mat.friction!=x.friction||mat.restitution!=x.restitution||fil.categoryBits!=x.filter.categoryBits||fil.maskBits!=0||fil.groupIndex!=0)return fail("disabled readback");
 std::printf("disabled_native=1 count=%d mass=%.9g center=(%.9g,%.9g) inertia=%.9g friction=%.9g restitution=%.9g filter=%llx/%llx/%d contacts=0 pos=(%.9g,%.9g)\n",g.count,m.mass,m.center.x,m.center.y,m.rotationalInertia,mat.friction,mat.restitution,(unsigned long long)fil.categoryBits,(unsigned long long)fil.maskBits,fil.groupIndex,x.center.x,x.center.y);
 b2DestroyWorld(w);
 // Independent nonproduction contact fixture: synthetic allowed floor pair.
 w=b2CreateWorld(&wd);
 auto floorDef=b2DefaultBodyDef();floorDef.position={0,-.05f};auto floor=b2CreateBody(w,&floorDef);
 auto floorShape=b2MakeBox(1,.05f);auto fs=b2DefaultShapeDef();fs.filter.categoryBits=1;fs.filter.maskBits=2;
 auto fid=b2CreatePolygonShape(floor,&fs,&floorShape);
 bd.position={0,.25f};bd.isEnabled=true;bd.isAwake=true;
 id=b2CreateBody(w,&bd);sd.filter.categoryBits=2;sd.filter.maskBits=1;
 sh=b2CreatePolygonShape(id,&sd,&p);b2Body_SetMassData(id,md);
 int first=-1;float impulse=0;
 for(int i=0;i<60&&first<0;++i){
  b2World_Step(w,1.f/60.f,4);
  std::array<b2ContactData,8> contacts{};int n=b2Body_GetContactData(id,contacts.data(),8);
  for(int j=0;j<n;++j){auto& c=contacts[j];if(!((B2_ID_EQUALS(c.shapeIdA,sh)&&B2_ID_EQUALS(c.shapeIdB,fid))||(B2_ID_EQUALS(c.shapeIdB,sh)&&B2_ID_EQUALS(c.shapeIdA,fid))))continue;
   for(int k=0;k<c.manifold.pointCount;++k)if(c.manifold.points[k].totalNormalImpulse>0){first=i;impulse=c.manifold.points[k].totalNormalImpulse;break;}
  }
 }
 if(first<0)return fail("isolated contact");
 std::printf("isolated_contact=1 first_frame=%d normal_impulse=%.9g synthetic_floor_pair=1 production_contact=0 get_up=NOT_RUN\n",first,impulse);
 b2DestroyWorld(w);return 0;
}
