#include "Prediction32.h"
#include <iostream>
using namespace d32;
static PredictionSeed initial(){
    PredictionSeed s{41,1,1,1,900,{41,4}};
    s.bodies={
        {{41,2},PredictionBody::Box,40,40,40,{{-200,40},{},0,0}},
        {{41,3},PredictionBody::Pawn,30,80,80,{{400,140},{},0,0},{{41,3},-200,0,true},1},
        {{41,4},PredictionBody::Pawn,30,80,80,{{-400,140},{},0,0},{{41,4},200,0,true},1}
    };
    s.pending={{41,4},200,0,true};return s;
}
static PredictionGeometry fixtureGeometry(uint64_t revision=1){return {revision,{{1,{-5000,0},{5000,0}}}};}
static bool poses(const PredictionSeed& a,const PredictionSeed& b){
    if(a.frame!=b.frame||a.bodies.size()!=b.bodies.size())return false;
    for(size_t i=0;i<a.bodies.size();++i){auto x=a.bodies[i].pose,y=b.bodies[i].pose;if(x.p.x!=y.p.x||x.p.z!=y.p.z||x.v.x!=y.v.x||x.v.z!=y.v.z||x.angle!=y.angle||x.omega!=y.omega)return false;}
    return true;
}
int main(){
    int fail=0;auto gate=[&](const char* n,bool ok){std::cout<<(ok?"PASS ":"FAIL ")<<n<<'\n';fail+=!ok;};
    PredictionDomain p,q;auto s=initial();auto g=fixtureGeometry();ContactView ground{};
    gate("bootstrap requires authority bundle",p.align(s,g,SeedOrigin::LocalHistory)==PredictionAlign::Rejected&&!p.ready());
    gate("one complete bounded primitive domain initialized",p.align(s,g,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded&&p.ready()&&p.metrics().rebuilds==1);
    auto malformed=s;malformed.bodies[1].key.id=2;
    gate("duplicate/unsorted body and missing geometry reject without mutation",p.align(malformed,g,SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected&&p.align(s,fixtureGeometry(2),SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected&&p.frame()==1);
    PredictionSeed out;bool ok=p.step(s,out,ground);
    gate("local pending and remote hold use one complete step",ok&&out.frame==2&&out.bodies[2].lastCommand==2&&out.bodies[1].lastCommand==1&&out.bodies[1].applied.active);
    out.pending={{41,4},200,0,true};s=out;
    gate("pending input edit does not rebuild physical state",p.align(s,g,SeedOrigin::LocalHistory)==PredictionAlign::Reused&&p.metrics().rebuilds==1);
    ok=p.step(s,out,ground);s=out;s.pending={{41,4},200,0,true};
    ok&=p.step(s,out,ground);
    gate("remote input expires after two ticks, no remote jump repetition",ok&&out.frame==4&&!out.bodies[1].applied.active&&out.bodies[1].applied.targetX==0&&out.bodies[1].applied.jump==0&&out.bodies[1].lastCommand==1);
    s=out;s.pending={{41,4},200,0,true};auto checkpoint=s;
    ok=p.align(s,g,SeedOrigin::LocalHistory)==PredictionAlign::Reused;
    for(int i=0;i<20;++i){s.pending={{41,4},200,0,true};ok&=p.step(s,out,ground);s=out;}
    auto end=s;
    gate("20 consecutive steps reuse world without reconstruction",ok&&p.metrics().rebuilds==1&&p.metrics().steps==23);
    ok=p.align(checkpoint,g,SeedOrigin::LocalHistory)==PredictionAlign::Restored;s=checkpoint;
    for(int i=0;i<20;++i){s.pending={{41,4},200,0,true};ok&=p.step(s,out,ground);s=out;}
    gate("exact local snapshot restore and replay",ok&&poses(s,end)&&p.metrics().restores==1&&p.metrics().rebuilds==1);
    auto correction=checkpoint;correction.bodies[2].pose.p.x+=3;correction.pending={{41,4},-175,0,true};
    gate("divergent local history is not trusted as correction",p.align(correction,g,SeedOrigin::LocalHistory)==PredictionAlign::Rejected&&p.frame()==end.frame);
    ok=p.align(correction,g,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded&&q.align(correction,g,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded;
    PredictionSeed other;ok&=p.step(correction,out,ground)&&q.step(correction,other,ground);
    gate("application correction rebuilds independent instance with equal subsequent pose",ok&&poses(out,other)&&p.metrics().rebuilds==2&&q.metrics().rebuilds==1);
    s=out;ok=true;for(int i=0;i<100;++i){s.pending={{41,4},0,0,false};ok&=p.step(s,out,ground);s=out;}
    gate("history time and bytes bounded under long prediction",ok&&p.metrics().historyFrames<=61&&p.metrics().snapshotBytes<=8*1024*1024&&p.metrics().applicationBytes<256*1024);
    gate("expired local history explicitly rejected",p.align(correction,g,SeedOrigin::LocalHistory)==PredictionAlign::Rejected);
    auto join=s;join.frame-=2;for(auto& b:join.bodies)if(b.kind==PredictionBody::Pawn)b.lastCommand=std::min(b.lastCommand,join.frame);join.revision=2;join.bodies.push_back({{41,5},PredictionBody::Pawn,30,80,80,{{1200,140},{},0,0},{{41,5},0,0,false},0});
    gate("new membership correction behind predicted head resets incompatible history",p.align(join,g,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded&&p.align(s,g,SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected);
    auto changed=join;changed.geometryRevision=2;changed.revision=3;auto gg=fixtureGeometry(2);gg.segments[0].b.x=4000;
    gate("geometry revision correction explicit, old bundle cannot reuse new geometry",p.align(changed,gg,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded&&p.align(join,gg,SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected);
    auto unknown=changed;unknown.bodies[0].kind=static_cast<PredictionBody::Kind>(3);
    gate("unknown joint/body topology refuses prediction",p.align(unknown,gg,SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected);
    auto fresh=initial();fresh.epoch=42;fresh.own.epoch=42;fresh.pending.pawn.epoch=42;
    for(auto& b:fresh.bodies){b.key.epoch=42;if(b.kind==PredictionBody::Pawn)b.applied.pawn.epoch=42;}
    gate("reset admits fresh epoch only from authority and rejects stale seed",p.align(fresh,g,SeedOrigin::LocalHistory)==PredictionAlign::Rejected&&p.align(fresh,g,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded&&p.align(changed,gg,SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected);
    p.reset();gate("disconnect releases native cache and history",!p.ready()&&p.metrics().snapshotBytes==0&&p.metrics().historyFrames==0&&p.metrics().nativeBytes==0);
    return fail?1:0;
}
