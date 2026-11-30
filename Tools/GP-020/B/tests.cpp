#include "bridge.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <memory>
#include <iomanip>
extern "C" int gpb_c_abi_probe(void);
using Clock=std::chrono::steady_clock;
using World=std::unique_ptr<GPBWorld,decltype(&gpb_destroy)>;
static constexpr GPBFilter all{1,~uint64_t(0)};
static constexpr GPBFilter terrain{2,~uint64_t(0)};
static constexpr GPBFilter player{4,~uint64_t(0)};
static int fails=0;
static void check(const char* label,bool ok){std::cout<<"TEST,"<<label<<","<<(ok?"PASS":"FAIL")<<"\n";fails+=!ok;}
static World world(float g=-9.81f){return World(gpb_create({0,g}),gpb_destroy);}
static uint64_t box(GPBWorld*w,GPBType type,GPBVec p,GPBVec half,float angle=0,float friction=.6f,GPBFilter f=terrain){
 auto b=gpb_body(w,type,p,angle,0,0,1);if(!gpb_box(w,b,{0,0},half,0,friction,f).id)std::abort();return b;
}
static uint64_t capsule(GPBWorld*w,GPBVec p,float friction=.6f,int bullet=0){
 auto b=gpb_body(w,GPB_DYNAMIC,p,0,1,bullet,1);if(!gpb_capsule(w,b,{0,0},.3f,.8f,friction,player).id)std::abort();return b;
}
static GPBState state(GPBWorld*w,uint64_t id){GPBState s{};if(!gpb_state(w,id,&s))std::abort();return s;}
static void steps(GPBWorld*w,int n){for(int i=0;i<n;++i)gpb_step(w);}
static void fixtures(){
 check("C ABI",gpb_c_abi_probe()!=0);
 {auto w=world();auto b=box(w.get(),GPB_STATIC,{0,-.25f},{10,.25f});auto c=capsule(w.get(),{0,3});steps(w.get(),180);auto s=state(w.get(),c);GPBContact contacts[16];int n=gpb_contacts(w.get(),c,contacts,16);bool grounded=false;
 for(int i=0;i<std::min(n,16);++i)grounded|=contacts[i].hit.body==b&&contacts[i].hit.normal.z>.9f&&contacts[i].separation>-.05f;
 check("gravity static contact ground",grounded&&std::abs(s.position.z-.8f)<.05f);
 check("explicit ground contract",gpb_ground(w.get(),c,.7f,.01f).body==b);
 check("correction lifecycle",gpb_correct(w.get(),c,{0,2},0,{0,0})&&std::abs(state(w.get(),c).position.z-2)<.0001f&&std::abs(state(w.get(),c).displacement.z)<.0001f);
 steps(w.get(),120);s=state(w.get(),c);
 float lo=s.position.z,hi=lo;for(int i=0;i<3600;++i){gpb_step(w.get());float z=state(w.get(),c).position.z;lo=std::min(lo,z);hi=std::max(hi,z);}
 std::cout<<"REST_DRIFT_M,"<<hi-lo<<"\n";check("60s rest stability",hi-lo<.02f);
 gpb_velocity(w.get(),c,{0,5});steps(w.get(),15);check("jump intent",state(w.get(),c).position.z>1.3f&&!gpb_ground(w.get(),c,.7f,.01f).hit);steps(w.get(),120);check("landing",std::abs(state(w.get(),c).position.z-.8f)<.05f);
 gpb_velocity(w.get(),c,{4,0});steps(w.get(),60);std::cout<<"FRICTION_END_SPEED,"<<state(w.get(),c).velocity.x<<"\n";check("friction deceleration",std::abs(state(w.get(),c).velocity.x)<1.0f);
 auto ray=gpb_ray(w.get(),{0,2},{0,-4},all,c);check("ray hit normal fraction",ray.hit&&ray.body==b&&std::abs(ray.fraction-.5f)<.01f&&ray.normal.z>.99f);
 check("category miss",!gpb_ray(w.get(),{0,2},{0,-4},{1,8},0).hit);
 }
 {auto w=world(0);auto wall=box(w.get(),GPB_STATIC,{3,0},{.05f,4});auto h=gpb_sweep(w.get(),{0,0},.3f,.8f,{10,0},all,0);check("fast capsule sweep",h.hit&&h.body==wall&&h.normal.x<-.9f&&std::abs(h.fraction-.265f)<.02f);
 auto c=capsule(w.get(),{0,0},0,1);gpb_velocity(w.get(),c,{100,0});steps(w.get(),6);auto s=state(w.get(),c);std::cout<<"CCD_X,"<<s.position.x<<"\n";check("bullet no tunneling",s.position.x<2.8f&&s.position.x>0);
 check("overlap positive",gpb_overlap(w.get(),{3,0},.3f,.8f,all,c,nullptr,0)>0);check("overlap negative",gpb_overlap(w.get(),{-3,0},.3f,.8f,all,c,nullptr,0)==0);
 }
 {auto w=world(0);box(w.get(),GPB_STATIC,{-.4f,0},{.05f,3});box(w.get(),GPB_STATIC,{.4f,0},{.05f,3});check("narrow passage clear",!gpb_sweep(w.get(),{0,-5},.3f,.8f,{0,10},all,0).hit);box(w.get(),GPB_STATIC,{.25f,0},{.03f,3});check("narrow passage blocked",gpb_sweep(w.get(),{0,-5},.3f,.8f,{0,10},all,0).hit);}
 {auto w=world(0);box(w.get(),GPB_STATIC,{0,0},{4,.1f},.5235988f);auto h=gpb_sweep(w.get(),{0,3},.3f,.8f,{0,-6},all,0);check("30 degree slope normal",h.hit&&std::abs(h.normal.x+.5f)<.03f&&std::abs(h.normal.z-.866f)<.03f);}
 {auto w=world();auto b=box(w.get(),GPB_STATIC,{0,0},{4,.1f},.5235988f,1);auto c=capsule(w.get(),{0,2},1);steps(w.get(),180);auto ground=gpb_ground(w.get(),c,.7f,.025f);
 check("physical slope support",ground.body==b&&std::abs(ground.normal.z-.866f)<.04f&&!gpb_ground(w.get(),c,.95f,.025f).hit);}
 {auto w=world(0);box(w.get(),GPB_STATIC,{-.4f,0},{.05f,3});box(w.get(),GPB_STATIC,{.4f,0},{.05f,3});auto c=capsule(w.get(),{0,-5},0,1);gpb_velocity(w.get(),c,{0,5});steps(w.get(),120);check("physical narrow pass",state(w.get(),c).position.z>4.5f);
 gpb_correct(w.get(),c,{0,-5},0,{0,5});box(w.get(),GPB_STATIC,{.25f,0},{.03f,3});steps(w.get(),120);check("physical narrow obstruction",state(w.get(),c).position.z<-3.3f);}

 {auto w=world();auto platform=box(w.get(),GPB_KINEMATIC,{0,0},{2,.25f});auto c=capsule(w.get(),{0,2});steps(w.get(),90);auto start=state(w.get(),c).position.x;gpb_velocity(w.get(),platform,{1,0});steps(w.get(),60);GPBContact cs[16];int n=gpb_contacts(w.get(),c,cs,16);bool support=false;for(int i=0;i<std::min(n,16);++i)support|=cs[i].hit.body==platform&&cs[i].hit.normal.z>.9f;
 std::cout<<"PLATFORM_CARRY_M,"<<state(w.get(),c).position.x-start<<"\n";check("kinematic platform contact carry",support&&state(w.get(),c).position.x-start>.2f);auto ray=gpb_ray(w.get(),{1,2},{0,-4},all,c);check("moving local anchor",ray.hit&&ray.body==platform&&std::abs(ray.local_anchor.x)<.1f);GPBVec anchor{};steps(w.get(),30);check("anchor follows moving body",gpb_world_anchor(w.get(),ray.shape,ray.local_anchor,&anchor)&&std::abs(anchor.x-ray.point.x-.5f)<.02f);}
 {auto w=world(0);auto a=box(w.get(),GPB_DYNAMIC,{-2,0},{.3f,.3f},0,0);auto b=box(w.get(),GPB_DYNAMIC,{0,0},{.3f,.3f},0,0);gpb_velocity(w.get(),a,{5,0});steps(w.get(),60);check("dynamic body transfers momentum",state(w.get(),b).position.x>.5f&&state(w.get(),a).position.x<state(w.get(),b).position.x);}
 {auto w=world();auto b=gpb_body(w.get(),GPB_STATIC,{0,0},0,0,0,1);auto r=gpb_segment(w.get(),b,{-2,0},{2,0},.6f,terrain);auto neighbor=gpb_segment(w.get(),b,{3,0},{5,0},.6f,terrain);auto c=capsule(w.get(),{0,2});steps(w.get(),120);check("segment support",std::abs(state(w.get(),c).position.z-.8f)<.05f);
 auto q=gpb_replace_segment(w.get(),r,{-2,-2},{2,-2});GPBVec oldAnchor{};check("revision stale rejection",q.id==r.id&&q.revision==2&&!gpb_valid(w.get(),r)&&!gpb_remove(w.get(),r)&&!gpb_world_anchor(w.get(),r,{0,0},&oldAnchor));
 check("neighbor unaffected",gpb_valid(w.get(),neighbor)&&gpb_ray(w.get(),{4,1},{0,-2},all,0).shape.id==neighbor.id);
 check("no old ray wall",!gpb_ray(w.get(),{0,.5f},{0,-1},all,c).hit);steps(w.get(),90);check("support falls onto replacement",std::abs(state(w.get(),c).position.z+1.2f)<.06f);
 check("remove revision",gpb_remove(w.get(),q)&&!gpb_valid(w.get(),q));steps(w.get(),30);check("removed support falls",state(w.get(),c).position.z<-1.5f);
 }
}
static double us(Clock::time_point t){return std::chrono::duration<double,std::micro>(Clock::now()-t).count();}
static void metrics(const char* kind,int count,int moving,int sample,std::vector<double>& v,GPBCounters c){
 std::sort(v.begin(),v.end());auto q=[&](double f){return v[(size_t)std::ceil(f*v.size())-1];};
 std::cout<<"METRIC,"<<kind<<","<<count<<","<<moving<<","<<sample<<","<<v.size()<<","<<q(.5)<<","<<q(.95)<<","<<q(.99)<<","<<c.bodies<<","<<c.shapes<<","<<c.contacts<<","<<c.bytes<<"\n";
}
static void benchmark(int count,int moving){
 auto w=world();std::vector<GPBRef> segs;uint64_t owner=0;
 for(int i=0;i<count;++i){if(i%64==0)owner=gpb_body(w.get(),GPB_STATIC,{float(i),0},0,0,0,1);
 float x=float(i%64);segs.push_back(gpb_segment(w.get(),owner,{x,0},{x+1,0},.6f,terrain));}
 std::vector<uint64_t> bodies;for(int i=0;i<moving;++i)bodies.push_back(capsule(w.get(),{float(i%90)+.5f,1.3f+float(i/90)*2},.1f));
 steps(w.get(),120);
 for(int sample=0;sample<3;++sample){std::vector<double> step,ray,sweep,over,update;
 for(int i=0;i<240;++i){
 for(auto b:bodies){auto s=state(w.get(),b);gpb_velocity(w.get(),b,{i%120<60?.25f:-.25f,s.velocity.z});}
 auto t=Clock::now();gpb_step(w.get());step.push_back(us(t));
 float x=float((i*37+sample*13)%count)+.5f;t=Clock::now();auto r=gpb_ray(w.get(),{x,3},{0,-4},all,0);ray.push_back(us(t));if(!r.hit)std::abort();
 t=Clock::now();auto h=gpb_sweep(w.get(),{x,3},.3f,.8f,{0,-4},all,0);sweep.push_back(us(t));if(!h.hit)std::abort();
 t=Clock::now();int n=gpb_overlap(w.get(),{x,0},.3f,.8f,all,0,nullptr,0);over.push_back(us(t));if(n<1)std::abort();
 int j=(i*17)%count;float a=float(j%64);t=Clock::now();auto ref=gpb_replace_segment(w.get(),segs[j],{a,0},{a+1,0});update.push_back(us(t));if(!ref.id)std::abort();segs[j]=ref;
 }
 auto c=gpb_counters(w.get());metrics("step",count,moving,sample,step,c);metrics("ray",count,moving,sample,ray,c);metrics("sweep",count,moving,sample,sweep,c);metrics("overlap",count,moving,sample,over,c);metrics("replace",count,moving,sample,update,c);
 }
}
int main(){std::cout<<std::fixed<<std::setprecision(6);fixtures();if(fails)return 1;
 std::cout<<"METRIC_HEADER,kind,segments,moving,sample,n,p50_us,p95_us,p99_us,bodies,shapes,contacts,solver_bytes\n";
 for(int n:{100,1000,10000})for(int b:{1,16,64})benchmark(n,b);
 std::cout<<"GP020B_COMPLETE\n";return 0;}
