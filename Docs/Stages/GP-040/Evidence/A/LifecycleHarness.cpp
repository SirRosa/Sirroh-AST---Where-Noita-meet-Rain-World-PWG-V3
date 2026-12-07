#include "Physics2D/GP020D32/Coordinator32.h"
#include <iostream>
using namespace d32;
namespace T=pwg::traversal;
int fails=0;
void check(bool ok,const char* n){std::cout<<(ok?"PASS ":"FAIL ")<<n<<std::endl;if(!ok)++fails;}
Input frame(Key p,Key support,uint64_t tick,uint64_t start,bool active=true){
 Input in{p,0,0,false}; AcceptedTraversalFrame f;auto& a=f.state;auto& t=a.ticket;auto& plan=t.plan;
 plan.scope={1,p.epoch,11,1};plan.sequence=7;plan.startTick=start;plan.expiresTick=start+100;plan.profile=1;
 auto role=T::Role::Support;plan.targets[unsigned(role)]={T::Source::Body,1,1,1,1,.5};plan.required.fill(T::bit(role));plan.grips.fill(T::bit(role));
 t.phase=T::Phase::Attached;t.lastTick=tick;t.active=active;t.held=active?T::bit(role):0;
 a.definition.id=1;a.definition.revision=1;a.definition.asset=2;a.definition.assetRevision=1;a.definition.profile=1;a.definition.length=10;
 a.definition.modes.fill(T::DriveMode::Grip);a.definition.supportRoles.fill(role);a.definition.limits.fill({800,180000,100,12});a.definition.gripOffsets.fill({0,-120});
 a.clip.scope=plan.scope;a.clip.action=7;a.clip.asset=2;a.clip.assetRevision=1;a.clip.section=1;a.clip.simTick=tick;a.clip.position=double(tick-start)/60;a.clip.length=10;a.clip.phase=active?T::ClipPhase::Playing:T::ClipPhase::Finished;
 if(active){NativeTraversalDrive n;n.support=support;n.command.scope=plan.scope;n.command.action=7;n.command.tick=tick;n.command.receipt=1;n.command.profile=1;n.command.mode=T::DriveMode::Grip;n.command.supportRole=role;n.command.support=plan.targets[unsigned(role)];n.command.gripOffset={0,-120};n.command.limits=a.definition.limits[0];f.drive=n;}
 in.traversal=f;return in;
}

struct Missing final:T::Provider{
 T::Evidence resolve(const T::Ref&,const T::View& v)const override{return {T::Availability::Unavailable,v.tick,v.receipt,{}};}
 T::Clearance clearance(const T::Plan&,T::Phase,uint8_t,const std::array<T::Anchor,T::RoleCount>&,const T::View& v)const override{return {T::Availability::Unavailable,v.tick,v.receipt};}
};
int main(){
 Key support{1,1},pawn{1,2};
 auto initial=frame(pawn,support,1,1);auto state=initial.traversal->state;
 auto clip=state.clip;clip.simTick=2;clip.position+=1./60;
 T::View view{state.ticket.plan.scope,2,state.ticket.plan.profile,1,true};
 Missing missing;
 auto result=T::advanceAction(state,view,state.ticket.phase,false,clip,missing,[](auto&&...){return false;});
 check(result.status==T::ActionStatus::AwaitAuthority&&result.next.suspended&&result.next.ticket.lastTick==2&&
       result.next.clip.simTick==2&&result.next.clip.phase==T::ClipPhase::Suspended&&
       result.next.clip.position==state.clip.position&&!result.next.ticket.held,"suspend captures exact frame without unaccepted pose");
 check(validAcceptedTraversal({result.next,{}},pawn,2),"suspended state accepted without motor");
 auto altered=frame(pawn,support,2,1);++altered.traversal->state.definition.revision;
 check(!continuesTraversal(state,altered.traversal->state),"definition cannot change within action");
 auto skip=frame(pawn,support,3,1);
 check(!continuesTraversal(state,skip.traversal->state),"tick gap denied");
 check(!continuesTraversal(result.next,skip.traversal->state),"suspended cannot resume without correction");
 for(bool ordinary:{false,true}){
  World w(1,4);
  check(w.box(support,{0,300},{40,20},0)&&w.capsule(pawn,{0,180},20,45,80)&&w.setPawn(pawn),"coordinator setup");
  Session sess(w,1,{pawn});Coordinator clock(sess,1,100);std::vector<Event> ev;
  check(clock.submit(100,initial)==SubmitResult::Accepted&&clock.advance(100,ev),"begin accepted by clock");
  if(ordinary)check(clock.submit(101,{pawn,800,700,true})==SubmitResult::Accepted,"ordinary command submitted");
  check(clock.advance(101,ev)&&clock.tick()==2&&clock.healthy(),"missing action interval does not deadlock authority");
  auto a=w.traversalAction(pawn);
  check(a&&!a->ticket.active&&!a->ticket.held&&a->clip.phase==T::ClipPhase::Finished&&a->ticket.lastTick==2,"terminal action retained");
  check(clock.lastUsed().size()==1&&clock.lastUsed()[0].missing==!ordinary&&!clock.lastUsed()[0].input.traversal&&
    clock.lastUsed()[0].input.targetX==0&&clock.lastUsed()[0].input.jump==0,"neutral base ledger, no fabricated input");
  Input record;check(sess.recordedInput(2,pawn,record)&&record.traversal&&!record.traversal->state.ticket.active,"terminal command journaled");
  check(clock.advance(102,ev)&&clock.healthy()&&!w.traversalAction(pawn),"ordinary next tick restored");
 }
 std::cout<<"FAILURES "<<fails<<std::endl;return fails?1:0;
}
