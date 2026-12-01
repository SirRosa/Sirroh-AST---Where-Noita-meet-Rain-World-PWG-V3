// CP73 changed-risk tests: actual existing World/Session/Coordinator.
// No production/native deployment, no claim of actual native actor identity.
#include "fixture.h"
#include "J3NativeJoinOwner32.h"
#include "RigBoundary32.h"
#include "TerrainBoundary32.h"
#include <type_traits>
using namespace d32::p3;
struct Three {
    World world{9,4,16*1024*1024,121};
    std::unique_ptr<Session> session;
    std::unique_ptr<Coordinator> clock;
    std::vector<Event> ev;
    Three(){
        if(!world.box(k(1),{0,-20},{1000,20},0)||
           !world.capsule(k(2),{0,350},30,80,80)||
           !world.capsule(k(3),{600,80.3f},30,80,80)||
           !world.capsule(k(4),{-600,80.3f},30,80,80)||
           !world.capsule(k(5),{900,80.3f},30,80,80)||
           !world.setPawn(k(2))||!world.setPawn(k(3))||!world.setPawn(k(4))||!world.setPawn(k(5)))throw std::runtime_error("world");
        session=std::make_unique<Session>(world,9,std::vector<Key>{k(2),k(3),k(4),k(5)});
        clock=std::make_unique<Coordinator>(*session,9,500);
    }
    auto admission(){return PawnAdmission{k(world.highWater()+1),{-900,200},{},30,80,80};}
};
struct Snapshot {
    uint64_t hash,frame,rev,high,confirmed,missing;
    size_t history;
    std::vector<Key> members;
    std::vector<Event> events;
    bool occupied,limited;
    bool operator==(const Snapshot&)const=default;
};
static Snapshot snap(Three& f){
    auto& w=f.world;auto& s=*f.session;auto& c=*f.clock;
    return {w.stateHash(),w.tick(),w.rev(),w.highWater(),s.confirmedTick(),c.missing(),
            w.historyCount(),s.members(),f.ev,s.structuralOccupied(),s.limitedRig()};
}
static ActiveCommand action(const State& s,float a=.3f,float b=-.2f){
    return {s.stamp,{{{a,140,12,100,2},{b,140,12,100,2}}}};
}
static void reciprocal(){
    Three f;auto& w=f.world;auto& s=*f.session;auto& c=*f.clock;
    RigBoundary first(c,256,1,k(2)),second(c,257,1,k(3));
    static_assert(!std::is_copy_constructible_v<RigBoundary>);
    static_assert(!std::is_move_constructible_v<RigBoundary>);
    auto cap=first.member();check("pre-entry exact capsule",bool(cap));
    auto old=snap(f);
    check("injected first entry rollback cannot claim occupation",!first.enterRig(cap->stamp,true,f.ev,true,EntryProfile::StandingFixture)&&snap(f)==old&&first.member()==cap);
    check("queued departure blocks rig entry before allocation",c.queueRetire(k(4))&&!c.topologyStable());
    old=snap(f);
    check("CP38 still reciprocal pending departure",!first.enterRig(cap->stamp,true,f.ev,false,EntryProfile::StandingFixture)&&snap(f)==old);
    check("ordinary pending departure resolves once",c.advance(c.nextNative(),f.ev)&&!w.valid(k(4))&&c.topologyStable());
    cap=first.member();
    check("first exact limited entry owns existing Session",cap&&first.enterRig(cap->stamp,true,f.ev,false,EntryProfile::StandingFixture)&&s.structuralOccupied()&&s.limitedRig()&&!c.topologyStable());
    auto occupied=first.member();check("actual occupied keys",bool(occupied));
    check("second pre-existing boundary cannot enter",!second.member()&&!second.enterRig(cap->stamp,true,f.ev));
    bool other=false;try{RigBoundary wrong(c,258,1,k(3));}catch(const std::invalid_argument&){other=true;}
    check("second constructor cannot claim occupied Session",other);
    auto a=f.admission();
    old=snap(f);
    check("coordinator join refused before allocation",!c.join(a,f.ev)&&snap(f)==old&&!w.valid(a.key));
    check("direct Session join refused before allocation",!s.join(w.tick(),a,f.ev)&&snap(f)==old);
    check("both retirement routes refuse occupied rig with two actual remaining capsules",s.members().size()==2&&!c.queueRetire(k(3))&&!s.retire(w.tick(),{k(3)},f.ev)&&snap(f)==old);
    check("ordinary coordinator clock cannot advance active rig",!c.advance(c.nextNative(),f.ev)&&snap(f)==old);
    Frame frame{9,w.tick()+1,w.rev(),{{k(3),0,0,false},{k(5),0,0,false}},{}};
    check("direct Session clock cannot bypass owner",!s.advance(frame)&&snap(f)==old);
    std::vector<uint64_t> hashes{99};
    check("ordinary correction cannot cross active barrier",!s.correct(w.tick(),{k(3),0,0,false},&hashes)&&hashes==std::vector<uint64_t>{99}&&snap(f)==old);
    bool refusedConfirm=false;try{(void)s.confirm(w.tick());}catch(const std::invalid_argument&){refusedConfirm=true;}
    check("external confirm cannot rebase active history",refusedConfirm&&snap(f)==old);
    check("ordinary seal cannot orphan occupied links",!c.seal(f.ev)&&!s.seal(w.tick(),f.ev)&&snap(f)==old);
    auto native=c.nextNative();
    check("other real capsule intent remains buffered on existing clock",c.submit(native,{k(3),0,0,false})==SubmitResult::Accepted);
    ActiveSample sample;sample.reactionError=123;
    auto bad=action(*occupied);++bad.completed.pawnGeneration;
    old=snap(f);
    check("wrong active generation cannot consume tick or sample",!first.advanceActive(bad,true,f.ev,sample)&&sample.reactionError==123&&snap(f)==old);
    check("same owner active tick consumes actual peer input once",first.advanceActive(action(*occupied),true,f.ev,sample)&&
          c.nextNative()==native+1&&s.confirmedTick()==w.tick()&&w.historyCount()==1&&
          c.lastUsed().size()==2&&!c.lastUsed()[0].missing&&c.lastUsed()[0].input.pawn==k(3)&&c.lastUsed()[1].missing&&c.lastUsed()[1].input.pawn==k(5));
    auto now=first.member();check("explicit passive step is owner-authorized and confirmed",now&&first.advancePassive(now->stamp,true,f.ev)&&
          c.nextNative()==native+2&&s.confirmedTick()==w.tick()&&w.historyCount()==1);
    check("old passive stamp cannot advance twice",!first.advancePassive(now->stamp,true,f.ev));
}
static void recovery(){
    Three f;auto& w=f.world;auto& s=*f.session;auto& c=*f.clock;
    RigBoundary rig(c,256,1,k(2));
    auto before=rig.member();
    check("recovery fixture starts with a clear standing rig",before&&rig.enterRig(before->stamp,true,f.ev,false,EntryProfile::StandingFixture));
    auto now=rig.member();auto old=snap(f);check("recovery valid live claim",bool(now));
    auto stale=now->stamp;++stale.sequence;
    check("stale recovery keeps occupation",!rig.recoverCapsule(stale,true,.1,f.ev)&&snap(f)==old);
    check("actual injected recovery rolls back and retains occupation",!rig.recoverCapsule(now->stamp,true,.1,f.ev,true)&&snap(f)==old&&rig.member()==now);
    check("actual clear fixture recovery atomically releases occupation",rig.recoverCapsule(now->stamp,true,.1,f.ev)&&
          !s.structuralOccupied()&&c.topologyStable()&&w.tick()==old.frame&&s.confirmedTick()==w.tick());
    auto cap=rig.member();check("recovered same player and generation, no old links",cap&&cap->stamp.player==256&&cap->stamp.pawnGeneration==1&&
          cap->stamp.sequence==2&&std::none_of(now->links.begin(),now->links.end(),[&](Key k){return w.valid(k);})&&
          std::none_of(now->joints.begin(),now->joints.end(),[&](Key k){return w.valid(k);}));
    auto a=f.admission();
    check("ordinary fresh join becomes available only after release",c.join(a,f.ev)&&w.bindingValid(a.key));
    check("ordinary retirement becomes available only after release",c.queueRetire(k(4))&&c.advance(c.nextNative(),f.ev)&&!w.valid(k(4)));
    check("ordinary seal available after released rig",c.seal(f.ev)&&s.closed());
}
static void destruction(){
    Three f;auto& w=f.world;auto& s=*f.session;auto& c=*f.clock;
    auto rig=std::make_unique<RigBoundary>(c,256,1,k(2));auto cap=rig->member();
    check("terminal fixture claims structural owner",cap&&rig->enterRig(cap->stamp,true,f.ev,false,EntryProfile::StandingFixture));
    const auto at=w.tick();const auto rev=w.rev();const auto high=w.highWater();auto events=f.ev;
    auto old=rig->member();rig.reset();
    check("occupied wrapper destruction terminally poisons domain, no hidden delete",!c.healthy()&&!s.healthy()&&s.structuralOccupied()&&
          w.tick()==at&&w.rev()==rev&&w.highWater()==high&&f.ev==events&&old&&w.bindingValid(old->links[0]));
    check("no successor can use failed epoch",!c.advance(c.nextNative(),f.ev)&&!c.join(f.admission(),f.ev)&&!c.queueRetire(k(3)));
}
static void receipt(bool limited){
    World w(9,4,8*1024*1024,61);
    check("receipt fixture",w.segment(k(1),{-5000,0},{5000,0})&&w.capsule(k(2),{0,500},30,80,80)&&
          w.capsule(k(3),{800,85},30,80,80)&&w.setPawn(k(2))&&w.setPawn(k(3)));
    Session s(w,9,{k(2),k(3)});Coordinator clock(s,9,500);RigBoundary rig(clock,256,1,k(2));std::vector<Event> ev;
    auto before=rig.member();check("receipt fixture entry",before&&rig.enterRig(before->stamp,true,ev,false,
          limited?EntryProfile::StandingFixture:EntryProfile::LegacyFixture));
    auto now=rig.member();check("receipt fixture current",bool(now));
    topology::Registry reg;reg.geometryRevision=1;reg.originId=1;reg.terrain={k(1)};
    reg.bodies={k(3),now->links[0],now->links[1],now->links[2]};reg.joints={now->joints[0],now->joints[1]};
    reg.groups={{4,topology::Assembly::PassiveRig,now->links,now->joints}};
    reg.members={{256,1,{},4,{},0},{257,1,k(3),0,{k(3),0,0,false},0}};
    auto seed=topology::AuthorityReceipt::capture(clock,reg,256);
    if(limited)check("limited active rig never emits passive structural receipt",!seed);
    else check("original legacy passive receipt remains eligible in portable fixture",bool(seed));
}
struct Handle{uint64_t id=0;bool valid()const noexcept{return id!=0;}bool operator==(const Handle&)const=default;};
static void peerClaim(){
    Fixture f;check("canonical field fixture for actual common peer binding",f.init());
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const c::PeerPossession hp{{9,{1,101},1},1,1,1},rp{{9,{1,102},2},2,2,2};
    // This is the existing portable peer owner, not an actual UE channel.
    c::PeerBinding binding(m,*f.runtime,*f.clock,ledger,f.registry(),hp,rp);
    auto h=f.w.stateHash();auto at=f.w.tick();auto root=f.runtime->bundle();
    bool denied=false;try{RigBoundary rig(*f.clock,256,1,k(1));}catch(const std::invalid_argument&){denied=true;}
    check("existing peer owner blocks incompatible rig before any body mutation",denied&&f.w.stateHash()==h&&f.w.tick()==at&&
          f.runtime->bundle()==root&&!f.clock->structuralOccupied()&&binding.gameplayIdentity(rp));
    check("ordinary peer continues through same canonical runtime",f.step(1)&&f.w.tick()==at+1);
}
int main(){try{reciprocal();recovery();destruction();receipt(true);receipt(false);peerClaim();
    std::cout<<"CP73_RIG_OCCUPATION_RESULT "<<total<<"/"<<total<<" PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<"CP73_RIG_OCCUPATION_ABORT "<<e.what()<<"\n";return 1;}}
