#include "RigBoundary32.h"
#include <iostream>
#include <chrono>
#include <limits>
using namespace d32;using namespace d32::p3;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t x){return {9,x};}
static ActiveCommand action(const State& s,float a,float b){
    return {s.stamp,{{{a,140,12,100,2},{b,140,12,100,2}}}};
}
static float relative(const std::array<Part,3>& p,int i){
    return std::remainder(p[i+1].pose.angle-p[i].pose.angle,6.283185307179586f);
}
static bool activeCase(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{0,350},30,80,80)||
       !w.capsule(k(3),{600,80.3f},30,80,80)||!w.circle(k(4),{65,350},20,20)||
       !w.initialMotion(k(4),{-75,0})||!w.setPawn(k(2))||!w.setPawn(k(3)))return false;
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto s=rig.member();if(!s||!rig.enterRig(s->stamp,true,ev,false,EntryProfile::StandingFixture))return false;
    s=rig.member();if(!s)return false;
    auto invalid=action(*s,.6f,-.5f);invalid.targets[1].angle=std::numeric_limits<float>::quiet_NaN();
    ActiveSample sample;sample.reactionError=123;
    auto hash=w.stateHash();auto old=ev;
    check("invalid second pair rejects entire command",!rig.advanceActive(invalid,true,ev,sample)&&w.stateHash()==hash&&rig.member()==s&&ev==old&&sample.reactionError==123);
    auto cmd=action(*s,.6f,-.5f);
    check("unauthorized active tick rejected",!rig.advanceActive(cmd,false,ev,sample)&&w.stateHash()==hash);
    auto stale=cmd;++stale.completed.epoch;
    check("wrong epoch rejected",!rig.advanceActive(stale,true,ev,sample)&&w.stateHash()==hash);
    stale=cmd;++stale.completed.revision;
    check("wrong revision rejected",!rig.advanceActive(stale,true,ev,sample)&&w.stateHash()==hash);
    stale=cmd;++stale.completed.pawnGeneration;
    check("wrong pawn generation rejected",!rig.advanceActive(stale,true,ev,sample)&&w.stateHash()==hash);
    const auto peerStart=w.pose(k(3));const auto native=clock.nextNative();
    float peakTorque=0,peakWork=0,peakReaction=0,peakJoint=0,peakProp=0,peakRelative=0,minError=1.1f,penetration=0;
    int floorContacts=0,propContacts=0;double sumWork=0;std::vector<double> times;
    bool stepOK=true,bindings=true,barrier=true,peerReceipt=true;
    for(int i=0;i<120;++i){
        auto m=rig.member();if(!m)return false;
        // First 45 ticks: representative bend; then neutral damped extension.
        const float a=i<45?.6f:0,b=i<45?-.5f:0;
        auto c=action(*m,a,b);
        const auto n=clock.nextNative();const auto tick=w.tick();
        if(clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted)return false;
        std::vector<PairSample> probes;
        for(auto link:m->links){probes.push_back({link,k(1)});probes.push_back({link,k(4)});}
        auto t=std::chrono::steady_clock::now();
        if(!rig.advanceActive(c,true,ev,sample,&probes))return false;
        times.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-t).count());
        stepOK&=w.tick()==tick+1&&clock.nextNative()==n+1;
        peerReceipt&=clock.lastUsed().size()==1&&clock.lastUsed()[0].input.pawn==k(3)&&!clock.lastUsed()[0].missing;
        barrier&=session.confirmedTick()==w.tick()&&w.oldestFrame()==w.tick()&&w.historyCount()==1&&!session.correct(w.tick(),{k(3),0,0,false});
        auto parts=rig.actual();if(!parts)return false;
        for(size_t j=0;j<2;++j){
            peakTorque=std::max(peakTorque,std::abs(sample.torques[j]));
            peakWork=std::max(peakWork,sample.workBounds[j]);sumWork+=sample.workBounds[j];
            peakJoint=std::max(peakJoint,w.jointErrorCm(m->joints[j]));
            bindings&=w.bindingValid(m->joints[j]);
        }
        for(auto link:m->links)bindings&=w.bindingValid(link);
        peakReaction=std::max(peakReaction,sample.reactionError);
        if(i<45){float ra=relative(*parts,0),rb=relative(*parts,1);
            peakRelative=std::max(peakRelative,std::max(std::abs(ra),std::abs(rb)));
            minError=std::min(minError,std::abs(.6f-ra)+std::abs(-.5f-rb));}
        for(size_t j=0;j<probes.size();++j){
            if(j%2){propContacts+=probes[j].contact.points;peakProp=std::max(peakProp,probes[j].peakSpeedB);}
            else floorContacts+=probes[j].contact.points;
            penetration=std::min(penetration,probes[j].contact.minSepCm);
        }
        if(i==0){auto h=w.stateHash();check("duplicate completed stamp rejected without extra step",!rig.advanceActive(c,true,ev,sample)&&w.stateHash()==h);}
    }
    std::sort(times.begin(),times.end());
    std::cout<<"ACTIVE peak_torque_Nm="<<peakTorque<<" peak_abs_work_bound_J="<<peakWork<<" cumulative_work_bound_J="<<sumWork
             <<" peak_internal_reaction_error_kgm2s="<<peakReaction<<" peak_joint_cm="<<peakJoint<<" peak_relative_rad="<<peakRelative
             <<" min_target_error_rad="<<minError<<" floor_contacts="<<floorContacts<<" prop_contacts="<<propContacts
             <<" prop_peak_speed_cm_s="<<peakProp<<" min_separation_cm="<<penetration<<" step_p50_us="<<times[times.size()/2]
             <<" step_p95_us="<<times[times.size()*95/100]<<" step_p99_us="<<times[times.size()*99/100]<<" history_bytes="<<w.historyBytes()<<"\n";
    check("actual relative pose responds toward animation intent",peakRelative>.15f&&minError<.95f);
    check("finite torque and absolute work per pair",peakTorque>0&&peakTorque<=100.001f&&peakWork>0&&peakWork<=2.00001f);
    check("equal opposite actual native angular impulses",peakReaction<.001f);
    check("actual floor and dynamic prop contacts",floorContacts>0&&propContacts>0&&peakProp>0);
    check("joint closure bounded during active action",peakJoint<8&&bindings);
    check("penetration bounded in contact fixture",penetration>-8);
    check("one tick through existing coordinator and peer command preserved",stepOK&&peerReceipt&&clock.nextNative()==native+120);
    check("explicit authority barrier blocks unsupported active replay",barrier);
    check("peer physically unaffected and capsule excluded",std::abs(w.pose(k(3)).p.x-peerStart.p.x)<.1f&&std::abs(w.pose(k(3)).p.z-peerStart.p.z)<3&&w.ground(k(3)).support==k(1)&&!w.valid(k(2)));
    auto at=w.tick();std::vector<uint64_t> hashes;
    for(int i=0;i<10;++i){if(!clock.advance(clock.nextNative(),ev))return false;hashes.push_back(w.stateHash());}
    auto cur=rig.member();if(!cur)return false;
    hash=w.stateHash();
    check("unconfirmed preceding frames refuse active action",!rig.advanceActive(action(*cur,0,0),true,ev,sample)&&w.stateHash()==hash);
    std::vector<uint64_t> replay;
    check("passive history resumes exact replay after active barrier",session.correct(at+1,{k(3),0,0,false},&replay)&&replay==hashes);
    return true;
}
static bool groundRecovery(){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{0,80.3f},30,80,80)||
       !w.capsule(k(3),{600,80.3f},30,80,80)||!w.circle(k(4),{35,210},8,5)||
       !w.setPawn(k(2))||!w.setPawn(k(3)))return false;
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto s=rig.member();if(!s||!rig.enterRig(s->stamp,true,ev,false,EntryProfile::StandingFixture))return false;
    bool blocked=false,recovered=false;int contacts=0;float obstructionZ=0,comZ=0,restoredZ=0,obstacleExitZ=0;
    for(int i=0;i<100;++i){
        if(!clock.advance(clock.nextNative(),ev))return false;
        auto now=rig.member();auto parts=rig.actual();if(!now||!parts)return false;
        auto mass=massState(*now,*parts);if(!mass)return false;
        contacts+=w.pair(now->links[0],k(1)).points;
        auto prop=w.pose(k(4));
        if(!blocked&&prop.p.z>85&&prop.p.z<120){
            auto h=w.stateHash();auto hist=w.historyCount();auto prior=ev;
            blocked=!rig.recoverCapsule(now->stamp,true,.1,ev)&&w.stateHash()==h&&w.historyCount()==hist&&rig.member()==now&&ev==prior;
            obstructionZ=prop.p.z;
            check("live falling obstruction rejects recovery without mutation",blocked);
            if(!blocked)return false;
        }
        if(blocked&&prop.p.z<18){
            auto h=w.stateHash();auto hist=w.historyCount();auto prior=ev;
            auto stale=now->stamp;--stale.tick;
            check("ground recovery requires current tick and authority",!rig.recoverCapsule(stale,true,.1,ev)&&!rig.recoverCapsule(now->stamp,false,.1,ev)&&w.stateHash()==h&&rig.member()==now);
            check("ground recovery injection restores live rig and history",!rig.recoverCapsule(now->stamp,true,.1,ev,true)&&w.stateHash()==h&&w.historyCount()==hist&&rig.member()==now&&ev==prior);
            comZ=mass->center.z;obstacleExitZ=prop.p.z;
            recovered=rig.recoverCapsule(now->stamp,true,.1,ev);
            check("grounded recovery succeeds after obstacle naturally leaves",recovered&&contacts>0);
            if(!recovered)return false;
            auto cap=rig.member();if(!cap)return false;
            auto p=w.pose(cap->capsule);restoredZ=p.p.z;
            check("same identity COM and linear momentum, no relocation",cap->stamp.player==256&&cap->stamp.pawnGeneration==1&&cap->stamp.sequence==2&&std::abs(p.p.x-mass->center.x)<.01f&&std::abs(p.p.z-mass->center.z)<.01f&&std::abs(p.v.x-mass->velocity.x)<.01f&&std::abs(p.v.z-mass->velocity.z)<.01f);
            check("rig retired and recovery tick/revision barrier intact",!w.valid(now->links[0])&&!w.valid(now->joints[0])&&session.members().size()==2&&w.tick()==now->stamp.tick&&w.oldestFrame()==w.tick()&&session.confirmedTick()==w.tick());
            for(int j=0;j<10;++j)if(!clock.advance(clock.nextNative(),ev))return false;
            check("recovered capsule and unrelated peer supported",w.ground(cap->capsule).support==k(1)&&w.ground(k(3)).support==k(1));
            break;
        }
    }
    std::cout<<"RECOVERY floor_contacts="<<contacts<<" obstruction_z_cm="<<obstructionZ<<" obstacle_exit_z_cm="<<obstacleExitZ<<" com_z_cm="<<comZ<<" restored_z_cm="<<restoredZ<<"\n";
    check("physical grounded recovery and retry reached",blocked&&recovered);
    return blocked&&recovered;
}
int main(){
    auto q=planImpulse({.9f,500,30,120,0},0,0,1);
    check("zero work budget yields zero impulse",q&&q->impulse==0);
    q=planImpulse({.5f,100,20,120,3},.5f,5,1);
    check("damping opposes relative angular motion",q&&q->impulse<0&&q->workBound<=3.00001f);
    check("out-of-envelope animation target fails closed",!planImpulse({1,100,10,120,3},0,0,1));
    check("active scenario reached end",activeCase());
    check("ground scenario reached end",groundRecovery());
    std::cout<<"ACTIVE_RIG_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
