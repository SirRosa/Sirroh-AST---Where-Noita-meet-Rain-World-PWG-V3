#include "Physics2D/PWGv3Physics2D.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <iomanip>
using namespace PWGv3Physics2D;
static void Require(bool b,const char* name){if(!b){std::cerr<<"FAIL "<<name<<"\n";std::exit(1);}std::cout<<"PASS "<<name<<"\n";}
static Segment S(uint64_t id,V a,V b,uint64_t rev=1){Segment s;s.key={id,rev};s.a=a;s.b=b;return s;}
static bool Near(double a,double b,double e=.02){return std::abs(a-b)<=e;}
int main(){
    Kinematic k; Capsule c{30,90,.1}; Filter f;
    auto floor=S(1,{-1000,0},{1000,0}),wall=S(2,{250,0},{250,500});
    Require(k.Replace(1,{floor,wall}),"publish geometry");
    auto ray=k.Ray({0,200},{0,-400},f,0);
    Require(ray.hit&&ray.key.id==1&&Near(ray.fraction,.5)&&ray.normal.z>.99,"floor ray fraction normal");
    Require(!k.Ray({0,200},{-20,0},f,0).hit,"ray miss");
    Require(k.Overlap({0,80},c,f,0).hit&&!k.Overlap({0,90.1},c,f,0).hit,"overlap positive negative");
    auto h=k.Sweep({0,90.1},{10000,0},c,f,0,.016);
    Require(h.hit&&h.key.id==2&&Near(h.fraction,.02199,.00001)&&h.normal.x<-.99,"continuous fast wall");
    MoveRequest r;r.center={0,90.1};r.velocity={10000,0};r.capsule=c;r.dt=.05;r.allowGroundSnap=true;r.previousSupport={1,1};
    auto m=k.Move(r);Require(m.valid&&!m.initialOverlap&&!m.iterationLimit&&Near(m.center.x,219.9)&&m.ground.key.id==1,"fast move wall stop");
    r.center={0,90.1};r.velocity={375,0};r.dt=1./60;
    m=k.Move(r);Require(Near(m.velocity.x,375)&&Near(m.displacement.x,6.25)&&m.ground.hit,"native proposed velocity preserved");
    r.velocity={0,500};r.allowGroundSnap=false;
    m=k.Move(r);Require(m.center.z>98&&!m.ground.hit,"jump intent no snap");
    r.center={0,250};r.velocity={0,-5000};r.dt=.05;
    m=k.Move(r);Require(Near(m.center.z,90.1)&&m.ground.hit&&Near(m.velocity.z,0),"continuous landing");
    auto slope=S(3,{-200,0},{200,200},2);
    Require(k.Replace(2,{slope}),"publish slope");
    h=k.Sweep({0,300},{0,-400},c,f,0,0);
    Require(h.hit&&Near(h.normal.x,-.4472136)&&Near(h.normal.z,.894427),"slope normal");
    r.center={0,300-400*h.fraction};r.velocity={100,0};r.dt=.05;r.allowGroundSnap=true;r.previousSupport={3,2};
    m=k.Move(r);Require(m.ground.hit&&m.center.x>4.9&&m.center.z>r.center.z+2.4&&!m.iterationLimit,"slope walking");
    auto left=S(4,{-31,0},{-31,500},3),right=S(5,{31,0},{31,500},3);
    Require(k.Replace(3,{left,right}),"narrow geometry");
    Require(!k.Sweep({0,100},{0,200},c,f,0,.05).hit,"pass width 62");
    right.b.x=right.a.x=28;right.key.revision=4;
    Require(k.Replace(4,{left,right})&&k.Overlap({0,100},c,f,0).hit,"blocked narrow width 59");
    Require(!k.IsCurrent({5,3})&&k.IsCurrent({4,3}),"local handle invalidation");
    auto platform=S(6,{-100,0},{100,0},5);platform.kind=BodyKind::Kinematic;platform.velocity={50,20};
    Require(k.Replace(5,{platform}),"moving support publish");
    r.center={0,90.1};r.velocity={0,0};r.dt=.05;r.time=0;r.allowGroundSnap=true;r.previousSupport={6,5};
    m=k.Move(r);Require(Near(m.center.x,2.5)&&Near(m.center.z,91.1)&&m.ground.hit,"moving support carry");
    auto altered=platform;altered.a.x=-200;
    Require(!k.Replace(6,{altered})&&k.IsCurrent({6,5}),"reject changed unchanged revision");
    Require(k.Replace(6,{})&&!k.IsCurrent({6,5})&&!k.Ray({0,200},{0,-400},f,0).hit,"remove support no ghost");
    Require(!k.Replace(7,{platform}),"reject ABA reinsert");
    platform.key.revision=7;Require(k.Replace(7,{platform})&&!k.IsCurrent({6,5})&&k.IsCurrent({6,7}),"reinsert fresh revision");
    // Pure collision workloads, not runtime/frame-time benchmarks.
    for(int count:{100,1000,10000}){
        std::vector<Segment> many;for(int i=0;i<count;i++)many.push_back(S(uint64_t(i+1),{double(i)*120,0},{double(i)*120+100,0}));
        Kinematic bench;Require(bench.Replace(1,std::move(many)),"benchmark publish");
        std::vector<double> us;unsigned hits=0;
        for(int i=0;i<3300;i++){
            double x=double((i*37)%count)*120+50;
            auto t=std::chrono::steady_clock::now();
            auto q=bench.Sweep({x,200},{0,-200},c,f,0,.016);
            auto end=std::chrono::steady_clock::now();
            if(q.hit)hits++;
            if(i>=300)us.push_back(std::chrono::duration<double,std::micro>(end-t).count());
        }
        std::sort(us.begin(),us.end());
        Require(hits==3300,"benchmark hit oracle");
        std::cout<<std::fixed<<std::setprecision(3)<<"SWEEP n="<<count<<" samples="<<us.size()<<" p50_us="<<us[1500]<<" p95_us="<<us[2850]<<" p99_us="<<us[2970]<<"\n";
    }
}
