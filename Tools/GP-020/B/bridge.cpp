#include "bridge.h"
#include <box2d/box2d.h>
#include <unordered_map>
#include <vector>
#include <memory>
#include <cmath>
#include <limits>
#include <algorithm>
struct Body { b2BodyId native; GPBVec before; };
struct Shape { b2ShapeId native; GPBRef ref; uint64_t body; bool segment; };
struct GPBWorld {
 b2WorldId native;
 uint64_t next=1;
 std::unordered_map<uint64_t,Body> bodies;
 std::unordered_map<uint64_t,std::unique_ptr<Shape>> shapes;
};
static b2Vec2 v(GPBVec p){return {p.x,p.z};}
static GPBVec p(b2Vec2 q){return {q.x,q.y};}
static bool finite(GPBVec q){return std::isfinite(q.x)&&std::isfinite(q.z);}
static bool pos(float x){return std::isfinite(x)&&x>0;}
static bool capsule_ok(GPBVec c,float r,float h){return finite(c)&&pos(r)&&std::isfinite(h)&&h>r;}
static bool segment_ok(GPBVec a,GPBVec b){return finite(a)&&finite(b)&&std::hypot(a.x-b.x,a.z-b.z)>0.01f;}
static b2QueryFilter filter(GPBFilter f){auto q=b2DefaultQueryFilter();q.categoryBits=f.category;q.maskBits=f.mask;return q;}
static Body* body(GPBWorld*w,uint64_t id){if(!w)return nullptr;auto i=w->bodies.find(id);return i==w->bodies.end()?nullptr:&i->second;}
static Shape* shape(GPBWorld*w,GPBRef r){if(!w)return nullptr;auto i=w->shapes.find(r.id);return i==w->shapes.end()||i->second->ref.revision!=r.revision?nullptr:i->second.get();}
static Shape* meta(b2ShapeId id){return static_cast<Shape*>(b2Shape_GetUserData(id));}
static b2ShapeProxy proxy(GPBVec c,float r,float h){b2Vec2 points[2]={{c.x,c.z-h+r},{c.x,c.z+h-r}};return b2MakeProxy(points,2,r);}
GPBWorld* gpb_create(GPBVec gravity){
 if(!finite(gravity))return nullptr;
 auto w=std::make_unique<GPBWorld>();auto d=b2DefaultWorldDef();d.gravity=v(gravity);
 d.enableContinuous=true;w->native=b2CreateWorld(&d);return w.release();
}
void gpb_destroy(GPBWorld*w){if(w){b2DestroyWorld(w->native);delete w;}}
uint64_t gpb_body(GPBWorld*w,GPBType t,GPBVec c,float a,int fixed,int bullet,float gravity){
 if(!w||!finite(c)||!std::isfinite(a)||!std::isfinite(gravity)||t<GPB_STATIC||t>GPB_DYNAMIC)return 0;
 auto d=b2DefaultBodyDef();d.type=t==GPB_STATIC?b2_staticBody:t==GPB_KINEMATIC?b2_kinematicBody:b2_dynamicBody;
 d.position=v(c);d.rotation=b2MakeRot(a);d.fixedRotation=fixed!=0;d.isBullet=bullet!=0;d.gravityScale=gravity;
 auto id=w->next++;w->bodies.emplace(id,Body{b2CreateBody(w->native,&d),c});return id;
}
template<class F>static GPBRef add(GPBWorld*w,uint64_t id,float friction,GPBFilter f,bool segment,F create){
 auto b=body(w,id);if(!b||!std::isfinite(friction)||friction<0||!f.category)return {};
 auto s=std::make_unique<Shape>();s->ref={w->next++,1};s->body=id;s->segment=segment;
 auto d=b2DefaultShapeDef();d.material.friction=friction;d.material.restitution=0;
 d.filter.categoryBits=f.category;d.filter.maskBits=f.mask;d.userData=s.get();d.invokeContactCreation=true;
 s->native=create(b->native,&d);auto r=s->ref;w->shapes.emplace(r.id,std::move(s));return r;
}
GPBRef gpb_box(GPBWorld*w,uint64_t id,GPBVec c,GPBVec h,float a,float friction,GPBFilter f){
 if(!finite(c)||!pos(h.x)||!pos(h.z)||!std::isfinite(a))return {};
 auto poly=b2MakeOffsetBox(h.x,h.z,v(c),b2MakeRot(a));
 return add(w,id,friction,f,false,[&](b2BodyId b,const b2ShapeDef*d){return b2CreatePolygonShape(b,d,&poly);});
}
GPBRef gpb_segment(GPBWorld*w,uint64_t id,GPBVec a,GPBVec b,float friction,GPBFilter f){
 auto owner=body(w,id);if(!owner||b2Body_GetType(owner->native)!=b2_staticBody||!segment_ok(a,b))return {};
 b2Segment seg{v(a),v(b)};return add(w,id,friction,f,true,[&](b2BodyId bi,const b2ShapeDef*d){return b2CreateSegmentShape(bi,d,&seg);});
}
GPBRef gpb_capsule(GPBWorld*w,uint64_t id,GPBVec c,float r,float h,float friction,GPBFilter f){
 if(!capsule_ok(c,r,h))return {};
 b2Capsule cap{{c.x,c.z-h+r},{c.x,c.z+h-r},r};
 return add(w,id,friction,f,false,[&](b2BodyId b,const b2ShapeDef*d){return b2CreateCapsuleShape(b,d,&cap);});
}
GPBRef gpb_replace_segment(GPBWorld*w,GPBRef r,GPBVec a,GPBVec b){
 auto s=shape(w,r);if(!s||!s->segment||!segment_ok(a,b)||r.revision==UINT32_MAX)return {};
 b2Segment seg{v(a),v(b)};b2Shape_SetSegment(s->native,&seg);++s->ref.revision;return s->ref;
}
int gpb_remove(GPBWorld*w,GPBRef r){auto s=shape(w,r);if(!s)return 0;b2DestroyShape(s->native,true);w->shapes.erase(r.id);return 1;}
int gpb_valid(GPBWorld*w,GPBRef r){return shape(w,r)!=nullptr;}
int gpb_remove_body(GPBWorld*w,uint64_t id){
 auto b=body(w,id);if(!b)return 0;b2DestroyBody(b->native);
 for(auto i=w->shapes.begin();i!=w->shapes.end();)if(i->second->body==id)i=w->shapes.erase(i);else ++i;
 w->bodies.erase(id);return 1;
}
int gpb_velocity(GPBWorld*w,uint64_t id,GPBVec q){auto b=body(w,id);if(!b||!finite(q)||b2Body_GetType(b->native)==b2_staticBody)return 0;b2Body_SetLinearVelocity(b->native,v(q));return 1;}
int gpb_state(GPBWorld*w,uint64_t id,GPBState*out){
 auto b=body(w,id);if(!b||!out)return 0;auto c=p(b2Body_GetPosition(b->native));
 *out={c,p(b2Body_GetLinearVelocity(b->native)),{c.x-b->before.x,c.z-b->before.z},b2Rot_GetAngle(b2Body_GetRotation(b->native))};return 1;
}
int gpb_step(GPBWorld*w){if(!w)return 0;for(auto& it:w->bodies)it.second.before=p(b2Body_GetPosition(it.second.native));b2World_Step(w->native,1.0f/60,4);return 1;}
struct Cast {uint64_t ignore; GPBHit result;};
static GPBHit hit(b2ShapeId id,b2Vec2 point,b2Vec2 normal,float fraction){
 auto s=meta(id);return {s->ref,s->body,p(point),p(normal),p(b2Body_GetLocalPoint(b2Shape_GetBody(id),point)),fraction,1};
}
static float cast_cb(b2ShapeId id,b2Vec2 point,b2Vec2 normal,float fraction,void* context){
 auto& c=*static_cast<Cast*>(context);auto s=meta(id);if(!s||s->body==c.ignore)return -1;
 if(!c.result.hit||fraction<c.result.fraction||(fraction==c.result.fraction&&s->ref.id<c.result.shape.id))c.result=hit(id,point,normal,fraction);
 // Do not clip: stable equal-fraction tie-break independent of visitation.
 return 1;
}
GPBHit gpb_ray(GPBWorld*w,GPBVec c,GPBVec delta,GPBFilter f,uint64_t ignore){
 Cast x{ignore,{}};if(w&&finite(c)&&finite(delta))b2World_CastRay(w->native,v(c),v(delta),filter(f),cast_cb,&x);return x.result;
}
GPBHit gpb_sweep(GPBWorld*w,GPBVec c,float r,float h,GPBVec delta,GPBFilter f,uint64_t ignore){
 Cast x{ignore,{}};if(w&&capsule_ok(c,r,h)&&finite(delta)){auto q=proxy(c,r,h);b2World_CastShape(w->native,&q,v(delta),filter(f),cast_cb,&x);}return x.result;
}
struct Overlap {uint64_t ignore;GPBRef* out;int capacity,count;};
static bool overlap_cb(b2ShapeId id,void*ctx){auto& x=*static_cast<Overlap*>(ctx);auto s=meta(id);if(s&&s->body!=x.ignore){if(x.count<x.capacity)x.out[x.count]=s->ref;++x.count;}return true;}
int gpb_overlap(GPBWorld*w,GPBVec c,float r,float h,GPBFilter f,uint64_t ignore,GPBRef*out,int capacity){
 if(!w||!capsule_ok(c,r,h)||capacity<0||(capacity&&!out))return -1;
 Overlap x{ignore,out,capacity,0};auto q=proxy(c,r,h);b2World_OverlapShape(w->native,&q,filter(f),overlap_cb,&x);return x.count;
}
int gpb_contacts(GPBWorld*w,uint64_t id,GPBContact*out,int cap){
 auto b=body(w,id);if(!b||cap<0||(cap&&!out))return -1;
 std::vector<b2ContactData> data(b2Body_GetContactCapacity(b->native));int n=b2Body_GetContactData(b->native,data.data(),(int)data.size()),count=0;
 for(int i=0;i<n;++i){auto& c=data[i];bool a=meta(c.shapeIdA)->body==id;auto other=a?c.shapeIdB:c.shapeIdA;auto norm=c.manifold.normal;if(a)norm={-norm.x,-norm.y};
 for(int j=0;j<c.manifold.pointCount;++j){auto& mp=c.manifold.points[j];if(count<cap)out[count]={hit(other,mp.point,norm,0),mp.separation};++count;}}
 return count;
}
GPBHit gpb_ground(GPBWorld*w,uint64_t id,float min_up,float max_sep){
 GPBHit result{};auto b=body(w,id);if(!b||!std::isfinite(min_up)||min_up<0||min_up>1||!std::isfinite(max_sep)||max_sep<0)return result;
 std::vector<GPBContact> cs(gpb_contacts(w,id,nullptr,0));int n=gpb_contacts(w,id,cs.data(),(int)cs.size());float best=0;
 for(int i=0;i<n;++i){auto& c=cs[i];if(c.hit.normal.z<min_up||c.separation>max_sep)continue;
 if(!result.hit||c.hit.normal.z>result.normal.z||(c.hit.normal.z==result.normal.z&&(c.separation<best||(c.separation==best&&c.hit.shape.id<result.shape.id)))){result=c.hit;best=c.separation;}}
 return result;
}
int gpb_world_anchor(GPBWorld*w,GPBRef r,GPBVec local,GPBVec*out){
 auto s=shape(w,r);if(!s||!out||!finite(local))return 0;*out=p(b2Body_GetWorldPoint(b2Shape_GetBody(s->native),v(local)));return 1;
}
int gpb_correct(GPBWorld*w,uint64_t id,GPBVec position,float angle,GPBVec velocity){
 auto b=body(w,id);if(!b||!finite(position)||!finite(velocity)||!std::isfinite(angle)||b2Body_GetType(b->native)==b2_staticBody)return 0;
 b2Body_SetTransform(b->native,v(position),b2MakeRot(angle));b2Body_SetLinearVelocity(b->native,v(velocity));b2Body_SetAngularVelocity(b->native,0);b2Body_SetAwake(b->native,true);b->before=position;return 1;
}
GPBCounters gpb_counters(GPBWorld*w){if(!w)return {};auto c=b2World_GetCounters(w->native);return {c.bodyCount,c.shapeCount,c.contactCount,c.byteCount};}
