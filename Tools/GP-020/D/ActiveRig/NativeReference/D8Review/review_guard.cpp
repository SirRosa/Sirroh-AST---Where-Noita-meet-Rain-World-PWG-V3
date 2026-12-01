// Changed-risk tests only: existing D8 clock/Session, accepted active candidate.
#include "RigBoundary32.h"
#include "AuthorityReceipt32.h"
#include <iostream>
using namespace d32;using namespace d32::p3;
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t x){return {9,x};}
static ActiveCommand action(const State& s){return {s.stamp,{{{.3f,140,12,100,2},{-.2f,140,12,100,2}}}};}
static void queuedRetirement(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{0,350},30,80,80)||
       !w.capsule(k(3),{600,80.3f},30,80,80)||!w.capsule(k(4),{-600,80.3f},30,80,80)||
       !w.setPawn(k(2))||!w.setPawn(k(3))||!w.setPawn(k(4))){check("fixture",false);return;}
    Session session(w,9,{k(2),k(3),k(4)});Coordinator clock(session,9,500);
    RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto s=rig.member();check("stable before transition",bool(s));if(!s)return;
    check("queued peer departure closes CP38",clock.queueRetire(k(4))&&!clock.topologyStable());
    const auto h=w.stateHash(),frame=w.tick(),rev=w.rev(),high=w.highWater(),hist=w.historyCount();auto prior=ev;
    check("entry refuses queued departure before mutation",!rig.enterRig(s->stamp,true,ev,false,EntryProfile::StandingFixture)&&!rig.member());
    check("queued denial preserves state",w.stateHash()==h&&w.tick()==frame&&w.rev()==rev&&w.highWater()==high&&w.historyCount()==hist&&ev==prior&&w.bindingValid(k(2)));
    check("normal clock retires peer once",clock.advance(clock.nextNative(),ev)&&!w.valid(k(4))&&clock.topologyStable());
    s=rig.member();check("entry after normal retirement",s&&rig.enterRig(s->stamp,true,ev,false,EntryProfile::StandingFixture));
    if(!rig.member())return;
    s=rig.member();ActiveSample sample{};
    // Only the remaining unrelated capsule is a Session member; the
    // legacy active candidate excludes the rig's own player from Session.
    // Generic membership retirement of the last member must be refused.
    const auto h2=w.stateHash();check("last capsule cannot retire leaving detached rig as unowned domain",!clock.queueRetire(k(3))&&w.stateHash()==h2);
    check("active single step with stable topology",rig.advanceActive(action(*s),true,ev,sample)&&w.tick()==frame+2&&session.confirmedTick()==w.tick());
}
static void activeRetirement(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{0,350},30,80,80)||
       !w.capsule(k(3),{600,80.3f},30,80,80)||!w.capsule(k(4),{-600,80.3f},30,80,80)||
       !w.setPawn(k(2))||!w.setPawn(k(3))||!w.setPawn(k(4))){check("fixture2",false);return;}
    Session session(w,9,{k(2),k(3),k(4)});Coordinator clock(session,9,500);
    RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;auto s=rig.member();
    if(!s||!rig.enterRig(s->stamp,true,ev,false,EntryProfile::StandingFixture)){check("active entry",false);return;}
    s=rig.member();if(!s){check("active member",false);return;}
    check("queue independent peer retirement",clock.queueRetire(k(4))&&!clock.topologyStable());
    ActiveSample sample{};sample.reactionError=123;
    const auto h=w.stateHash(),tick=w.tick(),rev=w.rev(),high=w.highWater(),hist=w.historyCount();auto old=ev;
    check("active and recover deny pending departure",!rig.advanceActive(action(*s),true,ev,sample)&&!rig.recoverCapsule(s->stamp,true,.1,ev));
    check("both deny before impulses/allocations/events",w.stateHash()==h&&w.tick()==tick&&w.rev()==rev&&w.highWater()==high&&w.historyCount()==hist&&ev==old&&sample.reactionError==123);
    check("normal clock completes retirement",clock.advance(clock.nextNative(),ev)&&!w.valid(k(4))&&clock.topologyStable());
    s=rig.member();check("active still denies unconfirmed tick",s&&!rig.advanceActive(action(*s),true,ev,sample));
    session.confirm(w.tick());s=rig.member();
    check("active resumes after explicit confirm",s&&rig.advanceActive(action(*s),true,ev,sample)&&w.tick()==tick+2&&session.confirmedTick()==w.tick());
}
int main(){queuedRetirement();activeRetirement();std::cout<<"RIG_D8_GUARD_RESULT "<<total-failed<<"/"<<total<<"\n";return failed?1:0;}
