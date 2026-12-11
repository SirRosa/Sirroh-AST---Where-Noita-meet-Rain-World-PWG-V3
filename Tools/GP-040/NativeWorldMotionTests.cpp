// Native historical microstep sweep, actual pinned Box2D, no UE/AST mock claim.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <cstdlib>
namespace D=d32;using namespace pwg::traversal;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
static int checks=0;
D::Command drive(D::World& w,D::Key pawn,D::Key body,uint64_t tick,const ActionState* old=nullptr,double velocity=0){
    constexpr auto front=bit(Role::Front);
    const Scope scope{17,9,1,1};
    Plan p;p.scope=scope;p.sequence=1;p.startTick=1;p.expiresTick=90;p.profile=6;
    p.targets[0]={Source::Body,body.id,body.epoch,1,1,1.};p.required={front,front,0,0};p.grips={0,front,0,0};
    ActionDefinition def;def.id=189;def.revision=10;def.asset=94;def.assetRevision=11;def.profile=6;def.length=1;
    def.velocitySpace=RootVelocitySpace::World;
    def.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};def.supportRoles.fill(Role::Front);
    def.gripOffsets[0]={60,-60};def.gripOffsets[1]={60,-60};
    def.limits[0]={600.,235440.,20.,12.};def.limits[1]=def.limits[0];
    const auto phase=old?Phase::Attached:Phase::Approach;
    const auto clip=ClipSample{scope,1,94,11,1,0,tick,double(tick-1)/60.,1.,1.,0.,ClipPhase::Playing};
    ActionState state{{p,phase,tick,old?front:uint8_t(0),true},def,clip,false};
    const auto local=D::XZ{45,100};
    const auto b=w.nativeBody(body);
    const auto point=b2Body_GetWorldPoint(b,D::meters(local));
    const auto speed=b2Body_GetWorldPointVelocity(b,point);
    const auto rotation=b2Body_GetRotation(b);
    DriveCommand d;d.scope=scope;d.action=1;d.tick=tick;d.receipt=1;d.profile=6;
    d.mode=def.modes[unsigned(phase)];d.supportRole=Role::Front;d.support=p.targets[0];
    d.anchor={point.x*100.,point.y*100.,-rotation.s,rotation.c,speed.x*100.,speed.y*100.};
    d.limits=def.limits[unsigned(phase)];d.gripOffset=def.gripOffsets[unsigned(phase)];d.relativeVelocity={velocity,0};
    D::Command c;c.type=D::Command::Traversal;c.key=pawn;c.domainTick=tick;c.action=state;c.traversal={d,body,local};
    CHECK(D::validAcceptedTraversal({state,c.traversal},pawn,tick));return c;
}
int main(){
    for(int dense:{0,1})for(float mass:{40.f,160.f}){
        D::Key p{9,1},q{9,2},support{9,3},other{9,4};
        D::World world(9);
        CHECK(world.capsule(p,{105,140},30,86,80)&&world.capsule(q,{800,200},30,86,80));
        CHECK(world.box(support,{0,100},{45,100},mass,false,.25f)&&world.box(other,{-800,200},{45,100},160,false,.25f));
        CHECK(world.setPawn(p)&&world.setPawn(q));
        CHECK(world.initialMotion(support,{50,0},0,.1f));
        if(dense)for(uint64_t i=0;i<512;++i){
            const float x=-1200.f+float(i%32)*70.f,z=1000.f+float(i/32)*70.f;
            CHECK(world.segment({9,5+i},{x,z},{x+40.f,z}));
        }
        CHECK(world.capture());
        std::vector<D::DriveSample> samples;
        auto c=drive(world,p,support,1);
        CHECK(world.step(1,{c},&samples));
        CHECK(world.traversalAction(p)&&world.traversalAction(p)->ticket.active&&!world.traversalGripLost(p));
        CHECK(world.pose(support).v.x<50.f);
        CHECK(std::abs(world.pose(support).omega-.1f)>1.e-4);
        double total=0;for(const auto& x:samples)if(x.pawn==p){CHECK(!x.gripLost);total+=x.impulse;}
        CHECK(total>0&&total<=235440./100./60.+.01);
        CHECK(world.capture());const auto before=*world.traversalAction(p);
        auto next=drive(world,p,support,2,&before);
        CHECK(world.step(2,{next},&samples));
        CHECK(world.traversalAction(p)&&world.traversalAction(p)->ticket.active);
        auto hash=world.stateHash();CHECK(world.restore(1));
        CHECK(world.step(2,{next},&samples)&&world.stateHash()==hash);
        CHECK(world.capture());
        auto release=D::abortTraversal(*world.traversalAction(p),3);
        D::Command stop;stop.type=D::Command::Traversal;stop.key=p;stop.domainTick=3;stop.action=release.state;
        CHECK(world.step(3,{stop},&samples));
        CHECK(world.traversalAction(p)&&!world.traversalAction(p)->ticket.active);
        CHECK(std::none_of(samples.begin(),samples.end(),[&](const auto& x){return x.pawn==p&&x.impulse>0;}));
        std::cout<<"dense="<<dense<<" mass="<<mass<<" actual rotation, reaction, replay, release PASS\n";
    }
    {
        D::Key p{9,1},q{9,2},support{9,3},blocker{9,4};
        D::World world(9);
        CHECK(world.capsule(p,{105,140},30,86,80)&&world.capsule(q,{800,200},30,86,80));
        CHECK(world.box(support,{0,100},{45,100},40,false,.25f));
        // A 1cm gap beside the capsule: intended positive 600cm/s over
        // the first 1/240s crosses the actual blocker in the frozen frame.
        CHECK(world.box(blocker,{146,140},{10,80},0,true,.25f));
        CHECK(world.setPawn(p)&&world.setPawn(q));CHECK(world.capture());
        std::vector<D::DriveSample> samples;
        auto c=drive(world,p,support,1,nullptr,600.);
        CHECK(world.step(1,{c},&samples));
        CHECK(world.traversalGripLost(p)&&world.traversalAction(p)&&!world.traversalAction(p)->ticket.active);
        CHECK(std::none_of(samples.begin(),samples.end(),[&](const auto& x){return x.pawn==p&&x.impulse>0;}));
        std::cout<<"actual blocker: deny before first impulse PASS\n";
    }
    for(int fault=0;fault<4;++fault){
        D::Key p{9,1},q{9,2},support{9,3},other{9,4};
        D::World world(9);
        CHECK(world.capsule(p,{105,140},30,86,80)&&world.capsule(q,{800,200},30,86,80));
        CHECK(world.box(support,{0,100},{45,100},40,false,.25f)&&world.box(other,{-800,200},{45,100},160,false,.25f));
        CHECK(world.setPawn(p)&&world.setPawn(q));
        CHECK(world.initialMotion(support,{50,0},0,.1f)&&world.capture());
        auto c=drive(world,p,support,1);
        // These are syntax-valid commands; none may obtain an impulse
        // using the wrong local point or a stale completed-frame witness.
        if(fault==0)c.traversal.localAnchor.x=-45.f;
        if(fault==1)c.traversal.command.anchor.x+=2.;
        if(fault==2)c.traversal.command.anchor.vx+=1.;
        if(fault==3){c.traversal.command.support.parameter=.5;c.action->ticket.plan.targets[0].parameter=.5;}
        CHECK(D::validAcceptedTraversal({*c.action,c.traversal},p,1));
        std::vector<D::DriveSample> samples;
        CHECK(world.step(1,{c},&samples));
        CHECK(world.traversalGripLost(p)&&world.traversalAction(p)&&!world.traversalAction(p)->ticket.active);
        CHECK(std::none_of(samples.begin(),samples.end(),[&](const auto& x){return x.pawn==p&&x.impulse>0;}));
    }
    std::cout<<"Wrong local endpoint/position/velocity/parameter: deny before first impulse PASS\n";
    std::cout<<"PASS "<<checks<<" native historical motor checks\n";
}
