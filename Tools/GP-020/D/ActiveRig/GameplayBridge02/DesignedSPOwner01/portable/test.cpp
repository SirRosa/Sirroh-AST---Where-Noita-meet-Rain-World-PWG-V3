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
    bool active=false,deny=false;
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
    Key floor{1,1},cap{1,2};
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
    Run(bool obstruction=false,bool foreign=false){
        check(world.box(floor,{0,-5},{3000,5},0,true,.65f),"floor");
        check(world.capsule(cap,{-960,86},25,86,80)&&world.setPawn(cap),"capsule");
        if(obstruction)check(world.box({1,3},{-943,85},{1,4},0,true,0,true),"noncontact obstruction");
        if(foreign)check(world.box({1,3},{0,100},{10,10},1),"foreign dynamic");
        session=std::make_unique<Session>(world,1,std::vector<Key>{cap});
        clock=std::make_unique<Coordinator>(*session,1,100);
        check(clock->advance(100,ev),"first tick");
        ev=session->confirm(world.tick());
        const auto id=world.nativeBody(cap);const auto p=b2Body_GetPosition(id),v=b2Body_GetLinearVelocity(id);
        const auto pose=world.pose(cap);
        state={{1,world.tick(),world.rev(),7,2,0},Owner::Capsule,cap,{},{},world.highWater(),25,86,b2Body_GetMass(id)};
        auto read=RigPolicyBoundary::read(world,state);check(bool(read),"policy capture");policy=*read;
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
    bool step(){return rig->advance(rig->current(),clock->nextNative(),true,ev);}
    DesignedRigBoundary::Receipt recover(int fault=-1){return rig->recover(rig->current(),true,ev,fault);}
};
int main(){
    const auto v=b2GetVersion();check(v.major==3&&v.minor==2&&v.revision==0,"version");
    int rollback=0;
    for(int f=0;f<=69;++f){
        Run r;auto hash=r.world.stateHash(),rev=r.world.rev(),high=r.world.highWater(),tick=r.world.tick();
        auto q=r.entry(f);
        if(!q.restored)std::printf("entry injection %d gap=%s index=%d bodies=%d joints=%d fatal=%d\n",f,q.gap,q.index,q.bodies,q.joints,q.fatal);
        check(!q.committed&&q.restored&&!q.fatal&&r.world.stateHash()==hash&&r.world.rev()==rev&&r.world.highWater()==high&&r.world.tick()==tick&&r.world.healthy()&&!r.lease.active&&!r.rig->active()&&r.session->members()==std::vector<Key>{r.cap}&&b2Body_IsEnabled(r.world.nativeBody(r.cap)),"entry rollback");++rollback;
    }
    std::printf("entry_injected_rollback=%d/70\n",rollback);
    {Run r;auto h=r.world.stateHash();auto q=r.entry(-1,false);check(!q.committed&&!q.restored&&r.world.stateHash()==h,"authority refusal");}
    {Run r;auto h=r.world.stateHash();r.lease.deny=true;auto q=r.entry();check(!q.committed&&q.restored&&!q.fatal&&r.world.stateHash()==h&&!r.lease.active,"lease refusal");}
    {Run r(false,true);auto h=r.world.stateHash();auto q=r.entry();check(!q.committed&&!q.restored&&std::strcmp(q.gap,"DESIGNED_CONTACT_GRAPH_UNREPRESENTABLE")==0&&r.world.stateHash()==h,"unrepresentable graph");}
    Run r;
    auto q=r.entry();
    std::printf("entry=%s bodies=%d joints=%d mass=%.9g px=%.9g pz=%.9g L=%.9g\n",q.gap,q.bodies,q.joints,q.mass,q.momentum.x,q.momentum.z,q.angular);
    check(q.committed&&q.bodies==23&&q.joints==22&&r.lease.active&&r.rig->active()&&r.session->members().empty()&&!b2Body_IsEnabled(r.world.nativeBody(r.cap)),"entry");
    check(std::abs(q.mass-r.in.mass)<.01&&norm(q.momentum-r.in.velocity*r.in.mass)<.01&&std::abs(q.angular)<.01,"actual momentum");
    auto tick=r.world.tick();check(!r.clock->advance(r.clock->nextNative(),r.ev)&&r.world.tick()==tick,"ordinary clock blocked");
    check(r.clock->submit(r.clock->nextNative(),{r.cap,100,0,true})==SubmitResult::Unknown,"ordinary input blocked");
    bool recovered=false;int supportFrame=-1;const char* last="NONE";
    for(int i=0;i<90;++i){
        check(r.step(),"single active tick");
        auto h=r.world.stateHash(),t=r.world.tick();
        auto z=r.recover(0);last=z.gap;
        if(z.restored){supportFrame=i;check(r.world.stateHash()==h&&r.world.tick()==t&&r.rig->active()&&r.lease.active,"recover injection rollback"); 
            for(int f=1;f<=46;++f){auto y=r.recover(f);check(!y.committed&&y.restored&&!y.fatal&&r.world.stateHash()==h&&r.rig->active(),"all recovery rollback");}
            auto y=r.recover();std::printf("recovery=%s support_frame=%d mass=%.9g px=%.9g pz=%.9g L=%.9g\n",y.gap,i,y.mass,y.momentum.x,y.momentum.z,y.angular);
            check(y.committed&&!r.lease.active&&!r.rig->active()&&r.session->members()==std::vector<Key>{r.cap}&&b2Body_IsEnabled(r.world.nativeBody(r.cap)),"recovery");recovered=true;break;}
        check(!z.committed&&!z.fatal&&r.world.stateHash()==h&&r.world.tick()==t,"blocked recovery preserves state");
    }
    std::printf("recovered=%d support_frame=%d last=%s\n",recovered,supportFrame,last);
    if(recovered){
        const auto next=r.clock->nextNative();check(r.clock->submit(next,{r.cap,100,0,true})==SubmitResult::Accepted,"input restored");check(r.clock->advance(next,r.ev),"normal clock restored");Input used;check(r.session->recordedInput(r.world.tick(),r.cap,used)&&used.active&&used.targetX==100,"input consumed");
        std::puts("recovery_rollback=47/47 ordinary_input_consumed=1");
    }else{
        // A physically unsupported passive pose is a real open criterion.
        // Never teleport/force it upright to manufacture acceptance.
        std::puts("RECOVERY_NOT_REACHED_PASSIVE_POSE");
    }
    Run blocked(true,false);auto b=blocked.entry();std::printf("obstruction entry=%s\n",b.gap);
    if(b.committed){bool denied=false;for(int i=0;i<90;++i){check(blocked.step(),"obstruction active step");auto hash=blocked.world.stateHash();auto x=blocked.recover();if(x.committed){std::puts("obstruction no longer intersects current COM");break;}check(!x.fatal&&blocked.world.stateHash()==hash,"obstruction rejection unchanged");if(std::strcmp(x.gap,"DESIGNED_RECOVERY_BLOCKED")==0){denied=true;break;}}std::printf("actual_recovery_collision_refusal=%d\n",denied);}
    std::puts("PORTABLE_ENTRY_AND_OWNER_EXCLUSION_PASS");
    return 0;
}
