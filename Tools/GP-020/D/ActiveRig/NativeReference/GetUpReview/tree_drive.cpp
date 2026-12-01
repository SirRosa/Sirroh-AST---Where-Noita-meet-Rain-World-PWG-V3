// Actual Box2D through exact accepted RigBoundary / D8 Coordinator.
// Math-only 23-node inputs use synthetic inertias (not native RIG masses).
#include "RigBoundary32.h"
#include "authored_tree.inc"
#include <iostream>
#include <limits>
using namespace d32;using namespace d32::p3;
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static void pureTree(){
    std::vector<TreeDriveBody> bodies;std::vector<TreeDriveJoint> joints;
    for(unsigned i=1;i<=23;++i)bodies.push_back({k(i),.2+.07*i,.03*i});
    for(size_t i=0;i<22;++i){
        const auto parent=measuredEdges[i][0],child=measuredEdges[i][1];
        joints.push_back({k(100+i),k(parent),k(child),0,-1.1f,1.1f,{i%2?.2f:-.2f,140,12,100,2},1.+(i%3)});
    }
    const TreeDriveBudget budget{95.,1.25};auto plan=planTreeDrive(bodies,joints,budget);
    check("23-node authored topology math only with synthetic inertia",plan&&plan->steps.size()==22);
    if(!plan)return;
    check("global and local torque work caps",plan->torqueNm<=budget.maxTorqueNm&&plan->workUpperJ<=budget.maxWorkJ&&
        std::all_of(plan->steps.begin(),plan->steps.end(),[](auto& s){return s.torqueNm<=s.torqueAllocationNm&&s.workUpperJ<=s.workAllocationJ;})&&plan->torqueNm>0&&plan->workUpperJ>0);
    double before=0,after=0;
    for(size_t i=0;i<bodies.size();++i){before+=.5*bodies[i].inertia*bodies[i].omega*bodies[i].omega;after+=.5*plan->after[i].inertia*plan->after[i].omega*plan->after[i].omega;}
    check("all internal angular impulses conserve reaction and bound energy",plan->reactionError<1e-10&&std::abs(after-before)<=plan->workUpperJ+1e-12);
    auto reversed=bodies;auto reversedJ=joints;std::reverse(reversed.begin(),reversed.end());std::reverse(reversedJ.begin(),reversedJ.end());auto other=planTreeDrive(reversed,reversedJ,budget);
    bool same=bool(other);if(other)for(size_t i=0;i<plan->steps.size();++i)same&=other->steps[i].joint==plan->steps[i].joint&&other->steps[i].impulse==plan->steps[i].impulse;
    check("stable joint key order independent of caller order",same);
    auto zero=planTreeDrive(bodies,joints,{0,0});check("zero reviewed budget yields no actuation",zero&&zero->workUpperJ==0&&zero->torqueNm==0);
    auto b=bodies;b[0].inertia=0;check("zero inertia rejected",!planTreeDrive(b,joints,budget));b=bodies;b[1].key=b[0].key;check("body identity alias rejected",!planTreeDrive(b,joints,budget));
    auto j=joints;j[0].target.maxTorque=activeTorqueLimit+1;check("invalid original command not repaired by smaller cap",!planTreeDrive(bodies,j,budget));
    j=joints;j[1].parent=j[0].child;j[1].child=j[0].parent;check("cycle or duplicate edge rejected",!planTreeDrive(bodies,j,budget));
    j=joints;j[0].child=k(99);check("foreign endpoint rejected",!planTreeDrive(bodies,j,budget));
    j=joints;j[0].weight=std::numeric_limits<double>::quiet_NaN();check("nonfinite weight rejected",!planTreeDrive(bodies,j,budget));
    j=joints;j[0].lower=.7f;check("out of interval current angle rejected",!planTreeDrive(bodies,j,budget));
    j=joints;j[0].upper=.05f;j[0].target.angle=.2f;check("target outside reviewed interval rejected",!planTreeDrive(bodies,j,budget));
    check("oversized aggregate cap rejected",!planTreeDrive(bodies,joints,{1e6,1}));
}
static void actualCase(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{0,180},30,80,80)||
       !w.capsule(k(3),{600,80.3f},30,80,80)||!w.circle(k(4),{65,180},20,20)||
       !w.initialMotion(k(4),{-75,0})||!w.setPawn(k(2))||!w.setPawn(k(3))){check("actual fixture setup",false);return;}
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto s=rig.member();if(!s||!rig.enterRig(s->stamp,true,ev,false,EntryProfile::StandingFixture)){check("actual limited rig entry",false);return;}
    s=rig.member();if(!s){check("actual member",false);return;}
    auto act=[&](const State& s,float a,float b){return ActiveCommand{s.stamp,{{{a,140,12,100,2},{b,140,12,100,2}}}};};
    ActiveSample sample{};sample.reactionError=123;TreeDriveEvidence evidence{};evidence.nativeAbsWorkJ=123;
    auto old=ev;const auto hash=w.stateHash(),frame=w.tick(),rev=w.rev(),high=w.highWater(),hist=w.historyCount();
    const TreeDriveBudget bad{-1,1};
    check("invalid whole-tree budget refuses before native state or output mutation",
          !rig.advanceActive(act(*s,.25f,-.2f),true,ev,sample,nullptr,&bad,&evidence)&&w.stateHash()==hash&&w.tick()==frame&&w.rev()==rev&&w.highWater()==high&&w.historyCount()==hist&&ev==old&&sample.reactionError==123&&evidence.nativeAbsWorkJ==123);
    const TreeDriveBudget budget{95,1.25};
    double maxWork=0,maxNativeWork=0,maxTorque=0,maxReaction=0,maxOmegaErr=0,totalNativeWork=0;
    int floor=0,prop=0,steps=0;bool caps=true,stepOK=true,barriers=true,peer=true;
    for(int i=0;i<42;++i){
        auto now=rig.member();if(!now)break;
        const auto n=clock.nextNative();const auto at=w.tick();
        if(clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted)break;
        std::vector<PairSample> probes;for(auto id:now->links){probes.push_back({id,k(1)});probes.push_back({id,k(4)});}
        if(!rig.advanceActive(act(*now,i<12?.25f:0.f,i<12?-.2f:0.f),true,ev,sample,&probes,&budget,&evidence)){
            std::cout<<"NATIVE_REVIEW_REFUSED at "<<i<<"\n";break;
        }
        ++steps;double torque=0;for(auto t:sample.torques)torque+=std::abs(t);
        maxWork=std::max(maxWork,evidence.planWorkUpperJ);maxNativeWork=std::max(maxNativeWork,evidence.nativeAbsWorkJ);
        maxTorque=std::max(maxTorque,torque);maxReaction=std::max(maxReaction,evidence.nativeReaction);
        maxOmegaErr=std::max(maxOmegaErr,evidence.plannedOmegaMaxError);totalNativeWork+=evidence.nativeAbsWorkJ;
        caps&=evidence.planWorkUpperJ<=budget.maxWorkJ&&torque<=budget.maxTorqueNm+1e-5&&
              evidence.nativeAbsWorkJ<=evidence.planWorkUpperJ+1e-4&&std::abs(evidence.nativeNetWorkJ)<=evidence.nativeAbsWorkJ+1e-10;
        stepOK&=w.tick()==at+1&&clock.nextNative()==n+1;
        barriers&=session.confirmedTick()==w.tick()&&w.oldestFrame()==w.tick()&&w.historyCount()==1;
        peer&=clock.lastUsed().size()==1&&clock.lastUsed()[0].input.pawn==k(3)&&!clock.lastUsed()[0].missing;
        for(size_t j=0;j<probes.size();++j){if(j%2)prop+=probes[j].contact.points;else floor+=probes[j].contact.points;}
    }
    check("all 42 real domain ticks and unrelated pawn input",steps==42&&stepOK&&peer);
    check("actual pre-solver angular impulse work under proved whole-tree budget",caps&&maxWork>0&&totalNativeWork>0);
    check("actual equal opposite native reaction and predicted velocity",maxReaction<.001&&maxOmegaErr<1e-4);
    check("actual active rig encounters floor and prop",floor>0&&prop>0);
    check("one existing history barrier per real tick",barriers&&steps==42);
    std::cout<<"RIG_TREE_NATIVE steps="<<steps<<" torque_max_Nm="<<maxTorque<<" planned_work_max_J="<<maxWork<<" native_abs_work_max_J="<<maxNativeWork
        <<" native_abs_work_total_J="<<totalNativeWork<<" reaction_max="<<maxReaction<<" omega_error_max_rad_s="<<maxOmegaErr<<" floor_contacts="<<floor<<" prop_contacts="<<prop<<"\n";
}
int main(){pureTree();actualCase();std::cout<<"RIG_TREE_DRIVE_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
