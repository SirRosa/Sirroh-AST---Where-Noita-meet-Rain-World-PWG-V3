// Real same-world native API test; explicit portable geometry/control and
// lease stub. Not UE old-owner release, original geometry acceptance, or get-up.
#include "GP020P3/RigDesignedOwner32.h"
#include "GP020D32/Prediction32.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
using namespace d32;
using namespace d32::p3;
using namespace d32::p3::designedSP;
#include "capture.inc"
static void check(bool b,const char* why){if(!b){std::printf("FAIL %s\n",why);std::exit(2);}}
struct TestLease final:DesignedRigBoundary::Lease {
    bool active=false,deny=false,mixed=false;
    bool allowsMixedMembers(const Stamp& s,Key k,const std::vector<Key>& roster)const noexcept override{
        return mixed&&s.epoch==1&&k==Key{1,2}&&roster.size()==2&&roster[0]==Key{1,2}&&roster[1]==Key{1,3};
    }
    bool prepare(const Stamp&,Key,bool toRig)const noexcept override{return active!=toRig;}
    bool commit(const Stamp&,Key,bool toRig)noexcept override{if(deny||active==toRig)return false;active=toRig;return true;}
};
struct Floor final:TerrainClearance {
    Key floor{1,1};
    bool owns(const World&,Key k)const override{return k==floor;}
    bool clearAabb(const World&,const Stamp&,XZ c,XZ h)const override{return c.z-h.z>=-.5f;}
};
struct Run{
    World world{1};
    Key floor{1,1},cap{1,2},peer{1,3};
    std::unique_ptr<Session> session;
    std::unique_ptr<Coordinator> clock;
    Floor terrain;TestLease lease;
    std::unique_ptr<DesignedRigBoundary> rig;
    State state;RigD32PolicySnapshot policy;
    CapsuleInput in;
    std::array<BodyInput,23> bodies=capturedBodies;
    std::array<JointInput,22> joints=capturedJoints;
    std::array<DisabledRigBodyProbe,23> shapes{};
    std::vector<Event> ev;
    Run(bool mixed=false,bool allow=false){
        check(world.segment(floor,{-3000,0},{3000,0}),"floor");
        check(world.capsule(cap,{-960,86},25,86,80)&&world.setPawn(cap),"capsule");
        std::vector<Key> members{cap};lease.mixed=allow;
        if(mixed){check(world.capsule(peer,{960,86},25,86,80)&&world.setPawn(peer),"peer capsule");members.push_back(peer);}
        session=std::make_unique<Session>(world,1,members);
        clock=std::make_unique<Coordinator>(*session,1,100);
        check(clock->advance(100,ev),"first tick");
        ev=session->confirm(world.tick());
        const auto id=world.nativeBody(cap);const auto p=b2Body_GetPosition(id),v=b2Body_GetLinearVelocity(id);
        const auto pose=world.pose(cap);
        state={{1,world.tick(),world.rev(),7,2,0},Owner::Capsule,cap,{},{},world.highWater(),25,86,b2Body_GetMass(id)};
        auto read=RigPolicyBoundary::read(world,state,mixed?&members:nullptr);check(bool(read),"policy capture");policy=*read;
        in={{p.x,p.y},{v.x,v.y},b2Body_GetMass(id),pose.angle,pose.omega};
        Vec shift=in.center-capturedCapsule.center;
        // Test starts with measured topology and anchors, translated as one
        // rigid group to the actual capsule. Shapes are simple CONTROL
        // geometry, not claimed to be the original asset's native cores.
        for(int i=0;i<23;++i){
            bodies[i].center=bodies[i].center+shift;
            auto& s=shapes[i];s.body=i;s.shape=0;s.sourceHandle=1;
            s.center={float(bodies[i].center.x),float(bodies[i].center.z)};
            s.count=1;s.radius=(i==18||i==21)?.04f:.018f;
            if(i==9){s.count=4;s.radius=.00275f;s.core={{{-.03f,-.04f},{.03f,-.04f},{.03f,.04f},{-.03f,.04f}}};}
        }
        rig=std::make_unique<DesignedRigBoundary>(*clock,state,lease,terrain,std::vector<Key>{floor});
    }
    DesignedRigBoundary::Receipt entry(int fault=-1,bool authority=true){return rig->enter(rig->current(),authority,policy,in,bodies,joints,shapes,ev,fault);}
    bool step(bool getup=false){return rig->advance(rig->current(),clock->nextNative(),true,ev,getup);}
    DesignedRigBoundary::Receipt recover(int fault=-1){return rig->recover(rig->current(),true,ev,fault);}
};

static void submit(Run& r,Key k,int64_t f,float x){
    check(r.clock->submit(f,{k,x,0,true})==SubmitResult::Accepted,"input accepted");
}
static void used(Run& r,Key k,float x,bool missing=false){
    const auto& u=r.clock->lastUsed();
    auto i=std::find_if(u.begin(),u.end(),[&](const auto& v){return v.input.pawn==k;});
    check(i!=u.end()&&i->input.targetX==x&&i->missing==missing,"exact peer command used");
}

static PredictionSeed capture(Run& r,float pending){
    PredictionSeed s{1,r.session->tick(),r.session->rev(),1,r.clock->origin(),r.peer};
    s.pending={r.peer,pending,0,pending!=0};
    for(auto k:r.session->members()){
        const auto id=r.world.nativeBody(k);
        check(b2Body_IsEnabled(id),"actual enabled capsule in seed");
        PredictionBody x{k,PredictionBody::Pawn,25,86,b2Body_GetMass(id),r.world.pose(k),{k,0,0,false},0};
        const auto& u=r.clock->lastUsed();
        auto it=std::find_if(u.begin(),u.end(),[&](const auto& y){return y.input.pawn==k;});
        if(it!=u.end()){x.applied=it->input;if(!it->missing)x.lastCommand=s.frame;}
        s.bodies.push_back(x);
    }
    return s;
}
int main(){
    Run r(true,true);PredictionDomain client;
    PredictionGeometry geo{1,{{1,{-3000,0},{3000,0}}}};
    auto before=capture(r,200);
    check(before.bodies.size()==2&&client.align(before,geo,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded,"pair seed");
    PredictionSeed predicted;ContactView g;
    check(client.step(before,predicted,g)&&predicted.bodies.size()==2,"pair predicts");
    submit(r,r.peer,r.clock->nextNative(),200);
    auto q=r.entry();check(q.committed,"real rig entry");
    check(r.step(),"real mixed step");used(r,r.peer,200);
    auto active=capture(r,200);
    check(active.bodies.size()==1&&active.bodies[0].key==r.peer&&active.revision>before.revision,"rig omits only disabled host");
    check(client.align(active,geo,SeedOrigin::LocalHistory)==PredictionAlign::Rejected,"new topology requires authority");
    check(client.align(active,geo,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded,"active correction reseeds");
    check(client.align(before,geo,SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected,"old pair refused");
    check(client.step(active,predicted,g)&&predicted.bodies.size()==1&&predicted.bodies[0].pose.p.x>active.bodies[0].pose.p.x,"peer prediction continues");
    std::printf("ACTIVE_CLIENT_PREDICTION_PASS rev=%llu before=%.6f predicted=%.6f\n",(unsigned long long)active.revision,active.bodies[0].pose.p.x,predicted.bodies[0].pose.p.x);
    bool recovered=false;
    for(int i=0;i<600;++i){
        submit(r,r.peer,r.clock->nextNative(),100);
        check(r.step(true),"assisted step");
        auto z=r.recover();
        if(z.committed){recovered=true;break;}
        check(!z.fatal,"safe refusal");
    }
    check(recovered,"actual mixed recovery");
    const auto now=r.clock->nextNative();submit(r,r.cap,now,0);submit(r,r.peer,now,100);
    check(r.clock->advance(now,r.ev),"normal pair step");
    auto after=capture(r,100);
    check(after.bodies.size()==2&&after.revision>active.revision,"recovered pair exact members");
    check(client.align(after,geo,SeedOrigin::LocalHistory)==PredictionAlign::Rejected,"recovery requires authority");
    check(client.align(after,geo,SeedOrigin::AuthorityCorrection)==PredictionAlign::Reseeded,"recovery authority seed");
    check(client.align(active,geo,SeedOrigin::AuthorityCorrection)==PredictionAlign::Rejected,"old active refused");
    check(client.step(after,predicted,g)&&predicted.bodies.size()==2,"pair prediction resumed");
    std::printf("RECOVERED_CLIENT_PREDICTION_PASS rev=%llu bodies=%zu rebuilds=%llu\n",(unsigned long long)after.revision,predicted.bodies.size(),(unsigned long long)client.metrics().rebuilds);
    return 0;
}
