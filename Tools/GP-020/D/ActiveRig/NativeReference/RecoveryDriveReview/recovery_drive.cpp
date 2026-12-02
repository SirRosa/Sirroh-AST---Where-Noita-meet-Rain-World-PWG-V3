// Real owner-controlled CP73 physics, not a second solver or native AST.
#include "RecoveryDrive32.h"
#include <iostream>
using namespace d32;using namespace d32::p3;
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static RecoveryDriveProgram program(){
    RecoveryDriveProgram p;
    // Reuse CP73's existing reviewed fixture PD/work values and target
    // amplitudes. Tolerances/dwell are explicit synthetic test settings.
    p.waypoints={{{{{.2f,140,12,100,2},{-.2f,140,12,100,2}}}},
                 {{{{0,140,12,100,2},{0,140,12,100,2}}}}};
    p.budget={95,1.25};p.angleErrorRad=.075;p.relativeOmegaRadS=.7;
    p.minSupportImpulseNs=.001;p.minNormalZ=.7;p.holdFrames=3;p.maxFramesPerWaypoint=120;
    return p;
}
static void run(bool airborne){
    World w(9,4,16*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1000,20},0)||!w.capsule(k(2),{0,airborne?600.f:80.3f},30,80,80)||
       !w.capsule(k(3),{600,80.3f},30,80,80)||!w.capsule(k(4),{-600,80.3f},30,80,80)||
       !w.setPawn(k(2))||!w.setPawn(k(3))||!w.setPawn(k(4))){check("fixture construction",false);return;}
    Session session(w,9,{k(2),k(3),k(4)});Coordinator clock(session,9,500);
    RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto s=rig.member();
    if(!s||!rig.enterRig(s->stamp,true,ev,false,EntryProfile::StandingFixture)){
        check("CP73 limited rig occupation",false);return;}
    s=rig.member();if(!s){check("member present",false);return;}
    auto p=program();
    auto invalid=p;invalid.waypoints[0].targets[0].angle=1.1f;
    check(airborne?"out-of-envelope action refused":"invalid action refused before active state",
          !beginRecoveryDrive(*s,s->links[0],k(1),invalid,true)&&
          !beginRecoveryDrive(*s,s->links[0],k(1),p,false));
    auto cursor=beginRecoveryDrive(*s,s->links[0],k(1),p,true);
    if(!cursor){check("initial action cursor",false);return;}
    if(airborne){cursor->program.maxFramesPerWaypoint=3;cursor->program.holdFrames=2;}
    auto parts=rig.actual();
    if(!parts){check("actual initial poses",false);return;}
    auto first=prepareRecoveryDrive(w,*s,*parts,session.confirmedTick(),*cursor,true);
    check("unexecuted proposal cannot commit progression",first&&
          !finishRecoveryDrive(*cursor,*first,*s,session.confirmedTick(),w)&&cursor->frames==0);
    auto stale=*parts;stale[0].pose.p.x+=1;
    check("stale supplied physical pose refused",!prepareRecoveryDrive(w,*s,stale,session.confirmedTick(),*cursor,true));
    unsigned steps=0,active=0,passive=0,advanced=0,contacts=0,limitFallback=0;bool coherent=true;
    double maxWork=0,maxNativeWork=0,maxReaction=0,peakBend=0,firstBest=100.,secondBest=100.;
    const auto max=airborne?3u:240u;
    for(unsigned i=0;i<max&&cursor->phase==RecoveryDrivePhase::Tracking;++i){
        s=rig.member();parts=rig.actual();if(!s||!parts){coherent=false;break;}
        auto d=prepareRecoveryDrive(w,*s,*parts,session.confirmedTick(),*cursor,true);
        if(!d){coherent=false;break;}
        const auto n=clock.nextNative();const auto tick=w.tick();const auto index=cursor->index;
        if(index==0)firstBest=std::min(firstBest,d->maxErrorRad);else secondBest=std::min(secondBest,d->maxErrorRad);
        const double angle=std::remainder(double((*parts)[1].pose.angle)-(*parts)[0].pose.angle,6.283185307179586);
        peakBend=std::max(peakBend,std::abs(angle));
        if(clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted||
           clock.submit(n,{k(4),0,0,false})!=SubmitResult::Accepted){coherent=false;break;}
        ActiveSample sample;TreeDriveEvidence evidence;
        if(!d->withinLimits)++limitFallback;
        if(d->applyActive){
            if(!rig.advanceActive(d->command,true,ev,sample,nullptr,&cursor->program.budget,&evidence)){coherent=false;break;}
            ++active;maxWork=std::max(maxWork,evidence.planWorkUpperJ);
            maxNativeWork=std::max(maxNativeWork,evidence.nativeAbsWorkJ);
            maxReaction=std::max(maxReaction,evidence.nativeReaction);
            coherent&=evidence.planWorkUpperJ<=1.25&&evidence.nativeAbsWorkJ<=evidence.planWorkUpperJ+1e-4;
        }else{
            if(!rig.advancePassive(s->stamp,true,ev)){coherent=false;break;}
            ++passive;
        }
        auto after=rig.member();
        if(!after||!finishRecoveryDrive(*cursor,*d,*after,session.confirmedTick(),w)){coherent=false;break;}
        ++steps;advanced+=cursor->index!=index;
        coherent&=clock.nextNative()==n+1&&w.tick()==tick+1&&session.confirmedTick()==w.tick()&&
            w.historyCount()==1&&session.structuralOccupied()&&clock.lastUsed().size()==2&&
            !clock.lastUsed()[0].missing&&!clock.lastUsed()[1].missing;
        for(auto key:after->links)contacts+=w.pair(key,k(1)).points;
    }
    std::cout<<"RECOVERY_DRIVE airborne="<<airborne<<" steps="<<steps<<" active="<<active<<" passive="<<passive
             <<" limit_fallback="<<limitFallback<<" advanced="<<advanced<<" phase="<<int(cursor->phase)<<" peak_bend_rad="<<peakBend
             <<" first_best_rad="<<firstBest<<" second_best_rad="<<secondBest<<" floor_points="<<contacts
             <<" work_max_J="<<maxWork<<" native_max_J="<<maxNativeWork<<" reaction_max="<<maxReaction<<"\n";
    check("one actual authority tick and history barrier per committed control step",coherent&&steps>0&&steps==active+passive);
    if(airborne){
        check("actual unsupported rig progresses passively only then times out",steps==3&&active==0&&passive==3&&
              advanced==0&&cursor->phase==RecoveryDrivePhase::TimedOut&&contacts==0);
    }else{
        check("actual supported feedback applies bounded reciprocal actuation",active>0&&contacts>0&&
              peakBend>.03&&maxWork>0&&maxNativeWork>0&&maxReaction<.001);
        check("actual transient native joint limit excursion uses passive owner tick",limitFallback>0&&passive>=limitFallback);
        check("supported waypoint physically converges and extends through actual feedback",
              advanced==1&&cursor->phase==RecoveryDrivePhase::ReadyForRecoveryReview);
    }
    s=rig.member();parts=rig.actual();
    check("terminal review/timeout cannot emit another active command",s&&parts&&
          !prepareRecoveryDrive(w,*s,*parts,session.confirmedTick(),*cursor,true));
}
int main(){run(false);run(true);std::cout<<"RECOVERY_DRIVE_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
