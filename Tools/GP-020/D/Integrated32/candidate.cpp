#include "Session32.h"
#include <iostream>
#include <iomanip>
#include <array>
#include <bit>
using namespace d32;
static int fails=0;
static void gate(const char* label,bool pass){std::cout<<(pass?"PASS ":"FAIL ")<<label<<'\n';fails+=!pass;}
static bool near(float a,float b,float t=.01f){return std::abs(a-b)<=t;}
struct Scene{
    World w{1};Key floor{1,1},p{1,2},o{1,3},wall{1,4};uint64_t frame=0;bool ok=true;
    Scene(float mass,bool pinned,bool reverse=false){
        ok=w.box(floor,{0,-50},{5000,50},0,true,.4f)&&w.capsule(p,{0,140},30,80,80)&&w.setPawn(p);
        if(!reverse){ok&=w.box(o,{pinned?275.f:200.f,100},{45,100},mass,true,.25f);if(pinned)ok&=w.box(wall,{350,150},{25,150},0);}
        for(int i=0;i<60;++i)step(0,false);
    }
    // Reverse object must be created at setup but not integrated during settle; separate
    // scene below uses a 60-frame held input-free preparation through initial offset.
    PairContact contact{};float peakForce=0,peakSpeed=0,wallSep=0;int hit=-1;float dx30=0,minV=0;
    void step(float x,bool active=true){
        std::vector<DriveSample> s;std::vector<PairSample> ps;
        if(w.valid(o))ps.push_back({p,o});if(w.valid(wall))ps.push_back({o,wall});
        ok&=w.step(++frame,{{Command::Drive,p,x,{},{},active}},&s,&ps);
        for(auto t:s){peakForce=std::max(peakForce,std::abs(t.impulse)*240);ok&=std::abs(t.impulse)*240<=t.budget+.01f;}
        if(!ps.empty()){contact.impulse+=ps[0].contact.impulse;contact.minSepCm=std::min(contact.minSepCm,ps[0].contact.minSepCm);contact.points=std::max(contact.points,ps[0].contact.points);}
        if(ps.size()>1)wallSep=std::min(wallSep,ps[1].contact.minSepCm);
        if(w.valid(o)){auto v=w.pose(o).v;peakSpeed=std::max(peakSpeed,std::hypot(v.x,v.z));}
        minV=std::min(minV,w.pose(p).v.x);
    }
};
static float push(float m){
    Scene s(m,false);s.peakSpeed=0;s.contact={};float at=0;
    for(int i=0;i<180;++i){float prior=s.contact.impulse;s.step(i<120?400:0,i<120);
        if(s.hit<0&&s.contact.impulse-prior>.01f){s.hit=i;at=s.w.pose(s.o).p.x;}
        if(s.hit>=0&&i==s.hit+30)s.dx30=s.w.pose(s.o).p.x-at;
    }
    std::cout<<"free mass="<<m<<" hit="<<s.hit<<" dx30_cm="<<s.dx30<<" impulse="<<s.contact.impulse<<" min_sep_cm="<<s.contact.minSepCm<<" force="<<s.peakForce<<'\n';
    gate("exact light/heavy motion force penetration",s.ok&&s.hit>=0&&s.dx30>5&&s.contact.impulse>1&&s.peakForce<=701&&s.contact.minSepCm>=-2.5f);
    return s.dx30;
}
static void pinned(){
    Scene s(100,true);s.peakSpeed=0;s.contact={};float last=0;
    for(int i=0;i<180;++i){s.step(400);if(i>=150)last=std::max(last,std::abs(s.w.pose(s.p).v.x));}
    float edge=s.w.pose(s.o).p.x+45;
    auto c=s.w.pair(s.p,s.o);
    std::cout<<"pinned sep_cm="<<s.contact.minSepCm<<" wall_sep_cm="<<s.wallSep<<" edge_cm="<<edge<<" last_v_cm="<<last<<" peak_box_cm_s="<<s.peakSpeed<<" live="<<c.impulse<<" force="<<s.peakForce<<'\n';
    gate("exact pinned sustained contact no ejection",s.ok&&s.contact.impulse>1&&c.impulse>0&&last<15&&edge<=327.5f&&s.peakSpeed<200&&s.peakForce<=701&&s.contact.minSepCm>=-2.5f&&s.wallSep>=-2.5f);
}
static void reverse(){
    World w(2);Key f{2,1},p{2,2},o{2,3};
    bool ok=w.box(f,{0,-50},{5000,50},0,true,.4f)&&w.capsule(p,{0,140},30,80,80)&&w.setPawn(p);
    for(int i=1;i<=60;++i)ok&=w.step(i,{});
    Command spawn{Command::DynamicCircle,o,45,{220,140},{},true,{-500,0},120,0};float minV=0,imp=0,sep=0,force=0;std::vector<PairSample> ps{{p,o}};std::vector<DriveSample> ds;
    for(int i=61;i<=150;++i){ok&=w.step(i,i==61?std::vector<Command>{spawn}:std::vector<Command>{},&ds,&ps);minV=std::min(minV,w.pose(p).v.x);imp+=ps[0].contact.impulse;sep=std::min(sep,ps[0].contact.minSepCm);for(auto t:ds)force=std::max(force,std::abs(t.impulse)*240);}
    std::cout<<"reverse initial_x_cm="<<spawn.p.x<<" initial_v_cm="<<spawn.velocity.x<<" min_v_cm="<<minV<<" impulse="<<imp<<" min_sep_cm="<<sep<<" force="<<force<<'\n';
    gate("exact reverse impact response",ok&&w.valid(o)&&minV<-10&&imp>1&&sep>=-2.5f&&force<=701);
}
static void multiplayer(){
    World w(3);Key f{3,1},a{3,2},b{3,3},wall{3,4},chunk{3,5};
    bool ok=w.box(f,{0,-50},{5000,50},0,true,.4f)&&w.capsule(a,{-400,140},30,80,80)&&w.capsule(b,{400,140},30,80,80)&&w.box(wall,{1500,100},{25,100},0)&&w.setPawn(a)&&w.setPawn(b);
    Session s(w,3,{b,a});auto frame=[&](uint64_t i,float x,float y,float j=0){Frame f{3,i,s.rev(),{{b,y,0,true},{a,x,j,true}},{}};if(i==95)f.mutations.push_back({Command::Remove,wall});if(i==125)f.mutations.push_back({Command::StaticBox,chunk,0,{1600,25},{25,25}});return f;};
    for(int i=1;i<=60;++i)ok&=s.advance(frame(i,0,0));
    float vxA=0,vxB=0,maxY=0,minSep=0;bool badRejected=!s.advance({3,61,s.rev(),{{a,400,0,true}},{}});
    std::array<uint64_t,120> hashes{};auto before=w.pose(a);
    for(int i=61;i<=180;++i){ok&=s.advance(frame(i,i<105?400:0,i<105?-400:0,i==110?680:0));hashes[i-61]=s.hash();
        auto pa=w.pose(a),pb=w.pose(b);vxA=std::max(vxA,pa.v.x);vxB=std::min(vxB,pb.v.x);maxY=std::max(maxY,pa.p.z);minSep=std::min(minSep,w.freshPair(a,b));}
    auto finalHash=s.hash();auto events=w.pendingEvents();std::vector<uint64_t> replayHashes;bool same=s.correct(61,{a,400,0,true},&replayHashes);
    std::cout<<"multi max_v_a="<<vxA<<" min_v_b="<<vxB<<" jump_top_cm="<<maxY<<" separation_cm="<<minSep<<" tick="<<s.tick()<<" history_oldest="<<w.oldestFrame()<<" events="<<events.size()<<'\n';
    bool every=same&&replayHashes.size()==hashes.size()&&std::equal(replayHashes.begin(),replayHashes.end(),hashes.begin());
    gate("two simultaneous intents one frame, jump and collision",ok&&badRejected&&vxA>100&&vxB<-100&&maxY>200&&minSep>=-2.5f&&s.tick()==180);
    gate("whole-world replay after exact correction incl topology and event identity",every&&s.hash()==finalHash&&w.pendingEvents()==events&&!w.valid(wall)&&w.valid(chunk)&&w.bindingValid(a)&&w.bindingValid(b));
    std::vector<uint64_t> changedHashes;bool changed=s.correct(61,{a,-400,0,true},&changedHashes);auto changedHash=s.hash();auto ev=s.confirm(180);bool rejected=!s.correct(61,{a,0,0,false});bool dedup=s.confirm(180).empty();
    std::cout<<"correction changed="<<changed<<" hash_changed="<<(changedHash!=finalHash)<<" rejected_confirmed="<<rejected<<" dedup="<<dedup<<" replay_frames="<<replayHashes.size()<<'\n';
    gate("changed authorized command changes hash, confirmed replay rejected",changed&&changedHash!=finalHash&&changedHashes.size()==120&&changedHashes.front()!=hashes.front()&&rejected&&dedup);
}
static void rotating(){
    World w(4);Key f{4,1},support{4,2},p{4,3};bool ok=w.box(f,{0,-50},{5000,50},0)&&w.box(support,{0,20},{600,20},120,false)&&w.capsule(p,{0,120},30,80,80)&&w.setPawn(p);
    for(int i=1;i<=90;++i)ok&=w.step(i,{});
    auto g=w.ground(p);auto body=w.pose(support);auto at=w.pointVelocity(support,{g.point.x+100,g.point.z});auto center=w.pointVelocity(support,body.p);
    gate("support point sample with frame-aware provider",ok&&g.support==support&&near(at.z-center.z,body.omega*(g.point.x+100-body.p.x),.1f));
    // Free rod/payload assembly with noncolliding rod, physical payload, positive clearance.
    World v(5);Key floor{5,1},anchor{5,2},rod{5,3},bob{5,4},j1{5,5},j2{5,6};
    ok=v.box(floor,{0,-50},{5000,50},0)&&v.box(anchor,{0,550},{5,5},0,true,0,true)&&v.box(rod,{0,400},{4,150},3,false,0,true)&&v.box(bob,{0,150},{45,100},80,false)&&v.hinge(j1,anchor,rod,{0,0},{0,150})&&v.hinge(j2,rod,bob,{0,-150},{0,100})&&v.initialMotion(rod,{100,0})&&v.initialMotion(bob,{100,0});
    float err=0,clear=1000,angular=0,pointError=0;for(int i=1;i<=180;++i){ok&=v.step(i,{});err=std::max({err,v.jointErrorCm(j1),v.jointErrorCm(j2)});auto p=v.pose(bob);clear=std::min(clear,p.p.z-100);auto r=v.pose(rod);angular=std::max(angular,std::abs(r.omega));auto centerV=v.pointVelocity(rod,r.p),offsetV=v.pointVelocity(rod,{r.p.x+100,r.p.z});pointError=std::max(pointError,std::abs(offsetV.z-centerV.z-100*r.omega));}
    std::cout<<"two-joint err_cm="<<err<<" clearance_cm="<<clear<<" omega="<<angular<<'\n';
    gate("two-joint physical pendulum derivative",ok&&err<=5&&clear>25&&angular>.01f&&pointError<.1f);
}
static void telemetry(){
    World w(9);Key f{9,1},p{9,2},b{9,3};bool ok=w.segment(f,{-500,0},{500,0})&&w.capsule(p,{0,80},30,80,80)&&w.box(b,{250,50},{45,50},35)&&w.setPawn(p);Session sess(w,9,{p});
    std::vector<DriveSample> d;std::vector<PairSample> q{{p,f},{p,b},{b,f}};float sep=0,force=0,imp=0,speed=0;for(int i=1;i<=120;++i){ok&=sess.advance({9,uint64_t(i),sess.rev(),{{p,400,0,true}},{}},&d,&q);ok&=d.size()==4;for(auto a:d)force=std::max(force,std::abs(a.impulse)*240);for(auto a:q){sep=std::min(sep,a.contact.minSepCm);speed=std::max(speed,a.peakSpeedB);}imp+=q[1].contact.impulse;}
    std::cout<<"session telemetry force="<<force<<" sep_cm="<<sep<<" impulse="<<imp<<" speed_cmps="<<speed<<"\n";gate("common session reports microstep force pair and peak speed",ok&&force>0&&force<=701&&imp>1&&sep>=-2.5f&&speed>1);
}
static void movingSupport(){
    World w(12);Key floor{12,1},platform{12,2},p{12,3};
    bool ok=w.box(floor,{0,-50},{5000,50},0)&&w.box(platform,{0,20},{600,20},120)&&w.capsule(p,{0,120},30,80,80)&&w.setPawn(p);
    for(int i=1;i<=90;++i)ok&=w.step(i,{});
    auto a0=w.pose(p),b0=w.pose(platform);float residual=0,peak=0,rel=0;std::vector<DriveSample> d;
    for(int i=91;i<=150;++i){ok&=w.step(i,{{Command::Drive,p,400}},&d);for(auto s:d){ok&=s.support==platform&&std::abs(s.impulse)*240<=s.budget+.01f&&s.budget<=700.01f;peak=std::max(peak,std::abs(s.impulse)*240);}auto a=w.pose(p),b=w.pose(platform);residual=std::max(residual,std::abs(80*(a.v.x-a0.v.x)+120*(b.v.x-b0.v.x))*.01f);rel=std::max(rel,a.v.x-b.v.x);}
    std::cout<<"integrated flat support residual="<<residual<<" peak="<<peak<<" rel="<<rel<<'\n';
    gate("integrated reciprocal loaded moving support",ok&&residual<.05f&&peak>0&&rel>350&&w.pose(platform).v.x<-50);
    World r(13);Key anchor{13,1},board{13,2},pawn{13,3},joint{13,4};
    ok=r.box(anchor,{0,500},{5,5},0,true,0,true)&&r.box(board,{0,500},{300,20},300,false)&&r.capsule(pawn,{0,600},30,80,80)&&r.hinge(joint,anchor,board,{0,0},{0,0})&&r.initialMotion(board,{0,0},0,.15f)&&r.setPawn(pawn);
    int supported=0;float omega=0,error=0,force=0;bool bound=true;
    for(int i=1;i<=45;++i){ok&=r.step(i,{{Command::Drive,pawn,100}},&d);auto g=r.ground(pawn);auto b=r.pose(board);if(g.support==board){++supported;omega=std::max(omega,std::abs(b.omega));auto c=r.pointVelocity(board,b.p);error=std::max(error,std::abs(g.pointVelocity.z-c.z-b.omega*(g.point.x-b.p.x)));}for(auto q:d){force=std::max(force,std::abs(q.impulse)*240);bound&=std::abs(q.impulse)*240<=q.budget+.01f;}}
    std::cout<<"rotating supported_frames="<<supported<<" omega="<<omega<<" point_error_cmps="<<error<<" force="<<force<<'\n';
    gate("integrated rotating support actual contact and bounded drive",ok&&supported>=10&&omega>.01f&&error<.1f&&force<=701&&bound);
}
static void coldPrediction(){
    // Actual quantized correction from MP03: 85.99 cm with 86 cm half-height.
    World w(14);Key floor{14,1},p{14,2},b{14,3};
    bool ok=w.segment(floor,{-500,0},{500,0})&&w.capsule(p,{0,85.99f},30,86,80)&&w.box(b,{76,50},{45,50},35)&&w.setPawn(p)&&w.seedJumpHeld(p,false);
    std::vector<DriveSample> d;std::vector<PairSample> q{{p,floor},{p,b}};
    ok&=w.step(1,{{Command::Drive,p,375}},&d,&q,true);
    auto pose=w.pose(p);float sep=std::min(q[0].contact.minSepCm,q[1].contact.minSepCm),peak=0;for(auto a:d)peak=std::max(peak,std::abs(a.impulse)*240);
    std::cout<<"cold correction z="<<pose.p.z<<" sep="<<sep<<" peak="<<peak<<" steps="<<d.size()<<'\n';
    gate("cold MP03 quantized contact accepts physical seed",ok&&d.size()==4&&sep>=-2.5f&&peak<=701&&w.ground(p).support==floor);
    World j(15);Key f{15,1},k{15,2};ok=j.segment(f,{-500,0},{500,0})&&j.capsule(k,{0,85.99f},30,86,80)&&j.setPawn(k)&&j.seedJumpHeld(k,false);
    ok&=j.step(1,{{Command::Jump,k,500}},nullptr,nullptr,true);
    auto v=j.pose(k);std::cout<<"cold jump vz="<<v.v.z<<" z="<<v.p.z<<'\n';
    gate("cold grounded jump after real microstep, no additional time",ok&&v.v.z>400&&v.v.z<=500&&v.p.z>85.99f&&v.p.z<95);
}
int main(){std::cout<<std::setprecision(9);auto a=push(35),b=push(100);gate("mass response",a>b+5);pinned();reverse();multiplayer();rotating();telemetry();movingSupport();coldPrediction();std::cout<<"RESULT failures="<<fails<<'\n';return fails?1:0;}
