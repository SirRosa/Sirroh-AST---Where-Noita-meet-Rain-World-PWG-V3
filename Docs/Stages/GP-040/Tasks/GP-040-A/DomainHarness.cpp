#include "Physics2D/GP020Topology/JointedSeed32.h"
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
int main(){
 Key s{1,1},p{1,2},r{1,3};World w(1,4);
 check(w.box(s,{0,300},{40,20},0)&&w.capsule(p,{0,180},20,45,80)&&w.capsule(r,{500,180},20,45,80)&&w.setPawn(p)&&w.setPawn(r),"session setup");
 Session session(w,1,{p,r});bool ok=true;
 for(uint64_t t=1;t<=10;++t)ok &= session.advance({1,t,w.rev(),{frame(p,s,t,1),{r,0,0,false}},{}});
 check(ok,"session action history");
 auto hash=session.hash();check(session.correct(5,frame(p,s,5,1))&&session.hash()==hash,"session correction replay");
 Input recorded;check(session.recordedInput(5,p,recorded)&&recorded==frame(p,s,5,1),"journal retains accepted frame");
 check(session.advance({1,11,w.rev(),{frame(p,s,11,1,false),{r,0,0,false}},{} }),"explicit release");
 topology::Seed seed;seed.epoch=1;seed.frame=100;seed.revision=4;seed.geometryRevision=1;seed.originId=1;seed.high=4;seed.ownPlayer=11;seed.nativeOrigin=1000;
 seed.segments.push_back({{1,1},{-500,-500},{500,-500}});
 seed.bodies.push_back({{1,2},topology::Shape::StaticBox,{40,20},0,0,true,false,{{0,300},{},0,0}});
 seed.bodies.push_back({{1,3},topology::Shape::Capsule,{20,45},80,0,true,false,{{0,180},{},0,0}});
 seed.bodies.push_back({{1,4},topology::Shape::Capsule,{20,45},80,0,true,false,{{500,180},{},0,0}});
 seed.members.push_back({11,1,{1,3},0,{{1,3},0,0,false},0});seed.members.push_back({12,1,{1,4},0,{{1,4},0,0,false},0});
 auto domain=topology::FrozenDomain::fromAuthority(seed);check(bool(domain),"frozen seed at global 100");
 if(domain){p={1,3};s={1,2};r={1,4};check(domain->step(101,{frame(p,s,101,101),{r,0,0,false}}),"global 101 maps local 1");
 const auto a=domain->receipt().members[0].action;check(a&&a->ticket.lastTick==101,"receipt preserves global action tick");
 check(domain->step(102,{frame(p,s,102,101),{r,0,0,false}}),"second tick");auto h=domain->hash();
 check(domain->restore(101)&&domain->step(102,{frame(p,s,102,101),{r,0,0,false}})&&domain->hash()==h,"frozen restore replay");
 auto rebuilt=topology::FrozenDomain::fromAuthority(domain->receipt());check(bool(rebuilt),"reseed active receipt");
 if(rebuilt)check(rebuilt->step(103,{frame(p,s,103,101,false),{r,0,0,false}}),"release after reseed");
 }
 std::cout<<"FAILURES "<<fails<<std::endl;return fails?1:0;
}
