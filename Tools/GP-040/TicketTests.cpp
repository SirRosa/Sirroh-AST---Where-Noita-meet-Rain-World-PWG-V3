#include "Traversal/TargetTicket.h"
#include <iostream>
#include <cstdlib>
#include <limits>
using namespace pwg::traversal;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);}}while(false)
struct Fixture final:Provider {
    std::array<Availability,4> status{Availability::Valid,Availability::Valid,Availability::Valid,Availability::Valid};
    bool wrongTick=false,wrongReceipt=false,nan=false;
    Availability path=Availability::Valid;
    mutable int calls=0;
    Evidence resolve(const Ref& r,const View& v)const override{
        ++calls;Anchor a;a.x=double(r.feature);a.vx=double(v.tick);
        if(nan)a.x=std::numeric_limits<double>::quiet_NaN();
        return {status.at(size_t(r.feature-1)),v.tick+(wrongTick?1:0),v.receipt+(wrongReceipt?1:0),a};
    }
    Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,4>&,const View& v)const override{
        return {path,v.tick,v.receipt};
    }
};
static Plan plan(){
    Plan p;p.scope={1,2,3,4};p.sequence=5;p.startTick=10;p.expiresTick=30;p.profile=6;
    for(unsigned i=0;i<4;++i)p.targets[i]={Source::Terrain,7,8,i+1,9};
    p.required={5,1,6,4};p.grips={0,1,2,0};return p;
}
static View view(uint64_t t=10){return {plan().scope,t,6,100+t,true};}
int main(){
    Fixture f;auto p=plan();auto b=begin(p,view(),f);
    CHECK(b.outcome==Outcome::Proceed&&b.next.active&&b.resolved==7);
    CHECK(f.calls==3);CHECK(b.anchors[0].vx==10);
    auto attached=advance(b.next,view(11),Phase::Attached,false,f);
    CHECK(attached.outcome==Outcome::Proceed&&attached.next.held==1);
    auto state=attached.next;
    for(auto invalid:{Availability::Removed,Availability::Stale,Availability::Invalid}){
        f.status[0]=invalid;
        auto d=advance(state,view(12),Phase::Attached,false,f);
        CHECK(d.outcome==Outcome::Abort&&!d.next.active&&d.release==1&&d.resolved==0);
        CHECK(d.event.kind==EventKind::ReleaseAbort);
        CHECK(advance(d.next,view(13),Phase::Attached,false,f).event.kind==EventKind::None);
        auto replay=advance(state,view(12),Phase::Attached,false,f);
        CHECK(replay.event==d.event); // dispatch once after confirmation, not once per replay
    }
    f.status[0]=Availability::Unavailable;
    auto wait=advance(state,view(12),Phase::Attached,false,f);
    CHECK(wait.outcome==Outcome::AwaitView&&wait.next.active&&wait.resolved==0&&wait.release==0);
    CHECK(wait.event.kind==EventKind::None&&wait.next.phase==Phase::Attached);
    f.status[0]=Availability::Valid;
    CHECK(advance(wait.next,view(13),Phase::Attached,false,f).outcome==Outcome::Proceed);
    CHECK(advance(state,view(13),Phase::Attached,false,f).reason==Reason::TickGap);
    // Removed future target cannot partially publish a valid front target.
    f.status[2]=Availability::Removed;
    auto denied=begin(p,view(),f);CHECK(denied.outcome==Outcome::Abort&&!denied.next.active&&denied.resolved==0);
    f.status[2]=Availability::Valid;f.status[3]=Availability::Removed;
    CHECK(begin(p,view(),f).outcome==Outcome::Proceed); // unused role does not cancel
    f.status[3]=Availability::Valid;
    f.wrongTick=true;CHECK(advance(state,view(12),Phase::Attached,false,f).outcome==Outcome::AwaitView);
    f.wrongTick=false;f.wrongReceipt=true;CHECK(begin(p,view(),f).outcome==Outcome::AwaitView);
    f.wrongReceipt=false;f.nan=true;CHECK(begin(p,view(),f).reason==Reason::InvalidEvidence);f.nan=false;
    f.path=Availability::Unavailable;CHECK(begin(p,view(),f).outcome==Outcome::AwaitView);
    f.path=Availability::Removed;CHECK(begin(p,view(),f).outcome==Outcome::Abort);f.path=Availability::Valid;
    auto bad=view(12);bad.scope.pawnEpoch++;
    CHECK(advance(state,bad,Phase::Attached,false,f).reason==Reason::Identity);
    bad=view(12);bad.scope.domainEpoch++;CHECK(advance(state,bad,Phase::Attached,false,f).reason==Reason::Identity);
    bad=view(12);bad.profile++;CHECK(advance(state,bad,Phase::Attached,false,f).reason==Reason::Profile);
    bad=view(12);bad.coherent=false;CHECK(advance(state,bad,Phase::Attached,false,f).outcome==Outcome::AwaitView);
    CHECK(advance(state,view(11),Phase::Attached,false,f).outcome==Outcome::Ignored);
    CHECK(advance(state,view(12),Phase::Approach,false,f).outcome==Outcome::InvalidCommand);
    CHECK(advance(state,view(12),Phase::Recovery,false,f).outcome==Outcome::InvalidCommand);
    CHECK(advance(state,view(12),Phase::Attached,true,f).outcome==Outcome::InvalidCommand);
    auto transfer=advance(state,view(12),Phase::Transfer,false,f);
    CHECK(transfer.outcome==Outcome::Proceed&&transfer.release==1&&transfer.next.held==2);
    auto end=advance(transfer.next,view(13),Phase::Recovery,true,f);
    CHECK(end.outcome==Outcome::Complete&&end.release==2&&!end.next.active&&end.resolved==0);
    CHECK(end.event.kind==EventKind::ReleaseComplete);
    CHECK(advance(state,view(30),Phase::Attached,false,f).reason==Reason::Expired);
    // Explicit old view is usable on replay; no global latest-revision check in policy.
    CHECK(advance(state,view(12),Phase::Attached,false,f).outcome==Outcome::Proceed);
    p.targets[0].bundle=0;CHECK(begin(p,view(),f).outcome==Outcome::InvalidCommand);
    p=plan();p.grips[0]=8;CHECK(!p.valid());
    p=plan();p.startTick=UINT64_MAX;p.expiresTick=UINT64_MAX;CHECK(!p.valid());
    // Known removal dominates unavailable in either role order, no usable partial target set.
    p=plan();p.required[1]=5;
    for(int swap=0;swap<2;++swap){
        f.status[0]=swap?Availability::Removed:Availability::Unavailable;
        f.status[2]=swap?Availability::Unavailable:Availability::Removed;
        State s=state;s.plan=p;
        auto d=advance(s,view(12),Phase::Attached,false,f);
        CHECK(d.outcome==Outcome::Abort&&d.reason==Reason::Removed&&d.resolved==0);
    }
    std::cout<<"PASS "<<checks<<" checks\n";
}
