#include "../J3Followthrough/fixture.h"
#include "J3Membership32.h"
using Phase=c::MembershipPhase;
using RS=c::RemovalStatus;
static topology::Registry liveRegistry(Fixture& f){
    topology::Registry r;
    for(const auto& used:f.clock->lastUsed()){
        const auto key=used.input.pawn;
        r.bodies.push_back(key);
        r.members.push_back({key==k(1)?256u:257u,1,key,0,used.input,used.missing?0:f.clock->tick()});
    }
    return r;
}
static c::RemovalIntent intent(Fixture& f,uint64_t nonce){
    const auto& id=f.runtime->bundle()->bound->id.content;
    return {id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.nextTx,f.clock->tick(),nonce};
}
static const c::RemovalIdentity host{256,1,k(1)},remote{257,1,k(2)};
static void committed(){
    // Remote is the capsule inside removal reach. Host is the unaffected
    // real second capsule. All operations use the existing native owner.
    Fixture f;
    check("committed edit fixture",f.init()&&f.step(60));
    c::Membership m(roster[1],roster[0]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto remoteInside=host;const auto hostOutside=remote;
    auto request=intent(f,1);
    auto reply=gate.submit(remoteInside,request,liveRegistry(f));
    check("actual remote-owned edit admitted",reply.status==RS::Pending&&reply.request==1);
    check("actual native terrain commit",f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present());
    check("actual affected remote falling, host grounded",f.step(20)&&f.w.pose(k(1)).p.z<90&&f.w.ground(k(2)).support.id);
    auto active=f.runtime->bundle();auto root=active->bound->finalRoot;
    auto prior=f.runtime->capture(liveRegistry(f),hostOutside.player);
    auto old=prior?wire::encode(*prior):std::nullopt;
    auto frame=f.clock->tick();auto revision=f.w.rev();auto high=f.w.highWater();
    auto hostPose=f.w.pose(k(2));auto hostSupport=f.w.ground(k(2)).support;
    check("foreign or host logout cannot retire member",!m.begin(*f.clock,*f.runtime,999,1,k(1))&&!m.begin(*f.clock,*f.runtime,hostOutside.player,1,k(2))&&m.phase()==Phase::Pair);
    check("authenticated remote retirement queued exactly once",m.begin(*f.clock,*f.runtime,remoteInside.player,1,k(1))&&m.begin(*f.clock,*f.runtime,remoteInside.player,1,k(1))&&m.phase()==Phase::Departing);
    check("old remote future intent rejected immediately",f.clock->submit(f.clock->nextNative(),{k(1),375,0,true})==SubmitResult::Unknown);
    check("pending membership cannot publish incomplete authority closure",!f.runtime->capture(liveRegistry(f),hostOutside.player));
    check("existing clock commits remote retirement once",f.runtime->step(f.clock->nextNative(),f.ev).stepped&&m.finish(*f.clock,*f.runtime)&&m.phase()==Phase::HostOnly);
    check("removed native capsule, stable host and exact same field lease",!f.w.valid(k(1))&&f.w.bindingValid(k(2))&&f.runtime->bundle()==active&&f.owner->diagnosticRoot()==root&&f.w.highWater()==high&&f.w.rev()>revision&&f.clock->tick()==frame+1);
    check("host support survives membership retirement",f.w.ground(k(2)).support==hostSupport&&std::abs(f.w.pose(k(2)).p.z-hostPose.p.z)<.01f);
    check("rollback across retired membership denied",f.session->confirmedTick()==frame&&!f.session->correct(frame,{k(2),0,0,false})&&f.w.oldestFrame()==frame);
    check("surviving owner registry admits exact one-member closure",gate.retire(remoteInside,liveRegistry(f)));
    auto next=f.runtime->capture(liveRegistry(f),hostOutside.player);auto nextBytes=next?wire::encode(*next):std::nullopt;
    check("singleton receipt exact native closure and unchanged geometry",prior&&next&&nextBytes&&next->seed.members.size()==1&&next->seed.bodies.size()==1&&next->geometry==prior->geometry&&c::matchesParticipants(next->seed,std::span<const c::Participant>(&roster[1],1),257));
    check("old two-member client admission rejects singleton seed",!c::matchesRoster(next->seed,roster,257));
    wire::Gate history;
    check("wire monotonic barrier retires previous member without a geometry edit",old&&history.commit(*old,*prior,wire::Admission::RequiresReseed)&&history.inspect(*nextBytes,*next)==wire::Admission::RequiresReseed&&history.commit(*nextBytes,*next,wire::Admission::RequiresReseed)&&history.inspect(*old,*prior)==wire::Admission::Rejected);
    check("retired generation and nonce refused by actual intent ledger",gate.submit(remoteInside,request,liveRegistry(f)).status==RS::Denied);
    bool motion=true;for(int i=0;i<30;++i){motion&=f.clock->submit(f.clock->nextNative(),{k(2),-100,0,true})==SubmitResult::Accepted;motion&=f.runtime->step(f.clock->nextNative(),f.ev).stepped;}
    check("host alone continues native motion on same solver/clock",motion&&f.clock->tick()==frame+31&&f.w.pose(k(2)).p.x<hostPose.p.x-10&&f.w.ground(k(2)).support==hostSupport&&f.runtime->bundle()==active);
    check("no duplicate retirement or retired member resurrection",m.begin(*f.clock,*f.runtime,remoteInside.player,1,k(1))&&!m.finish(*f.clock,*f.runtime)&&!f.clock->queueRetire(k(1))&&f.w.highWater()==high);
}
static void pending(){
    Fixture f;
    check("pending-edit fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    auto request=intent(f,1);auto r=gate.submit(host,request,liveRegistry(f));
    auto root=f.owner->diagnosticRoot();auto active=f.runtime->bundle();auto native=f.clock->nextNative();
    check("uncommitted edit pending before disconnect",r.status==RS::Pending&&r.request==1&&f.runtime->busy()&&bool(f.pending));
    check("retirement cancels uncommitted edit before the clock boundary",m.begin(*f.clock,*f.runtime,remote.player,remote.generation,remote.capsule)&&!f.runtime->busy()&&f.owner->diagnosticRoot()==root);
    check("cancelled worker may finish but cannot publish",f.drain()&&f.runtime->pump()==j::Code::Cancelled&&f.runtime->bundle()==active);
    auto step=f.runtime->step(native,f.ev);
    check("retirement alone commits, not cancelled terrain",step.stepped&&!step.committed&&m.finish(*f.clock,*f.runtime)&&gate.retire(remote,liveRegistry(f))&&f.owner->diagnosticRoot()==root&&f.runtime->bundle()==active);
    check("original accepted nonce becomes Aborted not another request",gate.submit(host,request,liveRegistry(f)).status==RS::Aborted);
    check("retired peer cannot claim stale or new intent",gate.submit(remote,intent(f,1),liveRegistry(f)).status==RS::Denied);
    check("remaining host still respects original cooldown",gate.submit(host,intent(f,2),liveRegistry(f)).status==RS::Cooldown);
    check("host advances beyond original cooldown",f.step(16));
    auto next=gate.submit(host,intent(f,2),liveRegistry(f));
    check("new host intent preserves request high-water after abort",next.status==RS::Pending&&next.request==2);
    check("host can commit actual terrain independently after retirement",f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present()&&f.owner->diagnosticRoot()->transaction()==2&&!f.w.valid(k(2)));
}
static void staged(){
    Fixture f;
    check("staged render edit fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto request=intent(f,1);auto r=gate.submit(host,request,liveRegistry(f));
    auto root=f.owner->diagnosticRoot();auto active=f.runtime->bundle();
    check("edit has actual staged native content and render token before boundary",r.status==RS::Pending&&f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->readyForCommit()&&f.runtime->busy());
    check("logout cancels staged token without retiring committed render",m.begin(*f.clock,*f.runtime,remote.player,remote.generation,remote.capsule)&&!f.runtime->readyForCommit()&&!f.runtime->busy()&&f.runtime->interactive()&&f.runtime->bundle()==active);
    auto step=f.runtime->step(f.clock->nextNative(),f.ev);
    check("staged cancellation never advances field transaction",step.stepped&&!step.committed&&m.finish(*f.clock,*f.runtime)&&gate.retire(remote,liveRegistry(f))&&f.owner->diagnosticRoot()==root&&f.runtime->interactive());
    check("aborted stage leaves original identity and nonce consumed",gate.submit(host,request,liveRegistry(f)).status==RS::Aborted);
    check("renderer retirement and new accepted host edit still function",f.runtime->pump()!=j::Code::Poisoned&&f.step(16)&&gate.submit(host,intent(f,2),liveRegistry(f)).status==RS::Pending&&f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present()&&f.owner->diagnosticRoot()->transaction()==2);
}
int main(){try{committed();pending();staged();std::cout<<"J3_LIFECYCLE_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;}catch(const std::exception& e){std::cerr<<"J3_LIFECYCLE_ABORT "<<e.what()<<std::endl;return 1;}}
