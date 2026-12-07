#include "Physics2D/GP020D32/Session32.h"
#include <iostream>
using namespace d32;
namespace T=pwg::traversal;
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
int main(){
 World w(1,4);std::vector<Key> keys;std::vector<Input> inputs;
 if(!w.box({1,1},{0,300},{40,20},0))return 1;
 for(uint64_t id=2;id<=9;++id){
  Key p{1,id};if(!w.capsule(p,{float(500*id),180},20,45,80)||!w.setPawn(p))return 2;
  keys.push_back(p);inputs.push_back({p,0,0,false});
 }
 Session s(w,1,keys);
 std::vector<Command> muts;
 for(uint64_t id=10;id<=57;++id){Command c;c.type=Command::StaticBox;c.key={1,id};c.p={float(100*id),-500};c.half={10,10};muts.push_back(c);}
 // One additional action command would produce 65 commands, over the native 64 limit.
 inputs[0]=frame(keys[0],{1,1},1,1);
 if(!validTraversalInput(inputs[0],1))return 5;
 auto h=s.hash();if(s.advance({1,1,s.rev(),inputs,muts})||!s.healthy()||s.tick()!=0||s.hash()!=h)return 3;
 inputs[0].traversal.reset();
 if(!s.advance({1,1,s.rev(),inputs,muts})||!s.healthy()||s.tick()!=1)return 4;
 std::cout<<"PASS capacity preflight denies 65 without mutation; 64 accepted"<<std::endl;
}
