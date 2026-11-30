#include "adapter.h"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <bit>
#include <array>
using namespace d32;
static int fails=0;
static void gate(const char* label,bool pass){std::cout<<(pass?"PASS ":"FAIL ")<<label<<'\n';fails+=!pass;}
static bool near(float a,float b,float t=.01f){return std::abs(a-b)<=t;}
using Clock=std::chrono::steady_clock;
static double us(Clock::time_point t){return std::chrono::duration<double,std::micro>(Clock::now()-t).count();}
static void queries(){
    b2Vec2 p{0,0};auto a=b2MakeProxy(&p,1,.5f),b=b2MakeProxy(&p,1,.3f);
    b2Transform xa{{10,4},b2MakeRot(B2_PI*.5f)},xb{{10,7},b2Rot_identity};
    auto h=castPair(a,b,xa,xb,{0,-400});auto q=distancePoint(a,b,xa,xb);
    std::cout<<"query fraction="<<h.fraction<<" point="<<h.point.x<<','<<h.point.z<<" normal="<<h.normal.x<<','<<h.normal.z<<" distance_point="<<q.x<<','<<q.z<<'\n';
    gate("XZ cm/m and rotated relative-frame shape cast",h.hit&&near(h.point.x,1000,1)&&near(h.point.z,450,1)&&near(h.normal.z,1,.01f)&&near(h.fraction,.55f,.01f));
    gate("rotated distance result converted to world cm",near(q.x,1000,1)&&near(q.z,450,1));
}
static std::vector<Command> cmds(uint64_t f,Key pawn,Key wall,Key chunk){
    std::vector<Command> c{{Command::Drive,pawn,f<90?400.f:0.f}};
    if(f==30)c.push_back({Command::Remove,wall});
    if(f==75)c.push_back({Command::StaticBox,chunk,0,{800,35},{35,35}});
    return c;
}
static void support(){
    World w(11);Key floor{11,1},platform{11,2},pawn{11,3};
    bool ok=w.box(floor,{0,-50},{5000,50},0)&&w.box(platform,{0,20},{600,20},120)&&w.capsule(pawn,{0,120},30,80,80)&&w.setPawn(pawn);
    for(int f=1;f<=90;++f)ok&=w.step(f,{});
    auto ground=w.ground(pawn);auto p0=w.pose(pawn),s0=w.pose(platform);
    gate("actual dynamic support contact and point anchor",ok&&ground.support==platform&&near(ground.point.z,40,2)&&ground.nz>.99f&&ground.normalImpulse>0);
    float maxF=0,maxErr=0,minSupportV=0,maxRelative=0,peakLoad=0;bool allBound=true;std::vector<DriveSample> s;
    for(int f=91;f<=150;++f){
        ok&=w.step(f,{{Command::Drive,pawn,400}},&s);
        for(auto t:s){maxF=std::max(maxF,std::abs(t.impulse)*240);peakLoad=std::max(peakLoad,t.supportLoad);allBound&=t.support==platform&&std::abs(t.impulse)*240<=t.budget+.01f&&t.budget<=700.01f&&t.budget<=1.1f*t.supportLoad+.01f;}
        auto p=w.pose(pawn),q=w.pose(platform);
        maxErr=std::max(maxErr,std::abs(80*(p.v.x-p0.v.x)+120*(q.v.x-s0.v.x))*.01f);
        minSupportV=std::min(minSupportV,q.v.x);maxRelative=std::max(maxRelative,p.v.x-q.v.x);
    }
    std::cout<<"traction peakForce="<<maxF<<" load="<<peakLoad<<" momentum_residual="<<maxErr<<" support_v_cm="<<minSupportV<<" relative_v_cm="<<maxRelative<<'\n';
    gate("load-aware drive is reciprocal on actual dynamic support",ok&&allBound&&maxF>0&&maxErr<.05f&&minSupportV<-50&&maxRelative>350);
    gate("actual support point velocity provider",near(w.pointVelocity(platform,ground.point).x,w.pose(platform).v.x,.01f));
}
static void gait(){
    World w(12);Key floor{12,1},p{12,2};bool ok=w.box(floor,{0,-50},{10000,50},0)&&w.capsule(p,{0,80},30,80,80)&&w.setPawn(p);
    for(int i=1;i<=60;++i)ok&=w.step(i,{});
    for(int j=0;j<3;++j){
        float target=float(200+200*j);for(int i=1;i<=120;++i)ok&=w.step(60+j*120+i,{{Command::Drive,p,target}});
        std::cout<<"gait target="<<target<<" actual="<<w.pose(p).v.x<<'\n';
        gate("unopposed requested speed maintained",ok&&near(w.pose(p).v.x,target,2));
    }
    for(int i=421;i<=540;++i)ok&=w.step(i,{});gate("bounded ground brake stops after release",ok&&std::abs(w.pose(p).v.x)<1);
}
static void replay(){
    World w(21,4,4*1024*1024,120);Key floor{21,1},p{21,2},box{21,3},wall{21,4},anchor{21,5},rod{21,6},bob{21,7},j1{21,8},j2{21,9},falling{21,10},chunk{21,11};
    bool ok=w.box(floor,{0,-50},{5000,50},0)&&w.capsule(p,{0,80},30,80,80)&&w.box(box,{275,50},{45,50},100)&&w.box(wall,{350,150},{25,150},0)&&w.box(anchor,{1200,500},{5,5},0)&&w.box(rod,{1200,350},{4,150},3,false)&&w.box(bob,{1200,150},{45,50},80,false)&&w.hinge(j1,anchor,rod,{0,0},{0,150})&&w.hinge(j2,rod,bob,{0,-150},{0,50})&&w.box(falling,{2000,6500},{30,30},35)&&w.setPawn(p);
    // Initial pose is separated, no teleport after construction. Start actual drive and settle against wall.
    for(int i=1;i<=180;++i)ok&=w.step(i,{{Command::Drive,p,400}});
    auto initialEvents=w.confirm(180);uint64_t initial=w.stateHash();auto initialRev=w.rev();
    ok&=w.capture();gate("active world history capture and real two-joint assembly",ok&&w.historyCount()==1&&w.jointErrorCm(j1)<5&&w.jointErrorCm(j2)<5&&w.pose(box).p.x<=282.5f&&std::abs(w.pose(p).v.x)<15);
    auto before=w.stateHash();gate("duplicate frame / wrong epoch / reused ID rejected before mutation",!w.step(180,{})&&!w.box({21,99},{0,0},{10,10},0)&&!w.step(181,{{Command::StaticBox,{22,10},0,{0,0},{1,1}}})&&!w.step(181,{{Command::StaticBox,{21,3},0,{0,0},{1,1}}})&&w.stateHash()==before);
    std::array<uint64_t,120> expected{};std::array<Pose,120> poses{};std::vector<Event> events;
    auto commands=[&](int i){auto c=cmds(i,p,wall,chunk);return c;};
    for(int i=0;i<120;++i){ok&=w.step(181+i,commands(i));expected[i]=w.stateHash();poses[i]=w.pose(p);}
    auto expectedEvents=w.pendingEvents();auto finalPose=w.pose(box);gate("frame-indexed mutation and stable handles",ok&&!w.valid(wall)&&w.valid(chunk)&&w.bindingValid(chunk)&&finalPose.p.x>300&&w.rev()==initialRev+2);
    auto t=Clock::now();bool restored=w.restore(180);double restore=us(t);
    gate("restore sidecar identity / user data / revision",restored&&w.stateHash()==initial&&w.rev()==initialRev&&w.valid(wall)&&!w.valid(chunk)&&w.bindingValid(p)&&w.bindingValid(j2)&&w.bindingValid(wall));
    int mismatch=0;auto rt=Clock::now();
    for(int i=0;i<120;++i){ok&=w.step(181+i,commands(i));auto q=w.pose(p);if(w.stateHash()!=expected[i]||std::bit_cast<uint32_t>(q.p.x)!=std::bit_cast<uint32_t>(poses[i].p.x)||std::bit_cast<uint32_t>(q.v.x)!=std::bit_cast<uint32_t>(poses[i].v.x))++mismatch;}
    double replay=us(rt);auto replayEvents=w.pendingEvents();events=w.confirm(300);auto duplicate=w.confirm(300);
    std::cout<<"adapter replay mismatches="<<mismatch<<" snapshot_accounted_bytes="<<w.historyBytes()<<" restore_us="<<restore<<" replay_us="<<replay<<" initial_events="<<initialEvents.size()<<" confirmed_events="<<events.size()<<'\n';
    gate("adapter 120-frame replay identical with topology mutation",ok&&mismatch==0);
    gate("confirmed events exactly once and rollback cannot cross confirmation",!initialEvents.empty()&&!events.empty()&&events==expectedEvents&&events==replayEvents&&std::any_of(events.begin(),events.end(),[&](const Event& e){return e.a==floor.id&&e.b==falling.id;})&&duplicate.empty()&&!w.restore(180));
}
static void sizeCost(int refresh){
    constexpr size_t cap=3*1024*1024;World w(31,refresh,cap,120);uint64_t n=1;
    bool ok=w.box({31,n++},{0,-50},{30000,50},0);
    for(int i=0;i<96;++i){float x=-24000.f+i*500;Key a{31,n++},b{31,n++},j{31,n++};ok&=w.box(a,{x,350},{5,5},0)&&w.box(b,{x,150},{30,50},35,false)&&w.hinge(j,a,b,{0,0},{0,200});}
    std::vector<double> step,save;for(int f=1;f<=120;++f){auto t=Clock::now();ok&=w.step(f,{});step.push_back(us(t));t=Clock::now();ok&=w.capture();save.push_back(us(t));}
    std::sort(step.begin(),step.end());std::sort(save.begin(),save.end());size_t hist=w.historyBytes(),num=w.historyCount();uint64_t hash=w.stateHash();auto t=Clock::now();bool restore=w.restore(119);double restoreUs=us(t);ok&=w.step(120,{});
    std::cout<<"scale refresh="<<refresh<<" bodies=193 joints=96 native_bytes="<<w.nativeBytes()<<" history_bytes="<<hist<<" history_count="<<num<<" step_p50_us="<<step[60]<<" step_p95_us="<<step[113]<<" capture_p95_us="<<save[113]<<" restore_us="<<restoreUs<<'\n';
    gate("bounded history count and bytes, larger joint world replay",ok&&num>1&&num<120&&hist<=cap&&restore&&w.stateHash()==hash);
}
int main(){std::cout<<std::setprecision(9);queries();support();gait();replay();sizeCost(1);sizeCost(2);sizeCost(4);std::cout<<"RESULT failures="<<fails<<'\n';return fails?1:0;}
