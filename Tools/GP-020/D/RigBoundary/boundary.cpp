#include "RigBoundary32.h"
#include <iostream>
using namespace d32;using namespace d32::p3;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t x){return {9,x};}
static bool near(float a,float b,float eps=.02f){return std::abs(a-b)<=eps;}
int main(){
    World w(9,4,8*1024*1024,61);
    if(!w.segment(k(1),{-5000,0},{5000,0})||!w.capsule(k(2),{0,500},30,80,80)||
       !w.capsule(k(3),{800,85},30,80,80)||!w.circle(k(4),{180,85},40,40)||
       !w.initialMotion(k(2),{120,0})||!w.setPawn(k(2))||!w.setPawn(k(3)))return 1;
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    RigBoundary rig(clock,256,1,k(2));std::vector<Event> events;
    auto first=rig.member();if(!first)return 1;
    for(int f=0;f<3;++f)if(!clock.advance(clock.nextNative(),events))return 1;
    auto s=rig.member();if(!s)return 1;
    check("stale receipt rejected",!rig.enterRig(first->stamp,true,events));
    check("non-authority rejected",!rig.enterRig(s->stamp,false,events));
    const auto hash=w.stateHash();const auto history=w.historyCount();const auto tick=w.tick();const auto rev=w.rev();const auto pose=w.pose(k(2));const auto native=clock.nextNative();
    check("queued old input",clock.submit(native,{k(2),300,0,true})==SubmitResult::Accepted);
    check("queued unaffected peer",clock.submit(native,{k(3),100,0,true})==SubmitResult::Accepted);
    auto oldEvents=events;
    check("actual removal failure rolls back solver and registry",!rig.enterRig(s->stamp,true,events,true)&&w.stateHash()==hash&&w.rev()==rev&&w.tick()==tick&&w.historyCount()==history&&w.bindingValid(k(2))&&rig.member()==s&&events==oldEvents);
    check("old queued command survives rejected boundary",clock.submit(native,{k(2),300,0,true})==SubmitResult::Duplicate);
    check("entry at completed common tick",rig.enterRig(s->stamp,true,events)&&w.tick()==tick&&clock.nextNative()==native);
    auto r=rig.member();if(!r||r->owner!=Owner::Rig)return 1;
    check("one stable player, no old capsule, other player remains",r->stamp.player==256&&r->stamp.pawnGeneration==1&&r->stamp.sequence==1&&!w.valid(k(2))&&session.members()==std::vector<Key>{k(3)});
    check("actual joint closure and binding",w.bindingValid(r->joints[0])&&w.bindingValid(r->joints[1])&&w.jointErrorCm(r->joints[0])<.05f&&w.jointErrorCm(r->joints[1])<.05f);
    check("fresh keys after existing high",r->links[0]==k(5)&&r->joints[1]==k(9)&&r->high==9);
    auto m=rig.actual();auto mass=m?massState(*r,*m):std::nullopt;
    check("actual mass COM and velocity conserved",mass&&near(mass->mass,80)&&near(mass->center.x,pose.p.x)&&near(mass->center.z,pose.p.z)&&near(mass->velocity.x,pose.v.x)&&near(mass->velocity.z,pose.v.z));
    check("same-tick history barrier",w.historyCount()==1&&w.oldestFrame()==tick&&w.confirmedFrame()==tick&&session.confirmedTick()==tick&&!w.restore(tick-1));
    check("old command identity rejected",clock.submit(native,{k(2),300,0,true})==SubmitResult::Unknown);
    check("advance still uses original coordinator",clock.advance(native,events)&&clock.lastUsed().size()==1&&clock.lastUsed()[0].input.pawn==k(3)&&!clock.lastUsed()[0].missing);
    auto now=rig.member();if(!now)return 1;
    check("old recovery receipt rejected",!rig.recoverCapsule(r->stamp,true,.1,events));
    auto h2=w.stateHash();auto n2=w.historyCount();auto f2=w.tick();auto rev2=w.rev();
    check("recovery rollback actual native joints and body bindings",!rig.recoverCapsule(now->stamp,true,.1,events,true)&&w.stateHash()==h2&&w.historyCount()==n2&&w.tick()==f2&&w.rev()==rev2&&w.bindingValid(now->joints[0])&&rig.member()==now);
    auto actual=rig.actual();auto m2=actual?massState(*now,*actual):std::nullopt;
    check("actual recovery commit",rig.recoverCapsule(now->stamp,true,.1,events));
    auto cap=rig.member();if(!cap||cap->owner!=Owner::Capsule)return 1;
    const auto restored=w.pose(cap->capsule);
    check("recovered same identity new body only",cap->capsule==k(10)&&cap->stamp.sequence==2&&cap->stamp.player==256&&cap->stamp.pawnGeneration==1&&session.members()==std::vector<Key>{k(3),k(10)}&&!w.valid(now->links[0])&&!w.valid(now->joints[0]));
    check("recovered actual COM and velocity no relocation",m2&&near(restored.p.x,m2->center.x)&&near(restored.p.z,m2->center.z)&&near(restored.v.x,m2->velocity.x)&&near(restored.v.z,m2->velocity.z));
    check("no old history after recovery",w.oldestFrame()==f2&&w.historyCount()==1&&!session.correct(f2,{k(3),0,0,false}));
    std::vector<uint64_t> hashes;
    for(int i=0;i<20;++i){auto n=clock.nextNative();if(clock.submit(n,{cap->capsule,100,0,true})!=SubmitResult::Accepted||!clock.advance(n,events))return 1;hashes.push_back(w.stateHash());}
    std::vector<uint64_t> replay;
    check("existing session correction replays recovered owner",session.correct(f2+1,{cap->capsule,100,0,true},&replay)&&replay==hashes);
    check("all recovered native bindings intact",w.bindingValid(cap->capsule)&&w.bindingValid(k(3))&&w.bindingValid(k(4)));
    std::cout<<"RIG_BOUNDARY_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
