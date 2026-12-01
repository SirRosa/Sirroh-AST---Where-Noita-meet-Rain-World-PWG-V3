#include "AuthorityReceipt32.h"
#include <iostream>
using namespace d32;using namespace d32::topology;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t id){return {9,id};}
int main(){
    World w(9,4,8*1024*1024,61);
    if(!w.chainSegment(k(1),{5100,0},{5000,0},{-5000,0},{-5100,0},.7f)||
       !w.capsule(k(2),{0,500},30,80,80)||!w.capsule(k(3),{800,85},30,80,80)||
       !w.box(k(4),{-400,550},{5,5},0,true,0,true)||
       !w.box(k(5),{-400,400},{4,150},3,false,0,true)||
       !w.box(k(6),{-400,150},{100.1f,100.125f},60,false,.25f)||
       !w.hinge(k(7),k(4),k(5),{0,0},{0,150})||!w.hinge(k(8),k(5),k(6),{0,-150},{0,100})||
       !w.setPawn(k(2))||!w.setPawn(k(3)))return 1;
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    Registry reg;reg.geometryRevision=1;reg.originId=1;reg.terrain={k(1)};reg.bodies={k(2),k(3),k(4),k(5),k(6)};
    reg.joints={k(7),k(8)};reg.groups={{4,Assembly::NativePendulum,{k(4),k(5),k(6)},{k(7),k(8)}}};
    reg.members={{256,1,k(2),0,{k(2),0,0,false},0},{257,1,k(3),0,{k(3),0,0,false},0}};
    auto seed=AuthorityReceipt::capture(clock,reg,256);
    check("actual authority registry and joint closure",seed&&seed->high==8&&seed->frame==0&&seed->revision==w.rev()&&seed->joints.size()==2);
    if(!seed)return 1;
    check("actual one-sided shape ghosts and direction exported",seed->segments[0].oneSided&&seed->segments[0].a.x==5000&&seed->segments[0].b.x==-5000&&seed->segments[0].ghostBefore.x==5100&&seed->segments[0].ghostAfter.x==-5100);
    auto deny=[&](const char* name,auto edit){auto r=reg;edit(r);auto hash=w.stateHash();check(name,!AuthorityReceipt::capture(clock,r,256)&&w.stateHash()==hash);};
    deny("whole native assembly cannot be silently omitted",[](auto& r){r.bodies.resize(2);r.joints.clear();r.groups.clear();});
    deny("same count duplicate key rejected",[](auto& r){r.bodies[4]=r.bodies[3];});
    deny("orphan group rejected",[](auto& r){r.groups.clear();});
    deny("unowned capsule rejected",[](auto& r){r.members.pop_back();});
    deny("wrong player generation rejected",[](auto& r){r.members[0].generation=0;});
    deny("wrong current input rejected",[](auto& r){r.members[0].last.targetX=100;});
    auto cold=FrozenDomain::fromAuthority(*seed);
    check("cold actual jointed receipt reconstruction",cold&&cold->binding(k(1))&&cold->binding(k(7))&&cold->binding(k(8)));
    std::vector<Event> ev;
    for(int i=0;i<60;++i){
        auto n=clock.nextNative();
        if(!clock.advance(n,ev)||!cold||!cold->step(i+1,{{k(2),0,0,false},{k(3),0,0,false}}))return 1;
    }
    auto now=AuthorityReceipt::capture(clock,reg,257);
    check("live authority tick and correct recipient",now&&now->frame==60&&now->ownPlayer==257&&now->nativeOrigin==500);
    check("one-sided ground actual support on authority",w.ground(k(3)).support==k(1)&&std::abs(w.pose(k(3)).p.z-80)<2);
    check("one-sided ground actual support on rebuilt domain",cold->contact(k(3),k(1)).points>0);
    b2RevoluteJoint_EnableMotor(w.nativeJoint(k(7)),true);
    check("unsupported active motor refused",!AuthorityReceipt::capture(clock,reg,256));
    b2RevoluteJoint_EnableMotor(w.nativeJoint(k(7)),false);
    auto n=clock.nextNative();if(clock.submit(n,{k(3),120,0,true})!=SubmitResult::Accepted||!clock.advance(n,ev))return 1;
    check("stale actual applied input refused",!AuthorityReceipt::capture(clock,reg,256));
    reg.members[1].last={k(3),120,0,true};reg.members[1].lastCommand=w.tick();
    check("actual ledger matches owner input",bool(AuthorityReceipt::capture(clock,reg,256)));
    std::cout<<"AUTHORITY_RECEIPT_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
