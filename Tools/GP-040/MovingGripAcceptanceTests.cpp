#include "Physics2D/GP020D32/World32.h"
#include "Traversal/MovingFeatureView.h"
#include <iostream>
#include <cstdlib>
using namespace d32;
namespace T=pwg::traversal;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Trial {
    Key support{9,1},pawn{9,2},wall{9,3};
    T::ActionDefinition def;
    T::Plan plan;
    T::Vec2 local{60,15},offset{52.321854,-77.519867};
    Trial(){
        def.id=189;def.asset=94;def.revision=def.profile=6;def.assetRevision=3;def.length=2.;
        def.modes={T::DriveMode::Supported,T::DriveMode::Grip,T::DriveMode::None,T::DriveMode::None};
        def.supportRoles.fill(T::Role::Front);
        def.limits[0]=def.limits[1]={600,235440,200,12};
        def.gripOffsets[0]=def.gripOffsets[1]=offset;
        plan.scope={17,9,2,1};plan.sequence=1;plan.startTick=1;plan.expiresTick=120;plan.profile=6;
        plan.targets[0]={T::Source::Body,support.id,support.epoch,1,1,1.};
        plan.required={1,1,0,0};plan.grips={0,1,0,0};
    }
    Command drive(World& w,uint64_t t)const{
        const auto p=w.pose(support);
        const auto c=std::cos(p.angle),s=std::sin(p.angle);
        const T::Vec2 r{c*local.x-s*local.z,s*local.x+c*local.z};
        T::Anchor a{p.p.x+r.x,p.p.z+r.z,-s,c,p.v.x-p.omega*r.z,p.v.z+p.omega*r.x};
        T::ActionState state;
        state.ticket={plan,t==1?T::Phase::Approach:T::Phase::Attached,t,uint8_t(t==1?0:1),true};
        state.definition=def;state.clip.scope=plan.scope;state.clip.action=plan.sequence;
        state.clip.asset=def.asset;state.clip.assetRevision=def.assetRevision;state.clip.section=1;
        state.clip.simTick=t;state.clip.position=double(t-1)/60.;state.clip.length=def.length;
        T::DriveCommand d;
        d.scope=plan.scope;d.action=1;d.tick=t;d.receipt=1;d.profile=def.profile;
        d.mode=def.modes[unsigned(state.ticket.phase)];d.supportRole=T::Role::Front;d.support=plan.targets[0];
        d.anchor=a;d.gripOffset=offset;d.limits=def.limits[unsigned(state.ticket.phase)];
        NativeTraversalDrive native{d,support,{float(local.x),float(local.z)}};
        CHECK(validAcceptedTraversal({state,native},pawn,t));
        Command cmd{};cmd.type=Command::Traversal;cmd.key=pawn;cmd.action=state;cmd.domainTick=t;cmd.traversal=native;
        return cmd;
    }
    bool step(World& w,uint64_t t,std::vector<DriveSample>& samples)const{
        Command movement{Command::Drive,pawn,900,{},{},true},jump{Command::Jump,pawn,700};
        return w.step(t,{movement,jump,drive(w,t)},&samples)&&w.capture();
    }
};
int main(){
    for(float mass:{40.f,160.f})for(int side:{-1,1}){
        Trial tr;World w(9,4);
        tr.local.x*=side;tr.offset.x*=side;
        tr.plan.targets[0].parameter=side>0?1.:0.;
        tr.def.gripOffsets[0]=tr.def.gripOffsets[1]=tr.offset;
        CHECK(w.box(tr.support,{0,500},{60,15},mass,false));
        CHECK(w.initialMotion(tr.support,{80.f*side,20},.25f*side,1.3f*side));
        const auto initial=w.pose(tr.support);
        const auto local=b2Body_GetWorldPoint(w.nativeBody(tr.support),{.6f*side,.15f});
        const T::Anchor top{0,0,-std::sin(initial.angle),std::cos(initial.angle),0,0};
        const auto relative=T::nativeRelativeOffset(top,tr.offset);
        CHECK(w.capsule(tr.pawn,{float(local.x*100.f+relative.x),float(local.y*100.f+relative.z)},20,45,80));
        CHECK(w.setPawn(tr.pawn)&&w.capture());
        std::vector<DriveSample> samples;
        const double px=mass*80.*side,pz=mass*20.;
        for(uint64_t t=1;t<=30;++t){
            CHECK(tr.step(w,t,samples));
            if(w.traversalGripLost(tr.pawn))std::cerr<<"GRIP_LOST mass="<<mass<<" tick="<<t<<" angle="<<w.pose(tr.support).angle<<std::endl;
            CHECK(!w.traversalGripLost(tr.pawn));
            double impulse=0;for(const auto& sample:samples)if(sample.pawn==tr.pawn)impulse+=std::abs(sample.impulse);
            CHECK(impulse<=tr.def.limits[0].maxForceKgCmS2/6000.+.01);
            const auto a=w.pose(tr.pawn),b=w.pose(tr.support);
            CHECK(std::abs(80*a.v.x+mass*b.v.x-px)<3.);
            CHECK(std::abs(80*a.v.z+mass*b.v.z-pz+(80+mass)*981.*t/60.)<10.);
        }
        const auto a=w.pose(tr.pawn),b=w.pose(tr.support);
        const auto target=b2Body_GetWorldPoint(w.nativeBody(tr.support),{.6f*side,.15f});
        const auto rel=T::nativeRelativeOffset({0,0,-std::sin(b.angle),std::cos(b.angle),0,0},tr.offset);
        const double error=std::hypot(a.p.x-target.x*100.-rel.x,a.p.z-target.y*100.-rel.z);
        CHECK(error<25.);
        CHECK(std::abs(b.omega-initial.omega)>.01);
        const auto hash=w.stateHash();CHECK(w.restore(15));
        for(uint64_t t=16;t<=30;++t)CHECK(tr.step(w,t,samples));
        CHECK(w.stateHash()==hash);
        auto action=w.traversalAction(tr.pawn);CHECK(action&&action->ticket.active);
        const auto release=abortTraversal(*action,31);
        Command cmd{};cmd.type=Command::Traversal;cmd.key=tr.pawn;cmd.action=release.state;cmd.domainTick=31;
        CHECK(w.step(31,{cmd},&samples));
        CHECK(!w.traversalAction(tr.pawn)->ticket.active);
        for(const auto& sample:samples)if(sample.pawn==tr.pawn)CHECK(sample.impulse==0.);
        const auto after=w.pose(tr.pawn);
        CHECK(std::abs(after.v.x-a.v.x)<.01&&std::abs(after.v.z-a.v.z+981./60.)<.05);
        std::cout<<"ROTATING_ACCEPTED_GRIP mass="<<mass<<" side="<<side<<" error_cm="<<error
                 <<" omega="<<b.omega<<" release_once_replay PASS"<<std::endl;
    }
    // A real colliding wall is between the supported target and capsule.
    // The existing motor may push or lose grip, but cannot teleport.
    Trial tr;tr.local={-20,15};tr.offset={-52.321854,-77.519867};
    tr.plan.targets[0].parameter=0.;
    tr.def.gripOffsets[0]=tr.def.gripOffsets[1]=tr.offset;
    tr.def.limits[0].maxGripErrorCm=tr.def.limits[1].maxGripErrorCm=300.;
    World w(9,4);
    CHECK(w.box(tr.support,{180,500},{20,15},160,false));
    CHECK(w.capsule(tr.pawn,{0,437.48f},20,45,80)&&w.setPawn(tr.pawn));
    CHECK(w.box(tr.wall,{90,300},{10,500},0)&&w.capture());
    bool contact=false,guarded=false;
    std::vector<DriveSample> samples;
    for(uint64_t t=1;t<=35;++t){
        CHECK(tr.step(w,t,samples));
        double impulse=0;for(const auto& sample:samples)if(sample.pawn==tr.pawn)impulse+=std::abs(sample.impulse);
        CHECK(impulse<=tr.def.limits[0].maxForceKgCmS2/6000.+.01);
        CHECK(w.pose(tr.pawn).p.x<=61.&&w.pose(tr.support).p.x>=100.);
        contact|=w.pair(tr.pawn,tr.wall).points>0||w.freshPair(tr.pawn,tr.wall)<.1f;
        if(w.traversalGripLost(tr.pawn)){guarded=true;std::cout<<"WALL_GUARD tick="<<t<<" x="<<w.pose(tr.pawn).p.x<<std::endl;break;}
    }
    CHECK(contact&&guarded);
    std::cout<<"DYNAMIC_GRIP_BLOCKED_BY_REAL_WALL PASS x="<<w.pose(tr.pawn).p.x<<std::endl;
    // Old fixture identities were structurally valid but not physically
    // valid top corners. They must lose grip before the first impulse.
    for(int defect:{1,2,3,4}){
        Trial bad;World reject(9,4);
        CHECK(reject.box(bad.support,{0,500},{60,15},160,false));
        CHECK(reject.initialMotion(bad.support,{80,20},.25f,1.3f));
        CHECK(reject.capsule(bad.pawn,{155,455},20,45,80));
        CHECK(reject.setPawn(bad.pawn)&&reject.capture());
        if(defect==1||defect==4)bad.plan.targets[0].parameter=.5;
        if(defect==2)bad.local.x=50.;
        if(defect==4)bad.local={50,0};
        auto invalid=bad.drive(reject,1);
        if(defect==3||defect==4){
            const auto pose=reject.pose(bad.support);
            invalid.traversal.command.anchor.nx=std::cos(pose.angle);
            invalid.traversal.command.anchor.nz=std::sin(pose.angle);
        }
        CHECK(validAcceptedTraversal({*invalid.action,invalid.traversal},bad.pawn,1));
        std::vector<DriveSample> witness;
        CHECK(reject.step(1,{invalid},&witness));
        CHECK(reject.traversalGripLost(bad.pawn));
        const auto terminal=reject.traversalAction(bad.pawn);
        CHECK(terminal&&!terminal->ticket.active&&!terminal->ticket.held);
        for(const auto& row:witness)if(row.pawn==bad.pawn)CHECK(row.impulse==0.);
        std::cout<<"INVALID_CORNER_REJECTED defect="<<defect<<std::endl;
    }
    std::cout<<"PASS "<<checks<<" accepted rotating-support motor checks"<<std::endl;
}