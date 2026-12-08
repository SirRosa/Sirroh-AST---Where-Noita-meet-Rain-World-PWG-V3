// CP90: standalone Box2D owner transaction/replay, synthetic admitted
// action definitions and roots. NOT original AST input, animation or MP.
// No UE Blueprint, NeoStack or blocked CP78 operation is involved.
#include "Physics2D/GP020D32/World32.h"
#include <iostream>
#include <cstdlib>
#include <cmath>
namespace D=d32;
using namespace pwg::traversal;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct FixtureProvider:Provider {
    Ref source,destination;
    Anchor from,to;
    Availability oldStatus=Availability::Valid,newStatus=Availability::Valid,pathStatus=Availability::Valid;
    Evidence resolve(const Ref& ref,const View& v)const override{
        if(D::sameRef(ref,source))return {oldStatus,v.tick,v.receipt,from};
        if(D::sameRef(ref,destination))return {newStatus,v.tick,v.receipt,to};
        return {Availability::Invalid,v.tick,v.receipt,{}};
    }
    Clearance clearance(const Plan&,Phase,uint8_t,const std::array<Anchor,RoleCount>&,const View& v)const override{
        return {pathStatus,v.tick,v.receipt};
    }
};
static D::Command command(D::World& w,D::Key pawn,D::Key support,const ActionStep& step,uint64_t nativeTick){
    CHECK(step.status==ActionStatus::Ready&&!step.recover&&step.drive.status==DriveStatus::Ready);
    const auto& d=step.drive.command;
    const auto body=w.nativeBody(support);
    CHECK(b2Body_IsValid(body));
    const auto anchor=D::cm(b2Body_GetLocalPoint(body,D::meters({float(d.anchor.x),float(d.anchor.z)})));
    D::AcceptedTraversalFrame accepted{step.next,D::NativeTraversalDrive{d,support,anchor}};
    CHECK(D::validAcceptedTraversal(accepted,pawn,step.next.ticket.lastTick));
    D::Command c;
    c.type=D::Command::Traversal;c.key=pawn;c.domainTick=step.next.ticket.lastTick;c.action=step.next;
    c.traversal=*accepted.drive;c.traversal.command.tick=nativeTick;
    return c;
}
struct Record {
    uint64_t hash=0;D::Pose pose;ActionState action;
};
static bool samePose(const D::Pose& a,const D::Pose& b){
    return a.p.x==b.p.x&&a.p.z==b.p.z&&a.v.x==b.v.x&&a.v.z==b.v.z&&a.angle==b.angle&&a.omega==b.omega;
}
int main(){
    for(uint64_t asset:{36ULL,38ULL})for(int side:{-1,1}){
        D::World world(9);
        D::Key bottom{9,1},top{9,2},pawn{9,3},other{9,4};
        const double x=side>0?-210.:210.,offset=side*52.321854;
        const double startZ=240.-77.519867,endZ=340.-77.519867;
        CHECK(world.box(bottom,{float(x-side*40),135},{40,105},0));
        CHECK(world.box(top,{float(x-side*40),295},{40,45},0));
        CHECK(world.capsule(pawn,{float(x+offset),float(startZ)},30,86,80)&&world.setPawn(pawn));
        CHECK(world.capsule(other,{float(-x-offset),126},30,86,80)&&world.setPawn(other));
        FixtureProvider provider;
        provider.source={Source::Terrain,1,1,1,1,side>0?0.:1.};
        provider.destination={Source::Terrain,1,1,2,1,side>0?0.:1.};
        provider.from={x,240,0,1,0,0};provider.to={x,340,0,1,0,0};
        const Scope scope{17,9,1,1};
        const uint64_t base=100;
        ActionDefinition prior;prior.id=94*2+uint64_t(side>0);prior.revision=11;prior.asset=94;prior.assetRevision=3;
        prior.profile=6;prior.length=1.1;prior.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};
        prior.supportRoles.fill(Role::Front);prior.limits[0]=prior.limits[1]={600,235440,20,12};
        prior.gripOffsets[1]={offset,-77.519867};
        Plan first;first.scope=scope;first.sequence=17;first.startTick=50;first.expiresTick=400;
        first.profile=6;first.targets[0]=provider.source;first.required={1,1,0,0};first.grips={0,1,0,0};
        ClipSample oldClip;oldClip.scope=scope;oldClip.action=17;oldClip.asset=94;oldClip.assetRevision=3;
        oldClip.section=1;oldClip.simTick=base;oldClip.position=prior.length;oldClip.length=prior.length;
        ActionState old;old.ticket={first,Phase::Attached,base,1,true};old.definition=prior;old.clip=oldClip;
        CHECK(world.seedTraversalAction(pawn,old,base)&&world.capture());
        const auto initialHash=world.stateHash();const auto initialPose=world.pose(pawn);
        auto def=prior;def.asset=asset;def.id=asset*2+uint64_t(side>0);def.revision=12;def.assetRevision=4;
        Plan hop=first;hop.sequence=19;hop.predecessor=17;hop.startTick=base+1;hop.expiresTick=401;
        hop.targets[0]=provider.destination;hop.targets[3]=provider.source;hop.required={9,1,0,0};
        auto clip=oldClip;clip.action=19;clip.asset=asset;clip.assetRevision=4;clip.position=.1;clip.simTick=base+1;
        View view{scope,base+1,6,1,true};
        CHECK(D::permitsBracedHopSuccessor(old,hop,def,base+1));
        auto begin=beginAction(hop,def,clip,view,provider);
        auto firstCommand=command(world,pawn,top,begin,1);
        // Entire batch must reject without changing physics or previous grip.
        auto invalid=firstCommand;invalid.action->ticket.plan.predecessor=18;
        CHECK(!world.step(1,{invalid}));CHECK(world.tick()==0&&world.stateHash()==initialHash);
        CHECK(D::sameAction(*world.traversalAction(pawn),old));
        CHECK(!world.step(1,{}));CHECK(!world.step(1,{firstCommand,firstCommand}));
        CHECK(world.tick()==0&&samePose(world.pose(pawn),initialPose));
        // Missing and removed source are distinct failures before admission.
        provider.oldStatus=Availability::Unavailable;
        CHECK(beginAction(hop,def,clip,view,provider).status==ActionStatus::AwaitAuthority);
        provider.oldStatus=Availability::Removed;
        CHECK(beginAction(hop,def,clip,view,provider).status==ActionStatus::Rejected);
        provider.oldStatus=Availability::Valid;
        provider.pathStatus=Availability::Removed;
        CHECK(beginAction(hop,def,clip,view,provider).status==ActionStatus::Rejected);
        provider.pathStatus=Availability::Valid;
        // An explicitly separate standalone branch represents the caller
        // declining a successor: keep advancing the authenticated old grip.
        auto keep=old.clip;keep.simTick=base+1;
        auto retained=advanceAction(old,view,Phase::Attached,false,keep,provider,
            [](const ClipSample&,const ClipSample&,const Decision&,Vec2& vel){vel={};return true;});
        const auto retain=command(world,pawn,bottom,retained,1);
        CHECK(world.step(1,{retain}));const auto retainedHash=world.stateHash();const auto retainedPose=world.pose(pawn);
        CHECK(D::sameAction(*world.traversalAction(pawn),retained.next)&&!world.traversalGripLost(pawn));
        CHECK(std::hypot(retainedPose.p.x-initialPose.p.x,retainedPose.p.z-initialPose.p.z)<1);
        CHECK(world.restore(0)&&world.stateHash()==initialHash&&D::sameAction(*world.traversalAction(pawn),old));
        std::vector<D::Command> frames;std::vector<Record> observations;
        frames.push_back(firstCommand);
        CHECK(world.step(1,{firstCommand})&&world.capture());
        CHECK(D::sameAction(*world.traversalAction(pawn),begin.next));
        observations.push_back({world.stateHash(),world.pose(pawn),*world.traversalAction(pawn)});
        uint64_t acquired=0;
        for(uint64_t frame=2;frame<=100;++frame){
            auto a=*world.traversalAction(pawn);
            auto v=View{scope,base+frame,6,1,true};
            auto c=a.clip;c.simTick=v.tick;c.position=std::min(c.length,c.position+1./60.);
            auto pose=world.pose(pawn);
            const double error=std::hypot(pose.p.x-(x+offset),pose.p.z-endZ);
            const double speed=std::hypot(pose.v.x,pose.v.z);
            const bool attached=a.ticket.phase==Phase::Attached||
                (a.clip.position>=a.clip.length&&error+speed*speed/(2*981.)+3<=def.limits[1].maxGripErrorCm);
            const auto phase=attached?Phase::Attached:Phase::Approach;
            auto next=advanceAction(a,v,phase,false,c,provider,[&](const ClipSample&,const ClipSample&,const Decision&,Vec2& vel){
                if(attached){vel={};return true;}
                const Vec2 delta{x+offset-pose.p.x,endZ-pose.p.z};
                const double m=std::hypot(delta.x,delta.z);
                const double s=std::min({150.,std::sqrt(2*981.*m),m*12});
                vel=m>0?delta*(s/m):Vec2{};return true;
            });
            auto cmd=command(world,pawn,top,next,frame);
            // Ordinary input in the same interval cannot become a second motor.
            D::Command walk;walk.type=D::Command::Drive;walk.key=pawn;walk.value=999;walk.active=true;
            D::Command jump;jump.type=D::Command::Jump;jump.key=pawn;jump.value=300;
            std::vector<D::DriveSample> samples;
            CHECK(world.step(frame,{cmd,walk,jump},&samples)&&world.capture());
            CHECK(samples.size()==8);
            for(const auto& sample:samples)if(sample.pawn==pawn){
                CHECK(sample.support==top&&!sample.gripLost);
                CHECK(sample.impulse<=sample.budget/240.f+.01f);
            }
            bool held=false,applied=false;CHECK(world.jumpObservation(pawn,held,applied)&&held&&!applied);
            CHECK(!world.traversalGripLost(pawn)&&world.healthy());
            CHECK(world.freshPair(pawn,bottom)>=-.05f&&world.freshPair(pawn,top)>=-.05f);
            if(attached&&!acquired)acquired=frame;
            frames.push_back(cmd);
            observations.push_back({world.stateHash(),world.pose(pawn),*world.traversalAction(pawn)});
        }
        auto end=world.pose(pawn);
        CHECK(acquired&&acquired<=100&&std::hypot(end.p.x-(x+offset),end.p.z-endZ)<5);
        CHECK(world.traversalAction(pawn)->ticket.phase==Phase::Attached);
        // Correction to old grip after a speculative native sequence. No
        // command from the rejected path is kept in the restored history.
        CHECK(world.restore(0)&&D::sameAction(*world.traversalAction(pawn),old));
        CHECK(world.step(1,{retain})&&world.stateHash()==retainedHash&&samePose(world.pose(pawn),retainedPose));
        CHECK(D::sameAction(*world.traversalAction(pawn),retained.next));
        CHECK(world.restore(0)&&world.stateHash()==initialHash);
        // Replay exactly the original accepted command stream incl. competing
        // movement intents, without resolving a fresh selector or target.
        for(size_t i=0;i<frames.size();++i){
            std::vector<D::Command> cmds{frames[i]};
            if(i){D::Command walk;walk.type=D::Command::Drive;walk.key=pawn;walk.value=999;walk.active=true;cmds.push_back(walk);
                D::Command jump;jump.type=D::Command::Jump;jump.key=pawn;jump.value=300;cmds.push_back(jump);}
            CHECK(world.step(i+1,cmds)&&world.capture());
            CHECK(world.stateHash()==observations[i].hash&&samePose(world.pose(pawn),observations[i].pose));
            CHECK(D::sameAction(*world.traversalAction(pawn),observations[i].action));
        }
        std::cout<<"CP90 asset="<<asset<<" facing="<<side<<" attached_frame="<<acquired<<" endpoint_error="<<std::hypot(end.p.x-(x+offset),end.p.z-endZ)
                 <<" replay="<<frames.size()<<" old_retained=1 duplicate_motor_rejected=1 PASS"<<std::endl;
    }
    std::cout<<"CP90 standalone native owner checks="<<checks<<" PASS"<<std::endl;
}
