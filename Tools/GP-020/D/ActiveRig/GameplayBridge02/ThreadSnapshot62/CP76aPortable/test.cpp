// Real same-world native API test; explicit portable geometry/control and
// lease stub. Not UE old-owner release, original geometry acceptance, or get-up.
#include "GP020P3/RigDesignedOwner32.h"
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
        check(world.box(floor,{0,-5},{3000,5},0,true,.65f),"floor");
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
int main(){
    const auto v=b2GetVersion();check(v.major==3&&v.minor==2&&v.revision==0,"Box2D pin");
    {
        Run r(true,false);const auto h=r.world.stateHash(),tick=r.world.tick();
        auto q=r.entry();check(!q.committed&&!q.restored&&!q.fatal&&r.world.stateHash()==h&&r.world.tick()==tick,"default SP lease denies MP");
        check(r.session->members()==std::vector<Key>{r.cap,r.peer},"denial preserves members");
        submit(r,r.cap,r.clock->nextNative(),100);submit(r,r.peer,r.clock->nextNative(),200);
        check(r.clock->advance(r.clock->nextNative(),r.ev),"ordinary step after refusal");used(r,r.cap,100);used(r,r.peer,200);
        std::puts("DEFAULT_DENIAL_PASS");
    }
    {
        Run r(true,true);const auto h=r.world.stateHash(),tick=r.world.tick();const auto next=r.clock->nextNative();
        submit(r,r.cap,next,100);submit(r,r.peer,next,200);
        r.lease.deny=true;auto q=r.entry();
        check(!q.committed&&q.restored&&!q.fatal&&r.world.stateHash()==h&&r.world.tick()==tick,"lease rollback");
        check(r.session->members()==std::vector<Key>{r.cap,r.peer},"rollback preserves both members");
        check(r.clock->advance(next,r.ev),"ordinary step after rollback");used(r,r.cap,100);used(r,r.peer,200);
        std::puts("MIXED_ENTRY_ROLLBACK_PASS");
    }
    {
        Run r;auto q=r.entry();
        check(q.committed&&r.session->members().empty()&&r.step(),"SP remains functional");
        std::puts("SP_ENTRY_STEP_PASS");
    }
    Run r(true,true);
    const auto next=r.clock->nextNative();const auto before=r.world.pose(r.peer).p.x;
    submit(r,r.cap,next,100);submit(r,r.peer,next,250);submit(r,r.peer,next+1,125);
    auto q=r.entry();std::printf("mixed_entry=%s bodies=%d joints=%d\n",q.gap,q.bodies,q.joints);
    check(q.committed&&q.bodies==23&&q.joints==22&&r.lease.active,"mixed native entry");
    check(r.session->members()==std::vector<Key>{r.peer}&&b2Body_IsEnabled(r.world.nativeBody(r.peer))&&!b2Body_IsEnabled(r.world.nativeBody(r.cap)),"only owner removed");
    const auto tick=r.world.tick();check(!r.clock->advance(next,r.ev)&&r.world.tick()==tick,"ordinary duplicate step refused");
    check(r.clock->submit(next,{r.cap,100,0,true})==SubmitResult::Unknown,"disabled capsule command refused");
    check(r.step()&&r.world.tick()==tick+1,"one mixed step");used(r,r.peer,250);
    check(r.step()&&r.world.tick()==tick+2,"next mixed step");used(r,r.peer,125);
    const auto missing=r.clock->missing();check(r.step(),"missing peer command step");used(r,r.peer,0,true);check(r.clock->missing()==missing+1,"missing counted once");
    for(int i=0;i<60;++i){submit(r,r.peer,r.clock->nextNative(),200);check(r.step(),"peer moving during rig");used(r,r.peer,200);}
    const auto moved=r.world.pose(r.peer).p.x-before;
    check(moved>10&&r.rig->hasTerrainSupport(),"actual peer movement and rig terrain support");
    std::printf("MIXED_NATIVE_STEP_PASS peer_dx_cm=%.6f world_tick=%llu\n",moved,(unsigned long long)r.world.tick());
    bool recovered=false;const char* gap="NOT_RUN";
    for(int i=0;i<600;++i){
        const auto n=r.clock->nextNative();submit(r,r.peer,n,100);
        check(r.step(true),"assisted mixed getup step");used(r,r.peer,100);
        // Keep the next accepted peer command across the actual recovery
        // structural boundary, if recovery is currently permitted.
        auto f=r.clock->nextNative();submit(r,r.peer,f,100);
        auto z=r.recover();gap=z.gap;
        if(z.committed){
            check(r.session->members()==std::vector<Key>{r.cap,r.peer}&&b2Body_IsEnabled(r.world.nativeBody(r.cap))&&!r.lease.active,"both ordinary capsules restored");
            submit(r,r.cap,f,-100);
            check(r.clock->advance(f,r.ev),"normal two member step after recovery");used(r,r.cap,-100);used(r,r.peer,100);
            recovered=true;std::printf("MIXED_RECOVERY_PASS app=%llu\n",(unsigned long long)r.world.tick());break;
        }
        check(!z.fatal&&r.rig->active(),"recovery refusal keeps rig owner");
        // The next loop's same immutable command is already queued.
        check(r.step(true),"consume queued peer command after refusal");used(r,r.peer,100);
    }
    std::printf("mixed_recovered=%d gap=%s\n",recovered,gap);
    if(!recovered){std::puts("MIXED_RECOVERY_NOT_REACHED_CONTROL_GEOMETRY");return 3;}
    std::puts("PORTABLE_TWO_MEMBER_SINGLE_WORLD_PASS");
    return 0;
}
