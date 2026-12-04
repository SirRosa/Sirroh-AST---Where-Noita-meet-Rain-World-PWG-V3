// Focused delta only: native filter partition and rollback; no 23/22 rerun.
#include "GP020P3/RigDesignedOwner32.h"
#include <cstdio>
#include <cstdlib>
using namespace d32;
using namespace d32::p3;
void ck(bool b,const char* why){if(!b){std::printf("FAIL %s\n",why);std::exit(2);}}
int main(){
 auto wd=b2DefaultWorldDef();wd.gravity={0,-9.81f};wd.workerCount=1;auto w=b2CreateWorld(&wd);
 std::array<b2BodyId,3> ids{};std::array<b2ShapeId,3> shapes{};
 RigD32PolicySnapshot s;s.capsule={1,2};
 for(int i=0;i<3;++i){
  auto bd=b2DefaultBodyDef();bd.type=i?b2_dynamicBody:b2_staticBody;bd.position={i==1?-2.f:i==2?2.f:0.f,i?.25f:-.1f};bd.enableSleep=false;
  ids[i]=b2CreateBody(w,&bd);auto sd=b2DefaultShapeDef();
  if(i==0){auto p=b2MakeBox(5,.1f);shapes[i]=b2CreatePolygonShape(ids[i],&sd,&p);}
  else if(i==1){b2Capsule c{{0,-.05f},{0,.05f},.2f};shapes[i]=b2CreateCapsuleShape(ids[i],&sd,&c);}
  else {b2Circle c{{0,0},.25f};shapes[i]=b2CreateCircleShape(ids[i],&sd,&c);}
  ck(b2Shape_IsValid(shapes[i]),"source shape");
  RigD32BodyPolicy b;b.key={1,uint64_t(i+1)};b.filter=b2Shape_GetFilter(shapes[i]);b.enabled=b2Body_IsEnabled(ids[i]);b.sensor=b2Shape_IsSensor(shapes[i]);b.type=b2Body_GetType(ids[i]);s.bodies.push_back(b);
 }
 auto r=designTerrainRoute(s,{{1,1}});ck(r&&r->recoded,"shared default category recoded");
 for(int i=0;i<3;++i)for(int j=i+1;j<3;++j)ck(nativeMasksPermit(r->rows[i].before,r->rows[j].before)==nativeMasksPermit(r->rows[i].after,r->rows[j].after),"old pair unchanged");
 ck(!designedFilterEqual(r->rows[0].before,r->rows[0].after)&&designedFilterEqual(r->rows[1].before,r->rows[1].after)&&designedFilterEqual(r->rows[2].before,r->rows[2].after),"terrain only");
 ck(nativeMasksPermit(r->rig,r->rows[0].after)&&!nativeMasksPermit(r->rig,r->rows[1].after)&&!nativeMasksPermit(r->rig,r->rows[2].after)&&!nativeMasksPermit(r->rig,r->rig),"new graph");
 ck(!designTerrainRoute(s,{{1,3}})&&!designTerrainRoute(s,{{1,1},{1,1}})&&!designTerrainRoute(s,{{1,99}})&&!designTerrainRoute(s,{{1,2}}),"invalid keys");
 auto restrictive=s;for(auto& b:restrictive.bodies)b.filter.maskBits=1;
 ck(!designTerrainRoute(restrictive,{{1,1}}),"restricted masks refuse");
 auto direct=s;direct.bodies[0].filter.categoryBits=2;
 auto d=designTerrainRoute(direct,{{1,1}});ck(d&&!d->recoded,"already distinct");
 auto group=s;group.bodies[0].filter.groupIndex=-4;group.bodies[1].filter.groupIndex=-4;
 auto g=designTerrainRoute(group,{{1,1}});ck(g&&!nativeMasksPermit(g->rows[0].after,g->rows[1].after),"group suppression preserved");
 const auto hash=b2World_GetStateHash(w);int n=b2World_GetSnapshot(w,nullptr,0);ck(n>0,"snapshot size");std::vector<uint8_t> image(n);
 ck(b2World_GetSnapshot(w,image.data(),n)==n,"snapshot");
 b2Shape_SetFilter(shapes[0],r->rows[0].after);
 ck(designedFilterEqual(b2Shape_GetFilter(shapes[0]),r->rows[0].after),"native write");
 ck(b2World_RestoreFromSnapshot(w,image.data(),n)&&b2World_GetStateHash(w)==hash,"native rollback");
 for(int i=0;i<3;++i)ck(designedFilterEqual(b2Shape_GetFilter(shapes[i]),r->rows[i].before),"old filter restored");
 b2Shape_SetFilter(shapes[0],r->rows[0].after);
 auto bd=b2DefaultBodyDef();bd.type=b2_dynamicBody;bd.position={2,.24f};bd.enableSleep=false;
 auto limb=b2CreateBody(w,&bd);auto sd=b2DefaultShapeDef();sd.filter=r->rig;auto c=b2Circle{{0,0},.25f};auto sh=b2CreateCircleShape(limb,&sd,&c);ck(b2Shape_IsValid(sh),"rig shape");
 bool floor=false,prop=false;
 for(int f=0;f<10;++f){b2World_Step(w,1.f/60,4);int count=b2Body_GetContactCapacity(limb);std::vector<b2ContactData> cs(count);int got=count?b2Body_GetContactData(limb,cs.data(),count):0;
  for(int i=0;i<got;++i){auto& a=cs[i];auto other=B2_ID_EQUALS(a.shapeIdA,sh)?a.shapeIdB:a.shapeIdA;floor|=B2_ID_EQUALS(other,shapes[0]);prop|=B2_ID_EQUALS(other,shapes[2]);}}
 ck(floor&&!prop,"actual terrain-only contact");
 b2DestroyBody(limb);b2Shape_SetFilter(shapes[0],r->rows[0].before);
 for(int i=0;i<3;++i)ck(designedFilterEqual(b2Shape_GetFilter(shapes[i]),r->rows[i].before),"recovery filter readback");
 b2DestroyWorld(w);
 std::printf("old_pairs=3/3 terrain_only_native=PASS rig_prop_contact=0 exact_filter_snapshot_rollback=PASS exact_filter_recovery=PASS negative_keys=4/4 restricted_mask=PASS direct=PASS group=PASS\n");
}
