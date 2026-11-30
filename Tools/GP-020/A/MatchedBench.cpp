// GP-020-A matched offline benchmark. No UE/AST acceptance claim.
#include "Physics2D/PWGv3Physics2D.h"
#include "PWGv3Box2D.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <array>
namespace P=PWGv3Physics2D;
using Clock=std::chrono::steady_clock;
static double Us(Clock::time_point t){return std::chrono::duration<double,std::micro>(Clock::now()-t).count();}
static void Need(bool b,const char* s){if(!b){std::fprintf(stderr,"FAIL %s\n",s);std::exit(2);}}
static double Q(std::vector<double> v,double p){std::sort(v.begin(),v.end());return v[size_t(p*(v.size()-1))];}
struct Input {size_t i;double time;};
static std::vector<Input> Inputs(size_t n,size_t moving,int round){
    std::vector<Input> v;uint32_t x=0x5EED1234u+unsigned(round);
    for(size_t j=0;j<640;++j){
        x=x*1664525u+1013904223u;
        size_t i=(j%4==0)?size_t(x%moving):size_t(x%n);
        x=x*1664525u+1013904223u;
        v.push_back({i,double(x%2000)/1000.});
    }
    return v;
}
static std::vector<P::Segment> Terrain(size_t n,size_t moving){
    std::vector<P::Segment> g;
    for(size_t i=0;i<n;++i){
        P::Segment s;s.key={i+1,1};s.a={double(i)*250.,0};s.b=s.a+P::V{180,0};
        if(i<moving){s.kind=P::BodyKind::Kinematic;s.velocity={i%2?10.:-10.,0};}
        g.push_back(s);
    }
    return g;
}
template<class T> void Profile(const char* label,size_t n,size_t moving,int round){
    T b;auto g=Terrain(n,moving);Need(b.Replace(1,g),"publish");
    const P::Capsule cap{30,86,.1};const P::Filter f{};
    auto inputs=Inputs(n,moving,round);
    std::vector<double> query,step;
    for(size_t j=0;j<inputs.size();++j){
        auto in=inputs[j];const auto& s=g[in.i];
        P::V pos=s.a+P::V{90,140}+s.velocity*in.time;
        auto t=Clock::now();auto hit=b.Sweep(pos,{0,-100},cap,f,in.time,0);double elapsed=Us(t);
        Need(hit.hit&&hit.key==s.key&&hit.normal.z>.999&&std::abs(hit.fraction-.539)<.004,"sweep oracle");
        if(j>=128)query.push_back(elapsed);
        P::MoveRequest r;r.center={pos.x,86.1};r.velocity={100,0};r.capsule=cap;r.time=in.time;r.dt=1./60.;
        r.previousSupport=s.key;r.allowGroundSnap=true;r.groundProbe=2;
        t=Clock::now();auto out=b.Move(r);elapsed=Us(t);
        Need(out.valid&&!out.initialOverlap&&!out.iterationLimit&&out.ground.hit&&out.ground.key==s.key,"move oracle");
        Need(std::abs(out.displacement.x-(100+s.velocity.x)/60.)<.25&&std::abs(out.center.z-86.1)<.25,"carry oracle");
        if(j>=128)step.push_back(elapsed);
        if(j%64==0){
            auto ray=b.Ray(pos,{0,-200},f,in.time);
            Need(ray.hit&&ray.key==s.key&&std::abs(ray.fraction-.7)<.001,"ray oracle");
            Need(b.Overlap({pos.x,85},cap,f,in.time).hit,"overlap oracle");
        }
    }
    const auto old=g.front().key;
    g.erase(g.begin());
    auto t=Clock::now();Need(b.Replace(2,g),"remove");double remove=Us(t);
    Need(!b.IsCurrent(old)&&b.IsCurrent({2,1}),"invalidation oracle");
    auto newSegment=Terrain(1,1).front();newSegment.key.revision=3;
    g.push_back(newSegment);
    t=Clock::now();Need(b.Replace(3,g),"reinsert");double replace=Us(t);
    Need(!b.IsCurrent(old)&&b.IsCurrent(newSegment.key),"fresh id oracle");
    std::printf("%s,%zu,%zu,%d,%zu,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n",
       label,n,moving,round,query.size(),Q(query,.5),Q(query,.95),Q(query,.99),
       Q(step,.5),Q(step,.95),Q(step,.99),remove,replace);
    std::fflush(stdout);
}
int main(){
    std::puts("backend,segments,moving,round,samples,sweep_p50_us,sweep_p95_us,sweep_p99_us,move_p50_us,move_p95_us,move_p99_us,remove_us,reinsert_us");
    const std::array<std::array<size_t,2>,5> profiles={{{100,1},{1000,1},{1000,16},{1000,64},{10000,64}}};
    for(int r=0;r<3;++r)for(auto p:profiles){
        // Alternate order to limit warm-cache/system drift bias.
        if(r%2==0){Profile<P::Kinematic>("K",p[0],p[1],r);Profile<P::Box2DQueries>("S",p[0],p[1],r);}
        else{Profile<P::Box2DQueries>("S",p[0],p[1],r);Profile<P::Kinematic>("K",p[0],p[1],r);}
    }
    std::puts("MATCHED_COMPLETE");
}
