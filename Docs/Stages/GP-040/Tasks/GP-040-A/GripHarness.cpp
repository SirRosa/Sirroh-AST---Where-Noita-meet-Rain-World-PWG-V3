#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <numeric>
using namespace d32;
namespace T=pwg::traversal;
int fails=0;
void check(bool ok,const char* name){std::cout<<(ok?"PASS ":"FAIL ")<<name<<std::endl;if(!ok)++fails;}
Command grip(uint64_t tick,Key support={1,1},XZ offset={0,-120},double force=180000,double error=100){
 Command c{};c.type=Command::Traversal;c.key={1,2};
 auto& n=c.traversal;n.support=support;n.localAnchor={0,0};
 auto& a=n.command;a.scope={1,1,2,1};a.action=1;a.tick=tick;a.receipt=1;a.profile=1;a.mode=T::DriveMode::Grip;
 a.support={T::Source::Body,1,1,1,1,.5};a.gripOffset={offset.x,offset.z};a.limits={800,force,error,12};return c;
}
int main(){
 for(int refresh:{1,2,4}){
  std::cout<<"refresh="<<refresh<<std::endl;
  World w(1,refresh);Key s{1,1},p{1,2};
  check(w.box(s,{0,300},{40,20},0)&&w.capsule(p,{0,180},20,45,80)&&w.setPawn(p)&&w.capture(),"setup");
  std::vector<DriveSample> samples;bool steps=true,budget=true;
  uint64_t hash=0;
  for(uint64_t t=1;t<=60;++t){
   steps &= w.step(t,{grip(t)},&samples)&&w.capture();
   float sum=0;for(auto& x:samples)sum+=std::abs(x.impulse);
   budget &= sum<=30.001f;
  }
  hash=w.stateHash();auto at=w.pose(p);
  check(steps,"60 grip steps/captures");check(budget,"SI impulse <= F/60");
  std::cout<<"hang z="<<at.p.z<<" vz="<<at.v.z<<std::endl;
  check(std::abs(at.p.z-180)<8,"stable static hang");
  bool replay=w.restore(30);for(uint64_t t=31;t<=60;++t)replay &= w.step(t,{grip(t)})&&w.capture();
  check(replay&&w.stateHash()==hash,"capture restore replay hash");
  auto remove=Command{Command::Remove,s};check(!w.step(61,{remove,grip(61)})&&w.tick()==60&&w.stateHash()==hash,"atomic remove+grip denial");
  check(w.step(61,{remove})&&!w.valid(s)&&w.pose(p).v.z<at.v.z,"release/remove gravity");
 }
 for(float supportMass:{40.f,160.f}){
  World w(1,4);Key s{1,1},p{1,2};
  check(w.box(s,{0,300},{40,20},supportMass,false)&&w.capsule(p,{0,180},20,45,80)&&w.setPawn(p),"dynamic setup");
  auto g=grip(1,s,{-40,-120});g.traversal.localAnchor={40,0};g.traversal.command.relativeVelocity={0,300};
  std::vector<DriveSample> samples;check(w.step(1,{g},&samples),"dynamic grip");
  auto a=w.pose(p),b=w.pose(s);const float momentum=80*a.v.x+supportMass*b.v.x;
  std::cout<<"mass="<<supportMass<<" px="<<momentum<<" omega="<<b.omega<<" pvz="<<a.v.z<<" svz="<<b.v.z<<std::endl;
  check(std::abs(momentum)<.1f,"horizontal momentum conservation");check(std::abs(b.omega)>.01f,"opposite support torque");
  check(std::abs(80*a.v.z+supportMass*b.v.z+(80+supportMass)*981.f/60)<3,"vertical momentum incl gravity");
 }
 for(bool cold:{false,true}){
  World w(1,4);Key s{1,1},p{1,2};
  check(w.box(s,{0,300},{40,20},0)&&w.capsule(p,{0,180},20,45,80)&&w.setPawn(p),"loss setup");
  auto g=grip(1,s,{0,-20},180000,1);
  Command drive{Command::Drive,p,900,{},{},true};Command jump{Command::Jump,p,700};
  std::vector<DriveSample> samples;
  check(w.step(1,{g,drive,jump},&samples,nullptr,cold),"GripLost tick accepted");
  float sum=0;for(auto& t:samples)sum+=std::abs(t.impulse);
  std::cout<<"loss cold="<<cold<<" impulse="<<sum<<" vx="<<w.pose(p).v.x<<std::endl;
  check(sum==0&&std::abs(w.pose(p).v.x)<.001f,"GripLost no secondary locomotion");
 }
 std::cout<<"FAILURES "<<fails<<std::endl;return fails?1:0;
}
