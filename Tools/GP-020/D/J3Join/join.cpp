#include "../J3Followthrough/fixture.h"
#include "J3JoinAdmission32.h"
#include "J3PeerBinding32.h"
#include "J3NativeRegistry32.h"
#include "J3NativeJoinOwner32.h"
#include "J3ClientRosterObservation32.h"
#include "J3ClientJoinReplica32.h"
#include "J3SessionCapability32.h"
#include "J3VersionedAdmission32.h"
#include "J3DormantJoinReceiver32.h"
#include "../GP020P3/RigBoundary32.h"
namespace FA=pwg::field::a2;
using JR=c::JoinResult;
using JA=c::JoinAdmission;
using Phase=c::MembershipPhase;
static topology::Registry live(Fixture& f,std::span<const c::Participant> members){
    topology::Registry r;
    for(const auto& p:members){
        const auto& used=f.clock->lastUsed();
        auto it=std::find_if(used.begin(),used.end(),[&](const auto& u){return u.input.pawn==p.capsule;});
        if(it==used.end())return {};
        r.bodies.push_back(p.capsule);
        r.members.push_back({p.player,p.generation,p.capsule,0,it->input,it->missing?0:f.clock->tick()});
    }
    return r;
}
static topology::Registry singleton(Fixture& f,const c::Membership& m){
    return live(f,std::span<const c::Participant>(&m.host(),1));
}
static bool retire(Fixture& f,c::Membership& m){
    auto r=m.remote();
    return m.begin(*f.clock,*f.runtime,r.player,r.generation,r.capsule)&&
        f.runtime->step(f.clock->nextNative(),f.ev).stepped&&m.finish(*f.clock,*f.runtime);
}
static void intact(){
    Fixture f;
    check("actual canonical terrain and two native capsules",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto oldRemote=m.remote();
    check("retire original remote on common native boundary",retire(f,m)&&gate.retire({oldRemote.player,oldRemote.generation,oldRemote.capsule},singleton(f,m)));
    auto expectation=JA::expect(*f.runtime);
    check("exact host-only root/frame/revision expectation",expectation&&m.phase()==Phase::HostOnly);
    c::Participant p{257,2,k(f.w.highWater()+1),30,80,80};
    PawnAdmission a{p.capsule,{400,126},{},30,80,80};
    auto old=f.runtime->capture(singleton(f,m),m.host().player);
    auto hash=f.w.stateHash();auto history=f.w.historyCount();auto ev=f.ev;
    auto verify=[&](const c::Participant& member,const PawnAdmission& shape){
        return JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*expectation,member,shape);
    };
    auto admit=[&](const c::Participant& member,const PawnAdmission& shape){
        return JA::admitNativeBoundary(m,*f.runtime,*f.clock,gate,singleton(f,m),*expectation,member,shape,f.ev);
    };
    check("valid new identity, exact descriptor, current canonical field",verify(p,a));
    check("unpermitted ordinary join still rejects native chain",!f.clock->join(a,f.ev)&&f.w.stateHash()==hash);
    auto stale=p;stale.generation=1;
    check("old connection generation rejected",admit(stale,a)==JR::Rejected);
    auto oldKey=p;auto oldPose=a;oldKey.capsule=oldPose.key=m.remote().capsule;
    check("retired app key cannot be resurrected",admit(oldKey,oldPose)==JR::Rejected);
    auto bad=p;auto badPose=a;bad.capsule=badPose.key=k(f.w.highWater()+2);
    check("no caller-selected app key jump",admit(bad,badPose)==JR::Rejected);
    bad=p;bad.player=m.host().player;
    check("host identity cannot be replaced",admit(bad,a)==JR::Rejected);
    bad=p;bad.radius=31;
    check("descriptor mismatch rejected",admit(bad,a)==JR::Rejected);
    bad=p;badPose=a;badPose.velocity.x=std::numeric_limits<float>::infinity();
    check("nonfinite native pose rejected",admit(bad,badPose)==JR::Rejected);
    badPose=a;badPose.position={-20,80};
    check("rounded capsule cannot intersect canonical solid on negative side",admit(p,badPose)==JR::Rejected);
    badPose=a;badPose.position={0,110};
    check("capsule touching canonical floor is conservatively rejected",admit(p,badPose)==JR::Rejected);
    bad=p;badPose=a;bad.radius=badPose.radius=1;bad.half=badPose.halfHeight=2;badPose.position={100,25};
    check("fully buried capsule rejected despite not crossing contour",admit(bad,badPose)==JR::Rejected);
    badPose=a;badPose.position={1275,126};
    check("resident halo is not gameplay owner clearance",admit(p,badPose)==JR::Rejected);
    badPose=a;badPose.position={-400,-100};
    check("unknown lower cells are not fabricated air",admit(p,badPose)==JR::Rejected);
    badPose=a;badPose.position={0,126};
    check("valid terrain but actual native host overlap refuses join",verify(p,badPose)&&admit(p,badPose)==JR::NativeRejected);
    check("all refusals preserve native hash/history/root/events",f.w.stateHash()==hash&&f.w.historyCount()==history&&f.ev==ev&&f.runtime->bundle()->bound==expectation->bound);
    check("step invalidates prepared frame",f.step(1)&&admit(p,a)==JR::Rejected);
    expectation=JA::expect(*f.runtime);
    check("fresh expectation permits rechecking actual pose",expectation&&verify(p,a));
    auto frame=f.clock->tick();auto root=expectation->bound;auto rev=f.w.rev();auto native=f.clock->nextNative();
    old=f.runtime->capture(singleton(f,m),m.host().player);
    check("native capsule admitted at completed frame, no time advance",admit(p,a)==JR::Admitted&&f.w.valid(p.capsule)&&f.w.bindingValid(p.capsule)&&f.clock->nextNative()==native&&f.w.tick()==frame&&f.w.rev()>rev&&f.w.highWater()==p.capsule.id);
    check("same terrain/host, no resurrection and history rebased",f.runtime->bundle()->bound==root&&f.w.bindingValid(m.host().capsule)&&!f.w.valid(m.remote().capsule)&&f.session->confirmedTick()==frame&&f.w.oldestFrame()==frame&&!f.session->correct(frame,{m.host().capsule,0,0,false}));
    check("same proposal cannot be replayed",admit(p,a)==JR::Rejected);
    const c::Roster next{m.host(),p};
    check("pre-step receipt unavailable without actual new member input ledger",!f.runtime->capture(live(f,next),p.player));
    check("old key and dormant new key both reject input",f.clock->submit(native,{m.remote().capsule,100,0,true})==SubmitResult::Unknown&&f.clock->submit(native,{p.capsule,100,0,true})==SubmitResult::Unknown&&m.phase()==Phase::Joining&&f.clock->admissionPending(p.capsule)&&f.step(1));
    auto now=f.runtime->capture(live(f,next),m.host().player);
    auto own=f.runtime->capture(live(f,next),p.player);
    check("actual coherent pair receipts use new generation and exact old geometry",old&&now&&own&&now->geometry==old->geometry&&now->seed.frame==frame+1&&c::matchesRoster(now->seed,next,m.host().player)&&c::matchesRoster(own->seed,next,p.player)&&!c::matchesRoster(own->seed,roster,p.player));
    auto ob=wire::encode(*old),nb=wire::encode(*now);wire::Gate wireGate;
    check("monotonic wire identity transition requires reseed without geometry edit",ob&&nb&&wireGate.commit(*ob,*old,wire::Admission::RequiresReseed)&&wireGate.inspect(*nb,*now)==wire::Admission::RequiresReseed&&wireGate.commit(*nb,*now,wire::Admission::RequiresReseed)&&wireGate.inspect(*ob,*old)==wire::Admission::Rejected);
    check("actual newly admitted capsule lands on native chain",f.step(60)&&f.w.ground(p.capsule).support.id&&std::abs(f.w.pose(p.capsule).p.z-110)<1&&f.runtime->bundle()->bound==root);
}
static void changedField(){
    Fixture f;
    check("changed-field fixture",f.init()&&f.step(60));
    // Host is at the seam. Use the actual host's retained removal ledger,
    // not the old remote identity or a direct bypass of its intent policy.
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority removal(*f.runtime,roster,2,1,20);
    const auto remote=m.remote();const auto host=m.host();
    check("actual remote retires before new terrain operation",retire(f,m)&&removal.retire({remote.player,remote.generation,remote.capsule},singleton(f,m)));
    auto before=JA::expect(*f.runtime);
    check("host-only admission expectation on intact field",bool(before));
    c::Participant p{257,2,k(f.w.highWater()+1),30,80,80};
    PawnAdmission a{p.capsule,{0,100},{},30,80,80};
    check("original solid floor refuses proposed capsule",!JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*before,p,a));
    const auto& id=before->bound->id.content;
    const c::RemovalIntent original{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.nextTx,f.clock->tick(),1};
    auto reply=removal.submit({host.player,host.generation,host.capsule},original,singleton(f,m));
    check("actual authorized surviving host intent pending",reply.status==c::RemovalStatus::Pending&&!JA::expect(*f.runtime));
    check("pending terrain edit closes native admission",JA::admitNativeBoundary(m,*f.runtime,*f.clock,removal,singleton(f,m),*before,p,a,f.ev)==JR::Rejected);
    // Actual canonical change from existing owner path; no fabricated air.
    check("real removal after retirement",f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present());
    check("old root/frame/geometry/highwater cannot authorize join",JA::admitNativeBoundary(m,*f.runtime,*f.clock,removal,singleton(f,m),*before,p,a,f.ev)==JR::Rejected);
    auto expected=JA::expect(*f.runtime);
    check("exact current successor root",expected&&expected->bound->id.content.nextTx==2);
    p.capsule=a.key=k(expected->high+1);
    check("exact deleted cells now admit clearance (not support)",JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*expected,p,a));
    // Actual native admission at a different, clear supported-floor location.
    a.position={-400,126};
    check("new native admission preserves committed destruction",JA::admitNativeBoundary(m,*f.runtime,*f.clock,removal,singleton(f,m),*expected,p,a,f.ev)==JR::Admitted&&f.runtime->bundle()->bound==expected->bound);
    const c::Roster next{m.host(),p};
    check("actual new pair common step",f.step(1));
    auto receipt=JA::offer(m,*f.runtime,*f.clock,live(f,next),1);
    auto bytes=receipt?wire::encode(*receipt):std::nullopt;
    auto payload=FA::J3FieldCodec::encode(expected->bound,FA::j3wire::Kind::Snapshot);
    check("exact new generation receipt and current full field snapshot",bytes&&payload);
    FA::j3wire::Identity identity{expected->bound->finalRoot->config(),f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),1,9,{{0,0},1,2}};
    FA::J3FieldCodec::Decoded decoded;
    std::thread worker([&]{decoded=FA::J3FieldCodec::decode(*payload,identity,{},true);});worker.join();
    c::ClientReplica replica(p.player,std::make_unique<R>(std::make_unique<Mock>()),true,true);
    check("fresh generation independently decodes exact current destroyed field",decoded.value&&decoded.value->bound()->id==expected->bound->id&&decoded.value->bound()->finalRoot!=expected->bound->finalRoot);
    check("retired generation cannot stage new receipt",replica.stage(decoded.value,*bytes,roster)==j::Code::Stale&&!replica.committedRoot());
    check("new roster stages current field and one native prediction closure",replica.stage(decoded.value,*bytes,next)==j::Code::Pending&&replica.pump(next)==j::Code::Pending&&replica.pump(next)==j::Code::Ok&&replica.presentationReady()&&!replica.interactive());
    check("paired topology is not permission to move",!replica.advance({p.capsule,100,0,true},next)&&!replica.alignExact(*bytes,next));
    check("fresh authority frame after independent presentation",f.step(3));
    auto fresh=f.runtime->capture(live(f,next),p.player);
    auto fb=fresh?wire::encode(*fresh):std::nullopt;
    check("fresh actual native receipt aligns and resumes",fb&&replica.alignAuthority(*fb,next)&&replica.interactive()&&replica.gameplay(next)->frame==fresh->seed.frame);
    check("new generation predicts only on current destroyed geometry",replica.advance({p.capsule,0,0,false},next)&&replica.gameplay(next)->geometryRevision==2&&replica.committedRoot()->transaction()==2);
    const c::JoinInstallAck ack{{p.player,p.generation,p.capsule},1,2};
    auto bad=ack;bad.serial=2;
    check("wrong transfer serial cannot activate dormant member",!JA::finalize(m,*f.runtime,*f.clock,removal,live(f,next),bad)&&f.clock->admissionPending(p.capsule));
    bad=ack;bad.authenticated.generation=1;
    check("stale authenticated generation cannot activate new member",!JA::finalize(m,*f.runtime,*f.clock,removal,live(f,next),bad));
    bad=ack;bad.transaction=1;
    check("old field install ACK cannot activate new member",!JA::finalize(m,*f.runtime,*f.clock,removal,live(f,next),bad));
    check("movement remains blocked while host keeps common clock",f.clock->submit(f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Unknown&&f.clock->submit(f.clock->nextNative(),{host.capsule,0,0,false})==SubmitResult::Accepted&&f.step(1));
    check("exact matched install ACK activates existing native member and rebinds sole ledger",JA::finalize(m,*f.runtime,*f.clock,removal,live(f,next),ack)&&m.phase()==Phase::Pair&&m.remote().capsule==p.capsule&&!f.clock->admissionPending(p.capsule));
    check("old host nonce and committed request survive new peer",removal.submit({host.player,host.generation,host.capsule},original,live(f,next)).status==c::RemovalStatus::Committed);
    check("retired peer cannot issue destruction",removal.submit({remote.player,remote.generation,remote.capsule},original,live(f,next)).status==c::RemovalStatus::Denied);
    const c::RemovalIntent freshIntent{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,2,f.clock->tick(),1};
    check("new peer uses fresh nonce ledger but still obeys real reach",removal.submit({p.player,p.generation,p.capsule},freshIntent,live(f,next)).status==c::RemovalStatus::Denied);
    check("replayed installation cannot reactivate",!JA::finalize(m,*f.runtime,*f.clock,removal,live(f,next),ack));
    check("only new active key can submit native command",f.clock->submit(f.clock->nextNative(),{remote.capsule,100,0,true})==SubmitResult::Unknown&&f.clock->submit(f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Accepted&&f.step(1));
}
static void cancelledJoin(){
    Fixture f;
    check("cancelled admission fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();
    const auto id=f.runtime->bundle()->bound->id.content;
    const c::RemovalIntent original{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.nextTx,f.clock->tick(),1};
    check("host has pending request before original peer logout",gate.submit({host.player,host.generation,host.capsule},original,f.registry()).status==c::RemovalStatus::Pending);
    check("retirement cancels pending edit before common step",m.begin(*f.clock,*f.runtime,old.player,old.generation,old.capsule)&&f.drain()&&f.runtime->pump()==j::Code::Cancelled);
    check("real retirement cancels pending edit without losing host ledger",f.step(1)&&m.finish(*f.clock,*f.runtime)&&gate.retire({old.player,old.generation,old.capsule},singleton(f,m)));
    check("cancelled original intent recorded as aborted",gate.submit({host.player,host.generation,host.capsule},original,singleton(f,m)).status==c::RemovalStatus::Aborted);
    auto exp=JA::expect(*f.runtime);
    check("stable host-only expectation",bool(exp));
    c::Participant p{old.player,2,k(f.w.highWater()+1),30,80,80};
    PawnAdmission a{p.capsule,{400,126},{},30,80,80};
    check("new dormant capsule exists",JA::admitNativeBoundary(m,*f.runtime,*f.clock,gate,singleton(f,m),*exp,p,a,f.ev)==JR::Admitted&&f.step(1));
    const c::Roster next{host,p};
    check("host terrain request is Busy while new member dormant",gate.submit({host.player,host.generation,host.capsule},original,live(f,next)).status==c::RemovalStatus::Busy);
    check("dormant new member cannot request terrain destruction",gate.submit({p.player,p.generation,p.capsule},original,live(f,next)).status==c::RemovalStatus::Denied);
    auto offered=JA::offer(m,*f.runtime,*f.clock,live(f,next),1);
    check("pending peer offered actual neutral pair snapshot",bool(offered));
    const c::RemovalIdentity authentic{p.player,p.generation,p.capsule};
    auto forged=authentic;forged.generation=1;
    check("stale generation cannot cancel current admission",!JA::cancel(m,*f.runtime,*f.clock,forged));
    check("actual pending peer cancels before install",JA::cancel(m,*f.runtime,*f.clock,authentic)&&m.phase()==Phase::Departing&&f.clock->submit(f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Unknown);
    const auto boundary=f.clock->tick();const auto high=f.w.highWater();
    check("cancelled dormant native member retired once, host continues",f.step(1)&&m.finish(*f.clock,*f.runtime)&&m.phase()==Phase::HostOnly&&f.clock->tick()==boundary+1&&!f.w.valid(p.capsule)&&!f.clock->admissionPending(p.capsule)&&f.w.highWater()==high&&f.runtime->bundle()->bound==exp->bound);
    check("old install ACK after cancellation has no effect",!JA::finalize(m,*f.runtime,*f.clock,gate,singleton(f,m),{authentic,1,1}));
    check("cancelled admission releases terrain gate without losing original host outcome",gate.submit({host.player,host.generation,host.capsule},original,singleton(f,m)).status==c::RemovalStatus::Aborted);
    auto fresh=JA::expect(*f.runtime);
    check("new expectation after cancelling join",bool(fresh));
    p.capsule=a.key=k(f.w.highWater()+1);
    check("attempted generation tombstone cannot be reused",!JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*fresh,p,a));
    ++p.generation;
    check("next distinct generation may prepare but no implicit admission",JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*fresh,p,a)&&!f.w.valid(p.capsule));
    check("host native simulation advances after failed connection",f.step(16));
    const c::RemovalIntent retry{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.nextTx,f.clock->tick(),2};
    auto reply=gate.submit({host.player,host.generation,host.capsule},retry,singleton(f,m));
    check("next host request id continues after cancelled join and original abort",reply.status==c::RemovalStatus::Pending&&reply.request==2);
    check("host edit worker and staged render complete",f.drain()&&f.runtime->pump()==j::Code::Ok);
    check("host commits actual terrain after cancelled admission",f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present()&&f.runtime->bundle()->bound->id.content.nextTx==2);
    // a.key was only an uncommitted proposal and may now belong to a new
    // terrain feature. The *actually admitted and retired* key never returns.
    check("retired admitted key stays absent; earlier uncommitted offer is stale",!f.w.valid(authentic.capsule)&&
        !JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*fresh,p,a));
}

static void boundedRecovery(){
    using namespace std::chrono;
    Fixture f;
    check("retry fixture actual authority",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();
    check("retry fixture retires actual remote",retire(f,m)&&gate.retire({old.player,old.generation,old.capsule},singleton(f,m)));
    const auto exp=JA::expect(*f.runtime);
    c::Participant p{old.player,old.generation+1,k(f.w.highWater()+1),30,80,80};
    PawnAdmission a{p.capsule,{400,126},{},30,80,80};
    const auto start=steady_clock::now();
    const c::Roster next{host,p};
    const c::RemovalIdentity auth{p.player,p.generation,p.capsule};
    check("retry fixture admits actual dormant key",exp&&JA::admitNativeBoundary(m,*f.runtime,*f.clock,gate,singleton(f,m),*exp,p,a,f.ev,start)==JR::Admitted&&f.step(1));
    bool prepareCalled=false;
    check("failed snapshot preparation leaves first serial unused",
          !JA::offerPrepared(m,*f.runtime,*f.clock,live(f,next),1,[&](const wire::Packet&){prepareCalled=true;return false;},start+seconds(1))&&prepareCalled&&
          !JA::finalize(m,*f.runtime,*f.clock,gate,live(f,next),{auth,1,1},start+seconds(1)));
    auto receipt=JA::offer(m,*f.runtime,*f.clock,live(f,next),1,start+seconds(1));
    check("first authenticated channel offer captures current pair",bool(receipt));
    auto stale=auth;stale.generation=old.generation;
    auto wrong=auth;wrong.capsule=old.capsule;
    check("stale generation and key cannot request recovery",!JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),stale,1,2,start+seconds(2))&&
          !JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),wrong,1,2,start+seconds(2)));
    check("wrong old serial and nonconsecutive next serial rejected",!JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,2,3,start+seconds(2))&&
          !JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,1,3,start+seconds(2)));
    check("clock advances while dormant",f.step(3));
    prepareCalled=false;
    check("failed retry preparation does not consume serial or retry count",
          !JA::retryPrepared(m,*f.runtime,*f.clock,live(f,next),auth,1,2,[&](const wire::Packet&){prepareCalled=true;return false;},start+seconds(5))&&prepareCalled);
    auto retry=JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,1,2,start+seconds(5));
    check("recovery captures actual newer native receipt for same field and key",retry&&retry->seed.frame>receipt->seed.frame&&retry->geometry==receipt->geometry&&c::matchesRoster(retry->seed,next,p.player));
    check("old ACK and duplicate retry cannot activate or reset",!JA::finalize(m,*f.runtime,*f.clock,gate,live(f,next),{auth,1,1},start+seconds(6))&&
        !JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,1,2,start+seconds(6))&&f.clock->admissionPending(p.capsule));
    check("actual second recovery follows a new common frame",f.step(2)&&bool(JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,2,3,start+seconds(10))));
    check("third recovery denied and dormant input still blocked",!JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,3,4,start+seconds(12))&&
          f.clock->submit(f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Unknown);
    check("watchdog does not retire before absolute deadline",JA::expire(m,*f.runtime,*f.clock,start+seconds(29))==c::JoinExpiry::Waiting);
    check("only latest authenticated install before deadline finalizes",!JA::finalize(m,*f.runtime,*f.clock,gate,live(f,next),{auth,2,1},start+seconds(29))&&
          JA::finalize(m,*f.runtime,*f.clock,gate,live(f,next),{auth,3,1},start+seconds(29))&&m.phase()==Phase::Pair);
    check("completed admission has no active watchdog or retry",JA::expire(m,*f.runtime,*f.clock,start+seconds(31))==c::JoinExpiry::Inactive&&
          !JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,3,4,start+seconds(31))&&
          f.clock->submit(f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Accepted&&f.step(1));
}
static void joinTimeouts(){
    using namespace std::chrono;
    // Test both a silent peer before first offer and an installed/ACK-late
    // peer after a recovery request. No fabricated time or extra solver step
    // is used to change physics; only the owner deadline is injected.
    for(bool offered:{false,true}){
        Fixture f;
        check("watchdog actual fixture",f.init()&&f.step(60));
        c::Membership m(roster[0],roster[1]);
        c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
        const auto host=m.host(),old=m.remote();
        check("watchdog fixture retires original remote",retire(f,m)&&gate.retire({old.player,old.generation,old.capsule},singleton(f,m)));
        const auto exp=JA::expect(*f.runtime);
        c::Participant p{old.player,old.generation+1,k(f.w.highWater()+1),30,80,80};
        PawnAdmission a{p.capsule,{400,126},{},30,80,80};
        const auto start=steady_clock::now();
        const c::Roster next{host,p};
        const c::RemovalIdentity auth{p.player,p.generation,p.capsule};
        check("watchdog admits real dormant member",exp&&JA::admitNativeBoundary(m,*f.runtime,*f.clock,gate,singleton(f,m),*exp,p,a,f.ev,start)==JR::Admitted&&f.step(1));
        if(offered){
            check("late recovery near deadline is allowed but cannot extend it",JA::offer(m,*f.runtime,*f.clock,live(f,next),1,start+seconds(1))&&
                  f.step(1)&&JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,1,2,start+seconds(29)));
            check("late install ACK at deadline cannot activate",!JA::finalize(m,*f.runtime,*f.clock,gate,live(f,next),{auth,2,1},start+seconds(30)));
            check("expired retry denied even with one retry remaining",!JA::retryOffer(m,*f.runtime,*f.clock,live(f,next),auth,2,3,start+seconds(30)));
        }else{
            check("first offer cannot start after deadline",!JA::offer(m,*f.runtime,*f.clock,live(f,next),1,start+seconds(30)));
        }
        check("before deadline watchdog has no side effects",JA::expire(m,*f.runtime,*f.clock,start+seconds(29))==c::JoinExpiry::Waiting&&
            m.phase()==Phase::Joining&&f.clock->admissionPending(p.capsule));
        const auto frame=f.clock->tick(),high=f.w.highWater();
        check("watchdog schedules only exact dormant capsule retirement",JA::expire(m,*f.runtime,*f.clock,start+seconds(30))==c::JoinExpiry::Retiring&&
              m.phase()==Phase::Departing&&f.w.valid(p.capsule)&&f.clock->tick()==frame&&f.w.highWater()==high);
        check("duplicate watchdog and delayed ACK cannot revive retirement",JA::expire(m,*f.runtime,*f.clock,start+seconds(31))==c::JoinExpiry::Inactive&&
            !JA::finalize(m,*f.runtime,*f.clock,gate,live(f,next),{auth,2,1},start+seconds(31)));
        check("normal common boundary retires key once and preserves root",f.step(1)&&m.finish(*f.clock,*f.runtime)&&
            m.phase()==Phase::HostOnly&&f.clock->tick()==frame+1&&f.w.highWater()==high&&!f.w.valid(p.capsule)&&
            !f.clock->admissionPending(p.capsule)&&f.runtime->bundle()->bound==exp->bound);
        const auto fresh=JA::expect(*f.runtime);
        p.capsule=a.key=k(f.w.highWater()+1);
        check("timed out generation remains tombstoned, fresh generation may prepare",fresh&&
            !JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*fresh,p,a));
        ++p.generation;
        check("host continues and next logical generation is admissible",JA::verifyNativeExpectation(m,*f.runtime,*f.clock,singleton(f,m),*fresh,p,a)&&f.step(2));
    }
}

static void trustedBinding(){
    using namespace std::chrono;
    Fixture f;
    check("binding actual world fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();
    const auto epoch=host.capsule.epoch;
    const c::PeerPossession hp{{epoch,{1,101},1},1,1,1},rp{{epoch,{1,102},2},2,2,2};
    auto rejects=[&](c::Membership& mm,c::RemovalAuthority& ledger,topology::Registry registry){
        try{c::PeerBinding attempt(mm,*f.runtime,*f.clock,ledger,std::move(registry),hp,rp);}
        catch(const std::invalid_argument&){return true;}
        return false;
    };
    check("binding rejects missing actual initial registry without claiming owner",rejects(m,gate,{}));
    auto forgedMember=old;forgedMember.player+=100;
    c::Membership fake(host,forgedMember);
    check("binding rejects invented logical member with actual native key",rejects(fake,gate,live(f,roster)));
    Fixture other;
    check("foreign actual runtime available for wrong-ledger proof",other.init()&&other.step(60));
    c::RemovalAuthority foreign(*other.runtime,roster,2,1,20);
    check("binding rejects removal ledger from other actual runtime",rejects(m,foreign,live(f,roster)));
    c::PeerBinding binding(m,*f.runtime,*f.clock,gate,live(f,roster),hp,rp);
    check("second binding cannot reset same runtime owner or generation history",rejects(m,gate,live(f,roster)));
    c::Membership duplicate(host,old);
    check("new membership object cannot bypass actual runtime one-time binding claim",rejects(duplicate,gate,live(f,roster)));
    const auto t=steady_clock::now();
    auto oldId=binding.gameplayIdentity(rp);
    check("actual original possession resolves logical slot",oldId&&oldId->player==old.player&&oldId->generation==old.generation&&oldId->capsule==old.capsule);
    auto forged=rp;forged.pawn=999;
    check("host or swapped pawn cannot impersonate remote",!binding.gameplayIdentity(hp)&&!binding.gameplayIdentity(forged)&&!binding.depart(hp.connection));
    c::PeerConnection next{epoch,rp.connection.principal,3};
    check("live peer cannot reserve another connection",!binding.reserve(next,t));
    check("trusted actual logout revokes immediately, native retirement still queued",binding.depart(rp.connection)&&
          !binding.gameplayIdentity(rp)&&f.w.valid(old.capsule)&&m.phase()==Phase::Departing&&!binding.reserve(next,t));
    check("native actual boundary retires old member and original ledger",f.step(1)&&m.finish(*f.clock,*f.runtime)&&
          gate.retire({old.player,old.generation,old.capsule},singleton(f,m)));
    const auto wrongIssuer=c::PeerConnection{epoch,{2,102},3};
    const auto wrongSubject=c::PeerConnection{epoch,{1,103},3};
    const auto wrongEpoch=c::PeerConnection{epoch+1,rp.connection.principal,3};
    check("reject old connection, wrong principal issuer/subject, wrong epoch",!binding.reserve(rp.connection,t)&&
          !binding.reserve(wrongIssuer,t)&&!binding.reserve(wrongSubject,t)&&!binding.reserve(wrongEpoch,t));
    auto generation=binding.reserve(next,t);
    check("reserve one exact new connection and burn generation",generation&&*generation==old.generation+1&&
          !binding.reserve({epoch,next.principal,4},t)&&!binding.cancel(rp.connection));
    check("reservation timeout does not alter physics",binding.expire(t+seconds(29))==c::PeerExpiry::Waiting&&
          binding.expire(t+seconds(30))==c::PeerExpiry::ReservationExpired&&m.phase()==Phase::HostOnly&&!binding.reserve(next,t+seconds(30)));
    next.incarnation=4;
    generation=binding.reserve(next,t+seconds(31));
    check("timed-out pre-native generation and connection cannot be reused",generation&&*generation==old.generation+2);
    check("exact connection cancellation burns another generation",binding.cancel(next)&&!binding.reserve(next,t+seconds(32)));
    next.incarnation=5;
    generation=binding.reserve(next,t+seconds(33));
    check("fresh stable logical member receives third new generation",generation&&*generation==old.generation+3);
    const c::PeerPossession actual{next,3,3,3};
    const auto expected=JA::expect(*f.runtime);
    const c::Participant p{old.player,*generation,k(f.w.highWater()+1),30,80,80};
    PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    auto oldActor=actual;oldActor.pawn=rp.pawn;
    auto wrongConnection=actual;wrongConnection.connection.incarnation=6;
    check("stale pawn or unreserved connection cannot create native body",expected&&
          binding.admit(oldActor,singleton(f,m),*expected,shape,f.ev,t+seconds(34))==JR::Rejected&&
          binding.admit(wrongConnection,singleton(f,m),*expected,shape,f.ev,t+seconds(34))==JR::Rejected&&!f.w.valid(p.capsule));
    check("actual bound possession admits exact fresh native key",binding.admit(actual,singleton(f,m),*expected,shape,f.ev,t+seconds(35))==JR::Admitted&&
          f.w.bindingValid(p.capsule)&&f.step(1)&&!binding.gameplayIdentity(actual));
    const c::Roster pair{host,p};
    auto wrongState=actual;wrongState.playerState=4;
    check("pending actual possession only may obtain fresh native offer",!binding.offer(rp,live(f,pair),1,t+seconds(36))&&
          !binding.offer(wrongState,live(f,pair),1,t+seconds(36))&&bool(binding.offer(actual,live(f,pair),1,t+seconds(36))));
    check("stale controller cannot retry or ACK",!binding.retry(wrongState,live(f,pair),1,2,t+seconds(37))&&
          !binding.install(rp,live(f,pair),1,1,t+seconds(37))&&!binding.cancel(rp.connection));
    check("only exact new binding advances native retry serial",bool(binding.retry(actual,live(f,pair),1,2,t+seconds(38)))&&
          !binding.install(actual,live(f,pair),1,1,t+seconds(39)));
    check("actual owner ACK still requires current field and serial",!binding.install(actual,live(f,pair),2,2,t+seconds(39))&&
          !binding.install(wrongState,live(f,pair),2,1,t+seconds(39))&&binding.install(actual,live(f,pair),2,1,t+seconds(40)));
    const auto freshId=binding.gameplayIdentity(actual);
    check("active logical slot derives exact fresh generation/key only",freshId&&freshId->player==old.player&&freshId->generation==*generation&&freshId->capsule==p.capsule&&
          !binding.gameplayIdentity(rp)&&!binding.gameplayIdentity(wrongState)&&!binding.depart(rp.connection)&&
          binding.expire(t+seconds(100))==c::PeerExpiry::Inactive);
    check("second actual logout revokes active new generation",binding.depart(next)&&!binding.gameplayIdentity(actual)&&f.step(1)&&m.finish(*f.clock,*f.runtime)&&
          gate.retire({p.player,p.generation,p.capsule},singleton(f,m))&&!f.w.valid(p.capsule));
    next.incarnation=6;
    const auto again=binding.reserve(next,t+seconds(101));
    check("rejoin generation remains monotonic after second retirement",again&&*again==p.generation+1);
    const auto exp=JA::expect(*f.runtime);
    const c::PeerPossession late{next,4,4,4};
    const c::Participant p2{old.player,*again,k(f.w.highWater()+1),30,80,80};
    shape.key=p2.capsule;
    // The native admission at 29s must not restart the reservation deadline.
    check("late actual possession uses original absolute deadline",exp&&binding.admit(late,singleton(f,m),*exp,shape,f.ev,t+seconds(130))==JR::Admitted&&f.step(1));
    const c::Roster pair2{host,p2};
    check("late offer at original deadline rejected and watchdog retires exact key",!binding.offer(late,live(f,pair2),1,t+seconds(131))&&
          binding.expire(t+seconds(131))==c::PeerExpiry::Retiring&&!binding.gameplayIdentity(late)&&m.phase()==Phase::Departing);
    check("timeout native retirement advances common clock and preserves host field",f.step(1)&&m.finish(*f.clock,*f.runtime)&&
          !f.w.valid(p2.capsule)&&f.runtime->bundle()->bound==exp->bound&&f.step(4));
    check("timed-out connection and stale actor generation never regain gameplay",!binding.reserve(next,t+seconds(132))&&!binding.gameplayIdentity(late)&&
          !binding.install(late,singleton(f,m),1,1,t+seconds(132))&&!binding.cancel(next));
}

static void dormantCorrectionBoundary(){
    Fixture f;
    check("dormant authority fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();
    d32::p3::RigBoundary rig(*f.clock,host.player,host.generation,host.capsule);
    check("existing same-world rig boundary available before membership transition",bool(rig.member()));
    Fixture foreign;
    check("foreign same epoch runtime fixture",foreign.init()&&foreign.step(60));
    auto hash=f.w.stateHash(),otherHash=foreign.w.stateHash();
    check("wrong native coordinator cannot begin membership or alter either world",
          !m.begin(*foreign.clock,*f.runtime,old.player,old.generation,old.capsule)&&
          m.phase()==Phase::Pair&&f.w.stateHash()==hash&&foreign.w.stateHash()==otherHash);
    check("actual remote queues retire and closes topology transition",m.begin(*f.clock,*f.runtime,old.player,old.generation,old.capsule)&&!f.clock->topologyStable()&&f.step(1));
    check("foreign finish cannot close or complete real departure",!m.finish(*foreign.clock,*f.runtime)&&m.phase()==Phase::Departing);
    check("correct owner completes retirement",m.finish(*f.clock,*f.runtime)&&f.clock->topologyStable()&&
          gate.retire({old.player,old.generation,old.capsule},singleton(f,m)));
    auto oldRig=rig.member();
    check("existing rig boundary remains available in stable host-only state",bool(oldRig));
    const auto exp=JA::expect(*f.runtime);
    const c::Participant p{old.player,old.generation+1,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    check("admit exact dormant key",exp&&JA::admitNativeBoundary(m,*f.runtime,*f.clock,gate,singleton(f,m),*exp,p,shape,f.ev)==JR::Admitted);
    check("all topology transitions gated during dormancy",f.clock->admissionPending()&&!f.clock->topologyStable());
    const auto rigHash=f.w.stateHash(),rigHistory=f.w.historyCount(),rigRevision=f.w.rev(),rigHigh=f.w.highWater();
    const auto rigEvents=f.ev;const auto rigFrame=f.clock->nextNative();
    auto currentStamp=oldRig->stamp;currentStamp.tick=f.w.tick();currentStamp.revision=f.w.rev();
    check("actual existing rig boundary cannot observe or enter during dormant join",
          !rig.member()&&!rig.enterRig(currentStamp,true,f.ev)&&!rig.recoverCapsule(currentStamp,true,.1,f.ev));
    bool newRigRejected=false;
    try{d32::p3::RigBoundary refused(*f.clock,p.player,p.generation,p.capsule);}
    catch(const std::invalid_argument&){newRigRejected=true;}
    check("fresh rig constructor cannot bind dormant native key",newRigRejected);
    check("rig refusal preserves exact native world history events and clock",
          f.w.stateHash()==rigHash&&f.w.historyCount()==rigHistory&&f.w.rev()==rigRevision&&
          f.w.highWater()==rigHigh&&f.ev==rigEvents&&f.clock->nextNative()==rigFrame&&
          f.w.bindingValid(host.capsule)&&f.w.bindingValid(p.capsule));
    const auto at=f.w.tick();
    hash=f.w.stateHash();auto ev=f.ev;
    check("host cannot be retired to leave uninstalled capsule as authority",
          !f.clock->queueRetire(host.capsule)&&!f.session->retire(at,{host.capsule},f.ev)&&
          f.w.stateHash()==hash&&f.ev==ev);
    Frame forged{host.capsule.epoch,at+1,f.w.rev(),{{host.capsule,0,0,false},{p.capsule,100,200,true}},{}};
    check("direct session input cannot bypass dormant coordinator",!f.session->advance(forged)&&f.w.tick()==at&&f.w.stateHash()==hash);
    check("actual common clock runs neutral dormant input",f.step(3));
    const auto first=at+1;
    const auto last=f.w.tick();
    hash=f.w.stateHash();
    check("historical correction cannot inject dormant input",!f.session->correct(first,{p.capsule,100,200,true})&&f.w.stateHash()==hash);
    Input hostRecorded;
    check("host replay across dormant interval remains valid without reopening remote",f.session->recordedInput(first,host.capsule,hostRecorded)&&f.session->correct(first,hostRecorded)&&f.session->healthy());
    hash=f.w.stateHash();
    const c::Roster pair{host,p};
    auto receipt=JA::offer(m,*f.runtime,*f.clock,live(f,pair),1);
    check("actual current pair offered",bool(receipt));
    const auto& id=exp->bound->id.content;
    j::Request req;req.key=id.request;req.key.id=1;req.authorityPlayer=host.player;req.intentTick=f.w.tick();req.baseTransaction=id.nextTx;
    check("lower level terrain owner also refuses during native join",f.runtime->submit(req).code==j::Code::Busy&&!f.runtime->busy()&&f.runtime->bundle()->bound==exp->bound);
    check("authentic install opens topology only after native owner finalization",JA::finalize(m,*f.runtime,*f.clock,gate,live(f,pair),{{p.player,p.generation,p.capsule},1,id.nextTx})&&
          !f.clock->admissionPending()&&f.clock->topologyStable()&&m.phase()==Phase::Pair);
    check("rig boundary reopens only after authentic native finalization",bool(rig.member()));
    check("post-ACK replay cannot retrospectively authorize pre-ACK movement",
          !f.session->correct(first,{p.capsule,100,0,true})&&!f.session->correct(last,{p.capsule,0,200,true})&&f.w.stateHash()==hash);
    check("actual activated native input runs only from next common frame",
          f.clock->submit(f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Accepted&&f.step(1));
    check("valid post-ACK correction remains possible",
          f.session->correct(last+1,{p.capsule,0,0,false})&&f.session->healthy()&&f.w.tick()==last+1);
    Input observed;
    check("replayed pre-ACK interval remains neutral",
          f.session->recordedInput(first,p.capsule,observed)&&observed==Input{p.capsule,0,0,false}&&
          !f.session->correct(last,{p.capsule,100,0,true}));
}

// Synthetic native object handles exercise the bookkeeping only; no UE login
// or account authentication is represented by these fixtures.
struct TestNativeObject{
    uint64_t serial=0;
    bool alive=true;
    bool valid()const noexcept{return serial&&alive;}
    bool operator==(const TestNativeObject& other)const noexcept{return serial==other.serial;}
};
static void nativeRegistry(){
    using O=TestNativeObject;
    using V=c::VerifiedConnection<O>;
    using N=c::NativeObjects<O>;
    c::NativePeerRegistry<O> reg(77,5);
    const c::PeerPrincipal host{1,1},remote{1,2};
    check("registry rejects no proof, wrong epoch and empty principal",
          !reg.reserve(V{77,host,0,{1}})&&!reg.reserve(V{76,host,1,{1}})&&!reg.reserve(V{77,{},1,{1}}));
    auto h=reg.reserve(V{77,host,1,{1}});
    auto r=reg.reserve(V{77,remote,2,{2}});
    check("two trusted observations receive distinct monotonic native connections",h&&r&&h->incarnation<r->incarnation);
    check("pending observations confer no possession and duplicate principal/third role refused",
          !reg.observe(*r,N{{2},{3},{4},{5}})&&!reg.reserve(V{77,remote,3,{3}})&&!reg.reserve(V{77,{1,3},4,{3}}));
    const N ho{{1},{10},{11},{12}},ro{{2},{20},{21},{22}};
    check("mixed connection and partial possession refuse",!reg.attach(*r,ho)&&!reg.attach(*r,N{{2},{20},{21},{0}}));
    auto hp=reg.attach(*h,ho),rp=reg.attach(*r,ro);
    check("exact two-phase native attachment issues ordered actor incarnations",
          hp&&rp&&hp->controller>r->incarnation&&hp->pawn<rp->controller&&rp->controller<rp->playerState&&rp->playerState<rp->pawn);
    check("same exact native possession is read-only and cannot reattach",
          reg.observe(*r,ro)==rp&&!reg.attach(*r,ro));
    auto swapped=ro;swapped.playerState={23};
    auto dead=ro;dead.pawn.alive=false;
    check("new PlayerState, dead pawn or other controller cannot inherit old token",
          !reg.observe(*r,swapped)&&!reg.observe(*r,dead)&&!reg.observe(*r,ho));
    check("foreign or mismatched logout cannot revoke actual binding",
          !reg.close(*r,{1})&&!reg.close(*h,{2})&&!reg.closePossession(*r,{10})&&reg.observe(*r,ro)==rp);
    check("exact destroyed channel revokes; old object and proof cannot reenter",
          reg.connectionForController({20,false})==r&&reg.closePossession(*r,{20,false})&&!reg.connectionForController({20})&&!reg.observe(*r,ro)&&!reg.reserve(V{77,remote,5,{2}})&&!reg.reserve(V{77,remote,2,{3}})&&!reg.reserve(V{77,remote,3,{3}})&&!reg.reserve(V{77,remote,4,{3}})&&!reg.reserve(V{77,remote,5,{3}}));
    auto r2=reg.reserve(V{77,remote,6,{3}});
    check("fresh channel receives fresh connection incarnation",r2&&r2->incarnation>rp->pawn);
    check("old controller, state and pawn tombstones remain denied independently",
          !reg.attach(*r2,N{{3},{20},{31},{32}})&&!reg.attach(*r2,N{{3},{30},{21},{32}})&&!reg.attach(*r2,N{{3},{30},{31},{22}}));
    const N ro2{{3},{30},{31},{32}};
    auto rp2=reg.attach(*r2,ro2);
    check("fresh native objects attach, stale exact logout cannot revoke successor",
          rp2&&rp2->controller>rp->pawn&&!reg.close(*r,{2})&&!reg.closePossession(*r2,{20})&&reg.connectionForController({30})==r2&&reg.observe(*r2,ro2)==rp2);
    check("old possession cannot resolve successor and cross-role object alias refuses",
          !reg.observe(*r2,ro)&&!reg.observe(*r2,ho)&&!reg.attach(*r2,N{{3},{30},{30},{32}}));
    check("reservation cancellation also burns native channel",reg.close(*r2,{3}));
    auto r3=reg.reserve(V{77,remote,7,{4}});
    check("pre-possession cancellation denies reused object even with higher proof",r3&&reg.close(*r3,{4})&&!reg.reserve(V{77,remote,8,{4}}));
    auto r4=reg.reserve(V{77,remote,9,{5}});
    check("bounded exhausted registry refuses new admission without revoking host",
          r4&&reg.close(*r4,{5})&&!reg.reserve(V{77,remote,10,{6}})&&reg.observe(*h,ho)==hp);
}


// Portable end-to-end owner chain: observed handles -> monotonic native
// incarnation -> one PeerBinding -> actual native membership + field/NP gates.
// Simulated observations do not constitute authenticated UE runtime evidence.
static void nativeRegistryLifecycle(){
    using O=TestNativeObject;
    using V=c::VerifiedConnection<O>;
    using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;
    check("registry lifecycle fixture with canonical field",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();
    const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hostPrincipal{1,1},remotePrincipal{1,2};
    c::NativePeerRegistry<O> reg(epoch,8);
    const N ho{{1},{10},{11},{12}},ro{{2},{20},{21},{22}};
    auto h=reg.reserve(V{epoch,hostPrincipal,1,ho.connection}),r=reg.reserve(V{epoch,remotePrincipal,2,ro.connection});
    auto hp=reg.attach(*h,ho),rp=reg.attach(*r,ro);
    check("initial native registry exact host and remote observations",hp&&rp);
    c::PeerBinding binding(m,*f.runtime,*f.clock,gate,live(f,roster),*hp,*rp);
    const auto t=steady_clock::now();
    auto logout=reg.connectionForController({20,false});
    check("destroyed exact controller identifies only original connection",logout==r&&binding.depart(*logout)&&reg.closePossession(*logout,{20,false})&&
          !reg.observe(*r,ro)&&!binding.gameplayIdentity(*rp));
    check("common clock retires old physics/ledger before successor admission",f.step(1)&&m.finish(*f.clock,*f.runtime)&&
          gate.retire({old.player,old.generation,old.capsule},singleton(f,m)));
    const N next{{3},{30},{31},{32}};
    auto r2=reg.reserve(V{epoch,remotePrincipal,3,next.connection});
    auto generation=r2?binding.reserve(*r2,t):std::nullopt;
    check("new trusted connection reserves logical generation but no physical identity",generation&&*generation==old.generation+1&&
          !reg.observe(*r2,next)&&m.phase()==Phase::HostOnly);
    auto rp2=reg.attach(*r2,next);
    const auto expected=JA::expect(*f.runtime);
    const c::Participant p{old.player,*generation,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    auto observed=reg.observe(*r2,next);
    check("registry token only for exact observed possession; native membership remains dormant",
          rp2&&observed==rp2&&expected&&binding.admit(*observed,singleton(f,m),*expected,shape,f.ev,t+seconds(1))==JR::Admitted&&
          f.clock->admissionPending(p.capsule)&&!binding.gameplayIdentity(*observed)&&f.step(1));
    const c::Roster pair{host,p};
    auto other=next;other.pawn={33};
    check("stale RPC cannot obtain native identity or current offer",
          !reg.observe(*r2,ro)&&!reg.observe(*r2,other)&&!reg.connectionForController({20,false})&&
          !binding.offer(*rp,live(f,pair),1,t+seconds(2)));
    observed=reg.observe(*r2,next);
    check("exact new possession offers canonical receipt but cannot submit dormant movement",
          observed&&binding.offer(*observed,live(f,pair),1,t+seconds(2))&&
          !binding.gameplayIdentity(*observed)&&f.clock->admissionPending(p.capsule));
    const auto tx=expected->bound->id.content.nextTx;
    check("install ACK from old identity denied, exact current one activates sole membership",
          !binding.install(*rp,live(f,pair),1,tx,t+seconds(3))&&
          binding.install(*observed,live(f,pair),1,tx,t+seconds(3))&&f.clock->topologyStable());
    const auto id=binding.gameplayIdentity(*observed);
    check("logical slot preserved but physical generation and key renewed",
          id&&id->player==old.player&&id->generation==*generation&&id->capsule==p.capsule&&
          !binding.gameplayIdentity(*rp)&&!reg.closePossession(*r2,{20,false})&&reg.observe(*r2,next)==rp2);
    logout=reg.connectionForController({30,false});
    check("successor logout retires current key only, preserves canonical field and host",
          logout==r2&&binding.depart(*logout)&&reg.closePossession(*logout,{30,false})&&f.step(1)&&
          m.finish(*f.clock,*f.runtime)&&gate.retire({p.player,p.generation,p.capsule},singleton(f,m))&&
          f.runtime->bundle()->bound==expected->bound&&reg.observe(*h,ho)==hp);
}


// Native owner wrapper automatically resolves both registry and binding.
// No provider implementation or UE network is simulated by these inputs.
static void nativeJoinOwner(){
    using O=TestNativeObject;
    using V=c::VerifiedConnection<O>;
    using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;
    check("owner adapter canonical fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();
    const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,gate,live(f,roster),V{epoch,hp,1,h.connection},h,
                               V{epoch,rp,2,r.connection},r,16);
    const auto t=steady_clock::now();
    auto oldId=owner.connectionForController(r.controller);
    auto staleHost=h;staleHost.pawn={13};
    check("fresh remote identity cannot substitute changed host possession",
          oldId&&!owner.gameplayIdentity(*oldId,r,staleHost)&&!owner.disconnectHostController(r.controller)&&
          owner.pollHost(h)&&m.phase()==Phase::Pair);
    check("initial exact remote binding and unrelated host controller refusal",
          oldId&&owner.gameplayIdentity(*oldId,r,h)&&!owner.connectionForController(h.controller)&&!owner.disconnectController(h.controller));
    check("duplicate verified remote proof denied while pair active",
          !owner.reserve(V{epoch,rp,3,{3}},h,t));
    check("destroyed exact controller revokes both identity layers, then one native retirement",
          owner.disconnectController({20,false})&&!owner.gameplayIdentity(*oldId,r,h)&&!owner.connectionForController({20,false})&&
          owner.finishDeparture(h,{})==c::DepartureStatus::Waiting&&m.phase()==Phase::Departing&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&
          owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::Inactive);
    check("denied proof cannot become valid after original remote departure",
          !owner.reserve(V{epoch,rp,3,{3}},h,t)&&!owner.reserve(V{epoch,{1,3},4,{4}},h,t)&&
          !owner.reserve(V{epoch,rp,4,{4}},h,t));
    check("successor reservation refuses stale host before native row creation",
          !owner.reserve(V{epoch,rp,5,{5}},staleHost,t)&&m.phase()==Phase::HostOnly);
    auto res=owner.reserve(V{epoch,rp,5,{5}},h,t);
    check("wrong principal row automatically released; fresh exact reservation",res&&res->generation==old.generation+1);
    check("unrelated connection cannot cancel pending native reservation",
          !owner.disconnectConnection(res->connection,{6})&&!owner.disconnectConnection(*oldId,{2,false}));
    check("pre-possession timeout releases native row and burns generation",
          owner.expire(h,t+seconds(30))==c::PeerExpiry::ReservationExpired&&m.phase()==Phase::HostOnly&&
          !owner.reserve(V{epoch,rp,6,{5}},h,t+seconds(31)));
    res=owner.reserve(V{epoch,rp,7,{7}},h,t+seconds(31));
    check("successor reservation after timeout",res&&res->generation==old.generation+2);
    const N a{{7},{70},{71},{72}};
    auto expected=JA::expect(*f.runtime);
    PawnAdmission shape{k(f.w.highWater()+1),{400,126},{},30,80,80};
    auto wrong=a;wrong.connection={8};
    check("mismatched observation cannot consume exact reservation or mutate physics",
          expected&&owner.admit(res->connection,wrong,h,singleton(f,m),*expected,shape,f.ev,t+seconds(32))==JR::Rejected&&
          m.phase()==Phase::HostOnly&&!f.w.valid(shape.key));
    auto badShape=shape;badShape.position={0,126};
    check("actual native overlap refusal cleans both layers",
          owner.admit(res->connection,a,h,singleton(f,m),*expected,badShape,f.ev,t+seconds(33))==JR::NativeRejected&&
          !owner.connectionForController(a.controller)&&!f.w.valid(shape.key)&&m.phase()==Phase::HostOnly);
    res=owner.reserve(V{epoch,rp,8,{8}},h,t+seconds(34));
    check("new generation after native refusal",res&&res->generation==old.generation+3);
    const N next{{8},{80},{81},{82}};
    check("old rejected actor handles stay tombstoned",
          owner.admit(res->connection,N{{8},{70},{71},{72}},h,singleton(f,m),*expected,shape,f.ev,t+seconds(35))==JR::Rejected);
    expected=JA::expect(*f.runtime);
    auto oversized=shape;oversized.key.id=c::ProjectionCapsuleMax+1;
    check("unrepresentable capsule never attaches or mutates native world",
          !owner.bindingProjection(res->connection,next,h,t+seconds(36))&&
          owner.admit(res->connection,next,h,singleton(f,m),*expected,oversized,f.ev,t+seconds(36))==JR::Rejected&&
          m.phase()==Phase::HostOnly&&!owner.connectionForController(next.controller));
    auto impossible=*expected;impossible.revision=c::ProjectionIdMax;
    check("unrepresentable successor revision refuses before actor attachment",
          owner.admit(res->connection,next,h,singleton(f,m),impossible,shape,f.ev,t+seconds(36))==JR::Rejected&&
          !owner.connectionForController(next.controller)&&!f.w.valid(shape.key));
    check("new exact actual attachment creates dormant native member",
          expected&&owner.admit(res->connection,next,h,singleton(f,m),*expected,shape,f.ev,t+seconds(36))==JR::Admitted&&
          f.step(1)&&f.clock->admissionPending(shape.key)&&!owner.gameplayIdentity(res->connection,next,h));
    const c::Participant p{old.player,res->generation,shape.key,shape.radius,shape.halfHeight,shape.mass};
    const c::Roster pair{host,p};
    auto stale=next;stale.playerState={71};
    auto dormantProjection=owner.bindingProjection(res->connection,next,h,t+seconds(37));
    check("owner projects exact logical successor only while observed dormant",
          dormantProjection&&dormantProjection->remoteStage==c::ActorAdmissionStage::Dormant&&
          dormantProjection->remote.player==int32_t(old.player)&&dormantProjection->remote.generation==int32_t(res->generation)&&
          dormantProjection->remote.capsule==int64_t(shape.key.id)&&!owner.bindingProjection(res->connection,stale,h,t+seconds(37))&&
          !owner.bindingProjection(res->connection,next,staleHost,t+seconds(37)));
    c::ClientAdmissionWitness<O> witness{
        {dormantProjection->domainEpoch,dormantProjection->host,c::ActorAdmissionStage::Active,h.playerState,h.pawn,false},
        {dormantProjection->domainEpoch,dormantProjection->remote,c::ActorAdmissionStage::Dormant,next.playerState,next.pawn,true}};
    check("independent exact actor binding matches owner dormant descriptor",witness.matches(*dormantProjection));
    check("stale host cannot allow offer or install despite exact successor",
          !owner.offer(res->connection,next,staleHost,live(f,pair),1,t+seconds(37))&&
          !owner.install(res->connection,next,staleHost,live(f,pair),1,1,t+seconds(37))&&f.clock->admissionPending(shape.key));
    check("fresh observation mandatory for all transfer operations",
          !owner.offer(res->connection,stale,h,live(f,pair),1,t+seconds(37))&&
          !owner.offer(res->connection,next,h,live(f,pair),2,t+seconds(37))&&
          owner.offer(res->connection,next,h,live(f,pair),1,t+seconds(37))&&
          !owner.install(res->connection,next,h,live(f,pair),1,1,t+seconds(37)));
    std::vector<c::PartHeader> sent;
    auto collect=[&](const c::PartHeader& header,std::span<const uint8_t> part,std::span<const uint8_t> cutover){
        if(!c::partValid(header,part.size())||(header.index==0)==cutover.empty())return false;
        sent.push_back(header);return true;
    };
    check("failed synchronous emission consumes no credit",
          owner.sendNext(res->connection,next,h,[](const auto&,auto,auto){return false;},t+seconds(37))==c::JoinPartSend::Rejected);
    bool credit=true;
    for(uint16_t i=0;i<c::FieldWindow;++i)
        credit&=owner.sendNext(res->connection,next,h,collect,t+seconds(37))==c::JoinPartSend::Sent;
    check("exact four-part credit and no ACK for unsent or stale identity",
          credit&&sent.size()==c::FieldWindow&&sent.front().index==0&&sent.back().index==c::FieldWindow-1&&
          owner.sendNext(res->connection,next,h,collect,t+seconds(37))==c::JoinPartSend::Waiting&&
          owner.ackPart(res->connection,next,h,1,c::FieldWindow,t+seconds(37))==c::AckProgress::Invalid&&
          owner.ackPart(res->connection,stale,h,1,0,t+seconds(37))==c::AckProgress::Invalid&&
          owner.ackPart(res->connection,next,h,1,0,t+seconds(37))==c::AckProgress::Progress);
    check("explicit retry replaces old transfer and rejects old serial ACK",
          !owner.retry(res->connection,stale,h,live(f,pair),1,2,t+seconds(38))&&
          owner.retry(res->connection,next,h,live(f,pair),1,2,t+seconds(38))&&
          owner.ackPart(res->connection,next,h,1,1,t+seconds(38))==c::AckProgress::Invalid);
    const c::TransferId channel{expected->bound->id.content.request.world,expected->bound->id.content.request.fieldEpoch,
        epoch,p.player,p.generation,2,expected->bound->id.content.nextTx};
    c::FieldAssembler assembler(channel);c::CutoverReceipt cutover(channel);
    std::optional<c::PartHeader> received;
    auto receive=[&](const c::PartHeader& header,std::span<const uint8_t> part,std::span<const uint8_t> receipt){
        if(header.id!=channel||!cutover.part(header,receipt,pair))return false;
        const auto status=assembler.accept(header,part,t+seconds(38));
        if(status!=c::PartStatus::Pending&&status!=c::PartStatus::Complete)return false;
        received=header;return true;
    };
    bool assembled=false;
    for(size_t i=0;i<c::PartsMax;++i){
        received.reset();
        if(owner.sendNext(res->connection,next,h,receive,t+seconds(38))!=c::JoinPartSend::Sent||!received)break;
        const auto ack=owner.ackPart(res->connection,next,h,2,received->index,t+seconds(38));
        if(ack==c::AckProgress::Complete){assembled=true;break;}
        if(ack!=c::AckProgress::Progress)break;
    }
    auto actualBytes=assembler.take();
    auto canonicalBytes=FA::J3FieldCodec::encode(expected->bound,FA::j3wire::Kind::Snapshot);
    auto unpacked=actualBytes?c::unpackRepairField(std::move(*actualBytes),false):std::nullopt;
    auto receipt=wire::decode(cutover.forTransfer(channel));
    check("exact retry assembles existing canonical snapshot and dormant receipt",
          assembled&&unpacked&&canonicalBytes&&*unpacked==*canonicalBytes&&receipt&&
          c::matchesRoster(receipt->seed,pair,p.player)&&receipt->geometry.transaction==channel.transaction&&
          channel.fieldEpoch!=channel.domainEpoch&&receipt->geometry.fieldEpoch==channel.fieldEpoch&&receipt->seed.epoch==channel.domainEpoch&&
          !owner.gameplayIdentity(res->connection,next,h));
    auto localRegistry=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    FA::j3wire::Identity localIdentity{expected->bound->finalRoot->config(),localRegistry,channel.fieldEpoch,channel.domainEpoch,{{0,0},1,2}};
    auto decoded=FA::J3FieldCodec::decode(*unpacked,localIdentity,{},true);
    auto receiptBytes=wire::encode(*receipt);
    const c::RejoinWorld actualWorld{int32_t(channel.world),int32_t(channel.fieldEpoch),int32_t(channel.domainEpoch)};
    auto versioned=c::projectRejoin(c::SessionRejoinProfile,expected->bound,*dormantProjection);
    auto admissionGate=c::RejoinAdmissionGate<O>::accept(c::SessionRejoinProfile,c::SessionRejoinProfile,*versioned,actualWorld,witness);
    check("versioned independent world and actor preflight before dormant client creation",bool(admissionGate));
    c::ClientJoinReplica<O> joining(*admissionGate,actualWorld,witness,std::make_unique<R>(std::make_unique<Mock>()),true);
    c::DormantJoinReceiver<O>::PreparedSnapshot initial{channel,decoded.value,*receiptBytes};
    auto wrongTransfer=initial;wrongTransfer.id.pawnGeneration--;
    check("dormant raw stage cannot bypass exact prepared snapshot or acknowledge before display",
          decoded.value&&receiptBytes&&!joining.installationReceipt(actualWorld,witness,pair)&&
          joining.stage(decoded.value,*receiptBytes,actualWorld,witness,pair)==j::Code::Stale&&
          joining.stageDormant(wrongTransfer,actualWorld,witness,pair)==j::Code::Invalid&&
          joining.stageDormant(initial,actualWorld,witness,pair)==j::Code::Pending&&
          !joining.installationReceipt(actualWorld,witness,pair));
    check("independent dormant client stages and displays exact canonical snapshot",
          joining.pump(actualWorld,witness,pair)==j::Code::Pending&&!joining.installationReceipt(actualWorld,witness,pair)&&
          joining.pump(actualWorld,witness,pair)==j::Code::Ok&&
          joining.presentationReady(actualWorld,witness,pair)&&joining.bound()->id==expected->bound->id);
    auto installed=joining.installationReceipt(actualWorld,witness,pair);
    check("exact presented transfer produces only its own installation receipt",installed&&*installed==channel&&
          joining.stageDormant(initial,actualWorld,witness,pair)==j::Code::Busy);
    check("new authentic NP frame may arrive while server member still dormant",f.step(2));
    auto dormantFrame=f.runtime->capture(live(f,pair),p.player);
    auto dormantBytes=dormantFrame?wire::encode(*dormantFrame):std::nullopt;
    check("display and genuine dormant NP receipt cannot open gameplay",
          dormantBytes&&!joining.alignAuthority(*dormantBytes,actualWorld,witness,pair)&&!joining.interactive(actualWorld,witness,pair)&&
          !joining.gameplay(actualWorld,witness,pair)&&!joining.advance({p.capsule,100,0,true},actualWorld,witness,pair));
    check("stale receipt denied; exact owner ACK activates existing physics only",
          !owner.install(res->connection,stale,h,live(f,pair),2,1,t+seconds(39))&&
          !owner.install(res->connection,next,h,live(f,pair),1,1,t+seconds(39))&&
          owner.install(res->connection,next,h,live(f,pair),installed->serial,installed->transaction,t+seconds(40)));
    auto activeProjection=owner.bindingProjection(res->connection,next,h,t+seconds(40));
    auto activeWitness=witness;activeWitness.remote.stage=c::ActorAdmissionStage::Active;
    activeWitness.remoteActivationFrame=activeProjection?activeProjection->activationFrame:0;
    check("owner activation projection cannot be inferred from dormant replica observation",
          activeProjection&&activeProjection->remoteStage==c::ActorAdmissionStage::Active&&
          !witness.matches(*activeProjection)&&activeWitness.matches(*activeProjection)&&
          witness.acceptsActivation(*dormantProjection,*activeProjection,activeWitness));
    auto activation=c::projectRejoin(c::SessionRejoinProfile,expected->bound,*activeProjection);
    check("exact versioned active projection",bool(activation));
    auto staleFloor=activeWitness;staleFloor.remoteActivationFrame--;
    check("activation frame is actual finalization boundary and independently witnessed",
          activeProjection->activationFrame==f.clock->tick()&&activeProjection->activationFrame==dormantFrame->seed.frame&&
          !joining.activate(*activation,actualWorld,staleFloor,pair)&&joining.activate(*activation,actualWorld,activeWitness,pair));
    check("active roster alone and pre-activation NP frame cannot open gameplay",
          !joining.interactive(actualWorld,activeWitness,pair)&&!joining.alignAuthority(*dormantBytes,actualWorld,activeWitness,pair)&&
          !joining.advance({p.capsule,100,0,true},actualWorld,activeWitness,pair)&&!joining.activate(*activation,actualWorld,activeWitness,pair));
    check("real common frame strictly after finalization",f.step(1));
    auto freshFrame=f.runtime->capture(live(f,pair),p.player);
    auto freshBytes=freshFrame?wire::encode(*freshFrame):std::nullopt;
    check("only strictly later actual NP authority opens existing client domain",
          freshBytes&&joining.alignAuthority(*freshBytes,actualWorld,activeWitness,pair)&&joining.interactive(actualWorld,activeWitness,pair)&&
          joining.gameplay(actualWorld,activeWitness,pair)->frame==freshFrame->seed.frame&&
          !joining.restore(dormantFrame->seed.frame,dormantFrame->geometry,actualWorld,activeWitness,pair)&&
          !joining.confirmExact(*dormantBytes,actualWorld,activeWitness,pair)&&!joining.alignExact(*dormantBytes,actualWorld,activeWitness,pair)&&
          joining.advance({p.capsule,0,0,false},actualWorld,activeWitness,pair));
    activeWitness.remote.pawn={83};
    check("changed actual actor cannot inherit existing pinned replica despite matching binding tuple",
          activeWitness.matches(*activeProjection)&&!witness.acceptsActivation(*dormantProjection,*activeProjection,activeWitness)&&
          !joining.interactive(actualWorld,activeWitness,pair)&&!joining.advance({p.capsule,0,0,false},actualWorld,activeWitness,pair));
    activeWitness.remote.pawn=next.pawn;
    check("observed actor replacement is terminal even if old exact actor reappears",
          !joining.interactive(actualWorld,activeWitness,pair)&&!joining.alignAuthority(*freshBytes,actualWorld,activeWitness,pair)&&
          !joining.advance({p.capsule,0,0,false},actualWorld,activeWitness,pair));
    joining.closeMembership();
    const auto id=owner.gameplayIdentity(res->connection,next,h);
    check("logical identity stable, exact successor native key and generation active",
          id&&id->player==old.player&&id->generation==res->generation&&id->capsule==shape.key&&
          !owner.gameplayIdentity(*oldId,r,h)&&!owner.disconnectController({20,false}));
    check("active successor disconnect preserves sole host and field",
          owner.disconnectController({80,false})&&!owner.gameplayIdentity(res->connection,next,h)&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&
          f.runtime->bundle()->bound==expected->bound);
    res=owner.reserve(V{epoch,rp,9,{9}},h,t+seconds(41));
    check("pending native attempt can expire after admission",res&&res->generation==old.generation+4);
    expected=JA::expect(*f.runtime);shape.key=k(f.w.highWater()+1);
    const N late{{9},{90},{91},{92}};
    check("native dormancy before original absolute deadline",
          expected&&owner.admit(res->connection,late,h,singleton(f,m),*expected,shape,f.ev,t+seconds(70))==JR::Admitted&&f.step(1));
    const c::Participant lateMember{old.player,res->generation,shape.key,shape.radius,shape.halfHeight,shape.mass};
    const c::Roster latePair{host,lateMember};
    std::optional<c::PartHeader> lateHeader;
    auto recordLate=[&](const c::PartHeader& header,std::span<const uint8_t>,std::span<const uint8_t> receipt){
        lateHeader=header;return header.index==0&&!receipt.empty();
    };
    check("partial actual transfer cannot extend absolute admission deadline",
          owner.offer(res->connection,late,h,live(f,latePair),1,t+seconds(70))&&
          owner.sendNext(res->connection,late,h,recordLate,t+seconds(70))==c::JoinPartSend::Sent&&lateHeader&&
          owner.expire(h,t+seconds(70))==c::PeerExpiry::Waiting&&
          owner.ackPart(res->connection,late,h,1,0,t+seconds(71))==c::AckProgress::Invalid&&
          !owner.retry(res->connection,late,h,live(f,latePair),1,2,t+seconds(71)));
    check("timeout retires dormant key and closes exact native row",
          owner.expire(h,t+seconds(71))==c::PeerExpiry::Retiring&&!owner.connectionForController(late.controller)&&
          !owner.gameplayIdentity(res->connection,late,h)&&owner.finishDeparture(h,{})==c::DepartureStatus::Waiting&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&!f.w.valid(shape.key));
    check("timeout tombstone and stale proof cannot reopen original connection",
          !owner.reserve(V{epoch,rp,10,{9}},h,t+seconds(72))&&!owner.disconnectController({90,false}));
    check("new connection cannot alias the existing host PlayerState",
          !owner.reserve(V{epoch,rp,11,{11}},h,t+seconds(73)));
    auto fresh=owner.reserve(V{epoch,rp,12,{110}},h,t+seconds(73));
    check("cancelled dormant retirement releases original ledger for next generation",
          fresh&&fresh->generation==old.generation+5);
    expected=JA::expect(*f.runtime);shape.key=k(f.w.highWater()+1);
    const N after{{110},{111},{112},{113}};
    check("successor of timed-out transfer admits a different exact key",
          expected&&owner.admit(fresh->connection,after,h,singleton(f,m),*expected,shape,f.ev,t+seconds(74))==JR::Admitted&&f.step(1));
    const c::Participant newest{old.player,fresh->generation,shape.key,shape.radius,shape.halfHeight,shape.mass};
    const c::Roster newestPair{host,newest};
    std::optional<c::PartHeader> newestHeader;
    auto recordNew=[&](const c::PartHeader& header,std::span<const uint8_t>,std::span<const uint8_t> receipt){
        newestHeader=header;return header.index==0&&!receipt.empty();
    };
    check("new native generation can start fresh serial one after previous transfer expiry",
          owner.offer(fresh->connection,after,h,live(f,newestPair),1,t+seconds(75))&&
          owner.sendNext(fresh->connection,after,h,recordNew,t+seconds(75))==c::JoinPartSend::Sent&&newestHeader&&
          lateHeader->id.serial==newestHeader->id.serial&&lateHeader->id.transaction==newestHeader->id.transaction&&
          lateHeader->id.pawnGeneration<newestHeader->id.pawnGeneration);
    check("delayed old connection ACK cannot consume current generation credit",
          owner.ackPart(res->connection,late,h,1,0,t+seconds(75))==c::AckProgress::Invalid&&
          !owner.install(res->connection,late,h,live(f,newestPair),1,1,t+seconds(75))&&
          owner.ackPart(fresh->connection,after,h,1,0,t+seconds(75))==c::AckProgress::Progress&&
          !owner.install(fresh->connection,after,h,live(f,newestPair),1,1,t+seconds(75)));
    check("actual cancellation after partial successor transfer retires only that body",
          owner.disconnectConnection(fresh->connection,{110})&&f.step(1)&&
          owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&!f.w.valid(shape.key)&&f.w.bindingValid(host.capsule));
    check("exact dead host callback closes sole owner and permanently denies new admissions",
          owner.disconnectHostController({10,false})&&m.phase()==Phase::Closed&&!f.runtime->healthy()&&
          !owner.pollHost(h)&&!owner.reserve(V{epoch,rp,13,{120}},h,t+seconds(76))&&
          !owner.disconnectHostController({10,false}));
}

// Actual coordinator/Box2D test of commands already buffered when the
// native remote leaves. No second clock or synthetic movement oracle.
static void nativeInputRetirement(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;check("native input retirement actual canonical fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}},n{{3},{30},{31},{32}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);
    auto oldId=owner.connectionForController(r.controller);
    const auto first=f.clock->nextNative();
    const auto start=f.clock->tick();const auto x=f.w.pose(host.capsule).p.x;
    check("actual previous remote buffers maximum allowed future input",oldId&&
          owner.submitRemoteInput(*oldId,r,h,first+2,{old.capsule,-100,0,true})==SubmitResult::Accepted&&
          owner.submitHostInput(h,first,{host.capsule,100,0,true})==SubmitResult::Accepted);
    check("logout immediately revokes remote input before native retirement",
          owner.disconnectController(r.controller)&&
          owner.submitRemoteInput(*oldId,r,h,first,{old.capsule,-100,0,true})==SubmitResult::Unknown&&
          !owner.gameplayIdentity(*oldId,r,h));
    check("one actual retirement frame keeps host command and discards remote future inbox",
          f.step(1)&&f.clock->tick()==start+1&&!f.w.valid(old.capsule)&&
          f.clock->lastUsed().size()==1&&f.clock->lastUsed()[0].input.pawn==host.capsule&&
          !f.clock->lastUsed()[0].missing&&f.clock->lastUsed()[0].input.targetX==100&&
          owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly);
    auto t=steady_clock::now();
    auto reservation=owner.reserve(V{epoch,rp,3,n.connection},h,t);
    check("new incarnation reserves only after retirement",bool(reservation));
    auto expected=JA::expect(*f.runtime);
    const c::Participant p{old.player,reservation->generation,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    check("fresh dormant body uses same world and native clock",expected&&
          owner.admit(reservation->connection,n,h,singleton(f,m),*expected,shape,f.ev,t+seconds(1))==JR::Admitted);
    auto neutralSuccessor=[&](){
        const auto& used=f.clock->lastUsed();
        auto fresh=std::find_if(used.begin(),used.end(),[&](const auto& v){return v.input.pawn==p.capsule;});
        return fresh!=used.end()&&fresh->missing&&fresh->input.targetX==0&&fresh->input.jump==0&&
               std::none_of(used.begin(),used.end(),[&](const auto& v){return v.input.pawn==old.capsule;});
    };
    check("host motion continues in dormant phase while successor cannot submit",
          owner.submitHostInput(h,f.clock->nextNative(),{host.capsule,100,0,true})==SubmitResult::Accepted&&
          owner.submitRemoteInput(reservation->connection,n,h,f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Unknown&&
          f.step(1)&&neutralSuccessor());
    check("old future command frame cannot drive fresh dormant generation",
          f.clock->nextNative()==first+2&&
          owner.submitHostInput(h,first+2,{host.capsule,100,0,true})==SubmitResult::Accepted&&
          owner.submitRemoteInput(*oldId,r,h,first+2,{p.capsule,-100,0,true})==SubmitResult::Unknown&&
          f.step(1)&&neutralSuccessor()&&f.clock->tick()==start+3&&f.w.pose(host.capsule).p.x>x);
    check("cancelled dormant incarnation cannot stop surviving host or revive buffered command",
          owner.disconnectConnection(reservation->connection,n.connection)&&
          owner.submitHostInput(h,f.clock->nextNative(),{host.capsule,100,0,true})==SubmitResult::Accepted&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&
          !f.w.valid(p.capsule)&&f.clock->lastUsed().size()==1&&
          !f.clock->lastUsed()[0].missing&&f.clock->lastUsed()[0].input.pawn==host.capsule&&
          f.runtime->healthy()&&f.clock->tick()==start+4);
}
static void nativeInputFrameEnvelope(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    Fixture f;
    const auto limit=int64_t(c::ProjectionIdMax);
    check("actual canonical fixture near signed native frame ceiling",f.init(limit-64)&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto host=m.host(),remote=m.remote();const auto epoch=host.capsule.epoch;
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,{1,1},1,h.connection},h,V{epoch,{1,2},2,r.connection},r,8);
    auto id=owner.connectionForController(r.controller);
    check("exact native owner reaches final representable boundary without wrap",
          id&&f.clock->nextNative()==limit-3&&owner.pollHost(h)&&f.step(2)&&f.clock->nextNative()==limit-1);
    check("future command beyond signed NP envelope is denied on both exact roles",
          owner.submitHostInput(h,limit+1,{host.capsule,100,0,true})==SubmitResult::Future&&
          owner.submitRemoteInput(*id,r,h,limit+1,{remote.capsule,100,0,true})==SubmitResult::Future&&
          owner.submitHostInput(h,limit-1,{host.capsule,0,0,false})==SubmitResult::Accepted&&f.step(1));
    const auto tick=f.clock->tick(),high=f.w.highWater();const auto ev=f.ev;
    check("exhausted frame envelope closes epoch at trusted poll before another step",
          f.clock->nextNative()==limit&&!owner.gameplayIdentity(*id,r,h)&&
          !owner.pollHost(h)&&m.phase()==Phase::Closed&&!f.runtime->healthy()&&
          !f.step(1)&&f.clock->tick()==tick&&f.w.highWater()==high&&f.ev==ev);
}
static void nativeOwnerLifetime(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;check("native owner lifetime actual canonical fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}},n{{3},{30},{31},{32}};
    using Owner=c::NativeJoinOwner<O>;
    auto make=[&](){return std::make_unique<Owner>(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);};
    const auto frame=f.clock->nextNative();
    check("ordinary preclaim coordinator accepts existing command",f.clock->submit(frame,{host.capsule,0,0,false})==SubmitResult::Accepted);
    bool refused=false;
    try{auto bad=make();}catch(const std::invalid_argument&){refused=true;}
    check("native owner cannot adopt unresolved input from prior policy",refused&&f.runtime->healthy()&&m.phase()==Phase::Pair&&
          f.clock->submit(frame,{host.capsule,0,0,false})==SubmitResult::Duplicate&&f.step(1));
    auto owner=make();
    auto oldId=owner->connectionForController(r.controller);
    const auto t=steady_clock::now();
    check("successful sole owner after completed boundary",oldId&&owner->gameplayIdentity(*oldId,r,h)&&
          owner->disconnectController(r.controller)&&f.step(1)&&owner->finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly);
    auto reservation=owner->reserve(V{epoch,rp,3,n.connection},h,t);
    check("valid next reservation before teardown",bool(reservation));
    auto expected=JA::expect(*f.runtime);
    const c::Participant p{old.player,reservation->generation,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    check("native owner lifetime includes actual dormant physics body",expected&&
          owner->admit(reservation->connection,n,h,singleton(f,m),*expected,shape,f.ev,t+seconds(1))==JR::Admitted&&f.step(1));
    const c::Roster pair{host,p};
    check("teardown while transfer and host future input are pending",
          owner->offer(reservation->connection,n,h,live(f,pair),1,t+seconds(2))&&
          owner->sendNext(reservation->connection,n,h,[](const auto&,auto,auto){return true;},t+seconds(2))==c::JoinPartSend::Sent&&
          owner->submitHostInput(h,f.clock->nextNative(),{host.capsule,0,0,false})==SubmitResult::Accepted);
    const auto tick=f.clock->tick(),high=f.w.highWater();const auto events=f.ev;
    owner.reset();
    check("abandoned sole owner stops the epoch without another step or partial retirement",
          m.phase()==Phase::Closed&&!f.runtime->healthy()&&!f.clock->healthy()&&
          !f.step(1)&&f.clock->tick()==tick&&f.w.highWater()==high&&f.ev==events&&
          f.clock->submit(f.clock->nextNative(),{host.capsule,0,0,false})!=SubmitResult::Accepted);
    refused=false;
    try{auto replacement=make();}catch(const std::invalid_argument&){refused=true;}
    check("closed epoch cannot be re-claimed by a replacement wrapper",refused&&!f.runtime->healthy()&&f.clock->tick()==tick);
}
static void nativeHostLoss(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    Fixture f;check("host loss fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority gate(*f.runtime,roster,2,1,20);
    const auto epoch=m.host().capsule.epoch;
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,gate,live(f,roster),V{epoch,{1,1},1,h.connection},h,
                               V{epoch,{1,2},2,r.connection},r,4);
    auto id=owner.connectionForController(r.controller);
    auto dead=h;dead.connection.alive=false;
    check("trusted host polling terminates pair on lost native channel",
          id&&owner.gameplayIdentity(*id,r,h)&&!owner.pollHost(dead)&&m.phase()==Phase::Closed&&
          !f.runtime->healthy()&&!owner.gameplayIdentity(*id,r,h)&&!owner.connectionForController(r.controller)&&
          !owner.disconnectConnection(*id,r.connection)&&!owner.pollHost(h));
}


static void nativeRemotePoll(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using RP=c::RemotePoll;using namespace std::chrono;
    Fixture f;check("native remote loss actual fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);
    auto id=owner.connectionForController(r.controller);
    const auto bound=f.runtime->bundle()->bound;
    auto wrong=r;wrong.pawn={23};
    check("RPC mismatch does not retire current owner; trusted exact poll verifies actual pair",
          id&&!owner.gameplayIdentity(*id,wrong,h)&&owner.pollRemote(*id,r.connection,r,h)==RP::Bound&&m.phase()==Phase::Pair);
    check("foreign trusted poll cannot revoke current member",
          owner.pollRemote(*id,h.connection,{},h)==RP::Rejected&&owner.gameplayIdentity(*id,r,h));
    check("trusted lost possession before logout revokes remote only",
          owner.pollRemote(*id,r.connection,{},h)==RP::Retiring&&m.phase()==Phase::Departing&&
          !owner.gameplayIdentity(*id,r,h)&&!owner.disconnectController({20,false})&&f.w.valid(old.capsule)&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&
          f.w.bindingValid(host.capsule)&&!f.w.valid(old.capsule)&&f.runtime->bundle()->bound==bound);
    auto t=steady_clock::now();
    auto reserved=owner.reserve(V{epoch,rp,3,{3}},h,t);
    check("live reserved channel may await possession without mutation",
          reserved&&owner.pollRemote(reserved->connection,{3},{},h)==RP::Reserved&&
          m.phase()==Phase::HostOnly&&owner.pollRemote(*id,{2,false},{},h)==RP::Rejected);
    check("dead reserved native channel cancels before creating a body",
          owner.pollRemote(reserved->connection,{3,false},{},h)==RP::Cancelled&&
          m.phase()==Phase::HostOnly&&f.w.bindingValid(host.capsule)&&!owner.reserve(V{epoch,rp,4,{3}},h,t));
    auto next=owner.reserve(V{epoch,rp,5,{4}},h,t);
    auto expected=JA::expect(*f.runtime);
    const N n{{4},{40},{41},{42}};
    const c::Participant p{old.player,next?next->generation:0,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    check("fresh generation attaches after lost reservation",
          next&&next->generation==old.generation+2&&expected&&
          owner.admit(next->connection,n,h,singleton(f,m),*expected,shape,f.ev,t+seconds(1))==JR::Admitted&&
          f.step(1)&&owner.pollRemote(next->connection,n.connection,n,h)==RP::Bound);
    const c::Roster pair{host,p};
    check("stale poll cannot retire a different dormant generation",
          owner.pollRemote(reserved->connection,{3,false},{},h)==RP::Rejected&&
          owner.offer(next->connection,n,h,live(f,pair),1,t+seconds(2)));
    auto changed=n;changed.playerState={43};
    const auto& field=bound->id.content;
    const c::RemovalIntent intent{field.request.world,field.request.fieldEpoch,field.request.domainEpoch,field.nextTx,f.clock->tick(),1};
    check("trusted changed possession revokes dormant transfer before native retirement",
          owner.pollRemote(next->connection,n.connection,changed,h)==RP::Retiring&&
          owner.ackPart(next->connection,n,h,1,0,t+seconds(2))==c::AckProgress::Invalid&&
          !owner.install(next->connection,n,h,live(f,pair),1,1,t+seconds(2))&&
          owner.submitHostRemoval(h,intent,live(f,pair)).status==c::RemovalStatus::Busy&&f.step(1));
    check("native body retirement alone cannot unfreeze host ledger before finalization",
          !f.w.valid(p.capsule)&&owner.submitHostRemoval(h,intent,singleton(f,m)).status==c::RemovalStatus::Busy&&
          ledger.submit({host.player,host.generation,host.capsule},intent,singleton(f,m)).status==c::RemovalStatus::Denied&&
          owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&f.runtime->healthy());
    auto last=owner.reserve(V{epoch,rp,6,{5}},h,t+seconds(3));
    check("terminal owner shutdown closes both rows and original runtime",
          last&&owner.pollRemote(last->connection,{5},{},h)==RP::Reserved);
    owner.closeEpoch();owner.closeEpoch();
    check("closed epoch never resurrects old channel or host",
          m.phase()==Phase::Closed&&!f.runtime->healthy()&&!owner.pollHost(h)&&
          owner.pollRemote(last->connection,{5},{},h)==RP::Rejected&&!owner.reserve(V{epoch,rp,7,{6}},h,t+seconds(4)));
}
// Deterministic test seam only. No actual credentials, protected transport
// or cryptographic verification simulated by this helper.
template<class O> static bool delivered(c::SessionReconnectCapability<O>& cap,const c::SessionScope& scope,
        const c::PeerConnection& id,const c::NativeObjects<O>& actual,const c::NativeObjects<O>& host,
        const c::VerifierRef& ref,std::chrono::steady_clock::time_point now){
    return cap.prepareIssue(id,actual,host,ref,now)&&
        cap.confirmIssue(c::TrustedVerifierDelivery<O>{scope,c::SessionRejoinProfile,id,actual.connection,ref},actual,host,now);
}
static void sessionCapabilityLifecycle(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using SC=c::SessionReconnectCapability<O>;using Claim=c::TrustedSessionClaim<O>;
    using namespace std::chrono;
    Fixture f;check("session-only capability actual authority fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto epoch=m.host().capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);
    const c::SessionScope scope{111,222,epoch}; // synthetic nonsecret fixture labels
    SC cap(owner,scope,c::SessionRejoinProfile,seconds(60),3);
    bool duplicate=false;try{SC other(owner,scope,c::SessionRejoinProfile,seconds(60),3);}catch(const std::invalid_argument&){duplicate=true;}
    check("one capability owner per actual runtime epoch",duplicate);
    auto id=owner.connectionForController(r.controller);
    const auto t=steady_clock::now();
    c::VerifierRef first{},second{},third{},unused{};first[0]=1;second[0]=2;third[0]=3;unused[0]=4;
    auto wrong=r;wrong.pawn={23};
    check("issue only to exact active observed owner; empty verifier denied",
          id&&!delivered(cap,scope,*id,wrong,h,first,t)&&!delivered(cap,scope,*id,r,h,{},t)&&delivered(cap,scope,*id,r,h,first,t));
    check("new verifier cannot be used before trusted protected delivery confirmation",
          cap.prepareIssue(*id,r,h,second,t+seconds(1))&&cap.outstanding(t+seconds(1))&&
          !cap.reserve(Claim{scope,second,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(1))&&
          !cap.confirmIssue(c::TrustedVerifierDelivery<O>{scope,c::SessionRejoinProfile,*id,{99},second},r,h,t+seconds(1))&&
          !cap.confirmIssue(c::TrustedVerifierDelivery<O>{scope,c::SessionRejoinProfile,*id,r.connection,first},r,h,t+seconds(1))&&
          !cap.cancelIssue(*id,r.connection,first));
    const c::TrustedVerifierDelivery<O> delivery{scope,c::SessionRejoinProfile,*id,r.connection,second};
    check("fresh confirmed delivery rotates old verifier and prevents ref reuse",
          cap.confirmIssue(delivery,r,h,t+seconds(1))&&!cap.confirmIssue(delivery,r,h,t+seconds(1))&&!delivered(cap,scope,*id,r,h,first,t+seconds(1))&&
          !cap.reserve(Claim{scope,first,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(2)));
    check("session scope, actual new channel and original channel checked",
          !cap.reserve(Claim{{111,333,epoch},second,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(2))&&
          !cap.reserve(Claim{{111,222,epoch+1},second,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(2))&&
          !cap.reserve(Claim{scope,second,{3},3,c::SessionRejoinProfile},{4},h,t+seconds(2))&&
          !cap.reserve(Claim{scope,second,r.connection,3,c::SessionRejoinProfile},r.connection,h,t+seconds(2)));
    check("verified simultaneous claim rejected without consuming current entitlement",
          !cap.reserve(Claim{scope,second,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(2))&&cap.outstanding(t+seconds(2)));
    check("actual owner rotates after bounded expiry, with capacity preserved",
          !cap.outstanding(t+seconds(61))&&!cap.reserve(Claim{scope,second,{4},4,c::SessionRejoinProfile},{4},h,t+seconds(61))&&
          delivered(cap,scope,*id,r,h,third,t+seconds(61))&&!delivered(cap,scope,*id,r,h,unused,t+seconds(62)));
    check("old actual remote retires before successor reservation",owner.disconnectController(r.controller)&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly);
    check("denied verified receipt cannot replay after departure",
          !cap.reserve(Claim{scope,third,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(62))&&cap.outstanding(t+seconds(62)));
    check("selected session capability cannot be bypassed by direct verified-provider reservation",
          !owner.reserve(V{epoch,rp,4,{4}},h,t+seconds(62))&&cap.outstanding(t+seconds(62)));
    const auto high=f.w.highWater(),frame=f.clock->tick();
    check("incompatible negotiated profile rejected before native reservation or proof consumption",
          !cap.reserve(Claim{scope,third,{4},4,{0x33574350u,3}},{4},h,t+seconds(62))&&
          !cap.reserve(Claim{scope,third,{4},4,{}},{4},h,t+seconds(62))&&
          m.phase()==Phase::HostOnly&&f.w.highWater()==high&&f.clock->tick()==frame&&cap.outstanding(t+seconds(62)));
    auto reserved=cap.reserve(Claim{scope,third,{4},4,c::SessionRejoinProfile},{4},h,t+seconds(62));
    check("exact verified session claim consumes entitlement once and allocates only via owner",
          reserved&&reserved->connection.principal==rp&&reserved->generation==roster[1].generation+1&&
          !cap.outstanding(t+seconds(62))&&f.w.highWater()==high&&f.clock->tick()==frame&&m.phase()==Phase::HostOnly&&
          !cap.reserve(Claim{scope,third,{5},5,c::SessionRejoinProfile},{5},h,t+seconds(63)));
    check("cancelled reservation cannot reissue to unadmitted channel",
          owner.disconnectConnection(reserved->connection,{4})&&
          !delivered(cap,scope,reserved->connection,N{{4},{40},{41},{42}},h,unused,t+seconds(63))&&
          !cap.reserve(Claim{scope,third,{6},6,c::SessionRejoinProfile},{6},h,t+seconds(63)));
    cap.closeSession();cap.closeSession();
    check("host/session closure terminal for capability and domain",
          !cap.outstanding(t+seconds(64))&&m.phase()==Phase::Closed&&!f.runtime->healthy()&&
          !cap.reserve(Claim{scope,third,{7},7,c::SessionRejoinProfile},{7},h,t+seconds(64)));
}
static void capabilityDeliveryFailure(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using SC=c::SessionReconnectCapability<O>;using Delivery=c::TrustedVerifierDelivery<O>;using Claim=c::TrustedSessionClaim<O>;
    using namespace std::chrono;
    Fixture f;check("capability protected delivery failure fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto epoch=m.host().capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);
    const c::SessionScope scope{111,224,epoch};
    SC cap(owner,scope,c::SessionRejoinProfile,seconds(60),8);
    auto id=owner.connectionForController(r.controller);const auto t=steady_clock::now();
    c::VerifierRef first{},second{},third{},fourth{},fifth{};first[0]=1;second[0]=2;third[0]=3;fourth[0]=4;fifth[0]=5;
    check("unconfirmed initial issue has no entitlement",id&&cap.prepareIssue(*id,r,h,first,t)&&
          !cap.outstanding(t)&&!cap.prepareIssue(*id,r,h,second,t));
    check("expired initial delivery cannot be confirmed or reused",
          !cap.expireIssue(t+seconds(59))&&cap.expireIssue(t+seconds(60))&&
          !cap.confirmIssue(Delivery{scope,c::SessionRejoinProfile,*id,r.connection,first},r,h,t+seconds(60))&&
          !cap.prepareIssue(*id,r,h,first,t+seconds(60)));
    check("late confirmed delivery does not reset original validity clock",
          cap.prepareIssue(*id,r,h,second,t+seconds(60))&&
          cap.confirmIssue(Delivery{scope,c::SessionRejoinProfile,*id,r.connection,second},r,h,t+seconds(119))&&
          cap.outstanding(t+seconds(119))&&!cap.outstanding(t+seconds(120)));
    check("exact failed rotation discards new record without revoking confirmed prior",
          delivered(cap,scope,*id,r,h,third,t+seconds(120))&&cap.prepareIssue(*id,r,h,fourth,t+seconds(121))&&
          cap.cancelIssue(*id,r.connection,fourth)&&cap.outstanding(t+seconds(122))&&
          !cap.prepareIssue(*id,r,h,fourth,t+seconds(122)));
    check("late pending delivery after native logout cannot activate new verifier",
          cap.prepareIssue(*id,r,h,fifth,t+seconds(123))&&owner.disconnectController(r.controller)&&
          !cap.confirmIssue(Delivery{scope,c::SessionRejoinProfile,*id,r.connection,fifth},r,h,t+seconds(124))&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly);
    check("undelivered record is not a reconnect entitlement",
          !cap.reserve(Claim{scope,fifth,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(124)));
    auto reserved=cap.reserve(Claim{scope,third,{3},3,c::SessionRejoinProfile},{3},h,t+seconds(124));
    check("previous confirmed entitlement consumed once and pending delivery tombstoned",
          reserved&&!cap.outstanding(t+seconds(124))&&!cap.cancelIssue(*id,r.connection,fifth)&&
          !cap.reserve(Claim{scope,third,{4},4,c::SessionRejoinProfile},{4},h,t+seconds(124)));
    cap.revoke();cap.closeSession();
}
static void nativeTransferDeadline(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;check("native transfer deadline actual authority fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}},n{{3},{30},{31},{32}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);
    const auto t=steady_clock::now();
    check("actual original remote retired",owner.disconnectController(r.controller)&&f.step(1)&&
          owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly);
    auto reservation=owner.reserve(V{epoch,rp,3,n.connection},h,t);
    check("dormant native transfer reservation",bool(reservation));
    auto expected=JA::expect(*f.runtime);
    const c::Participant p{old.player,reservation->generation,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    check("actual dormant body and initial offer",expected&&
          owner.admit(reservation->connection,n,h,singleton(f,m),*expected,shape,f.ev,t+seconds(1))==JR::Admitted&&f.step(1));
    const c::Roster pair{host,p};
    auto id=reservation->connection;
    check("initial offer reserves no send credit",owner.offer(id,n,h,live(f,pair),1,t+seconds(2))&&
          owner.ackPart(id,n,h,1,0,t+seconds(2))==c::AckProgress::Invalid);
    const auto& field=expected->bound->id.content;
    const c::TransferId channel{field.request.world,field.request.fieldEpoch,field.request.domainEpoch,p.player,p.generation,1,field.nextTx};
    const c::RejoinWorld world{int32_t(channel.world),int32_t(channel.fieldEpoch),int32_t(channel.domainEpoch)};
    auto projection=owner.bindingProjection(id,n,h,t+seconds(2));
    check("actual dormant owner projection for receive recovery",bool(projection));
    c::ClientAdmissionWitness<O> witness{
        {projection->domainEpoch,projection->host,c::ActorAdmissionStage::Active,h.playerState,h.pawn,false},
        {projection->domainEpoch,projection->remote,c::ActorAdmissionStage::Dormant,n.playerState,n.pawn,true}};
    auto advertised=c::projectRejoin(c::SessionRejoinProfile,expected->bound,*projection);
    auto receiveGate=c::RejoinAdmissionGate<O>::accept(c::SessionRejoinProfile,c::SessionRejoinProfile,*advertised,world,witness);
    check("actual independent dormant receive identity",bool(receiveGate));
    auto localRegistry=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    FA::j3wire::Identity localIdentity{expected->bound->finalRoot->config(),localRegistry,channel.fieldEpoch,channel.domainEpoch,{{0,0},1,2}};
    c::DormantJoinReceiver<O> receiver(*receiveGate,localIdentity,channel);
    check("actual receive requires an explicit exact owner offer",
          receiver.announce(c::SessionRejoinProfile,channel,world,witness,t+seconds(2))&&
          !receiver.retry(world,witness,t+seconds(2)));
    std::optional<c::PartHeader> last,first;
    std::vector<uint8_t> firstBytes,firstReceipt;
    auto receiveTime=t+seconds(3);
    auto collect=[&](const c::PartHeader& header,std::span<const uint8_t> bytes,std::span<const uint8_t> receipt){
        last=header;
        const auto status=receiver.part(c::SessionRejoinProfile,header,bytes,receipt,world,witness,pair,receiveTime);
        if(!first){first=header;firstBytes.assign(bytes.begin(),bytes.end());firstReceipt.assign(receipt.begin(),receipt.end());}
        return status==c::PartStatus::Pending;
    };
    check("failed synchronous delivery does not start assembly deadline",
          owner.sendNext(id,n,h,[](const auto&,auto,auto)->bool{throw std::runtime_error("synthetic emit failure");},t+seconds(2))==c::JoinPartSend::Rejected&&
          owner.sendNext(id,n,h,collect,t+seconds(3))==c::JoinPartSend::Sent&&last&&last->index==0&&
          owner.ackPart(id,n,h,1,0,t+seconds(12))==c::AckProgress::Progress);
    check("exact duplicate first fragment does not publish or advance receive",
          first&&receiver.part(c::SessionRejoinProfile,*first,firstBytes,firstReceipt,world,witness,pair,t+seconds(4))==c::PartStatus::Duplicate&&
          !receiver.takeDecode(world,witness,pair,t+seconds(16))&&!receiver.retry(world,witness,t+seconds(4)));
    receiveTime=t+seconds(12);
    check("first send starts fixed ten-second partial-transfer deadline",
          owner.sendNext(id,n,h,collect,t+seconds(12))==c::JoinPartSend::Sent&&last&&last->index==1&&
          owner.ackPart(id,n,h,1,1,t+seconds(13))==c::AckProgress::Invalid&&
          owner.sendNext(id,n,h,collect,t+seconds(13))==c::JoinPartSend::Rejected&&
          !owner.install(id,n,h,live(f,pair),1,1,t+seconds(13))&&
          f.clock->admissionPending(p.capsule)&&owner.expire(h,t+seconds(13))==c::PeerExpiry::Waiting);
    check("expired serial cannot regain credit even under earlier synthetic clock sample",
          owner.ackPart(id,n,h,1,1,t+seconds(12))==c::AckProgress::Invalid);
    auto nextOffer=channel;nextOffer.serial=2;
    check("receive timeout retires incomplete serial and requires explicit retry",
          receiver.expire(world,witness,t+seconds(13))&&!receiver.takeDecode(world,witness,pair,t+seconds(16))&&
          !receiver.announce(c::SessionRejoinProfile,nextOffer,world,witness,t+seconds(13))&&
          receiver.retry(world,witness,t+seconds(13))&&!receiver.retry(world,witness,t+seconds(13))&&
          receiver.part(c::SessionRejoinProfile,*first,firstBytes,firstReceipt,world,witness,pair,t+seconds(13))==c::PartStatus::Stale);
    receiveTime=t+seconds(15);
    check("explicit replacement uses fresh serial within original admission budget",
          owner.retry(id,n,h,live(f,pair),1,2,t+seconds(14))&&
          receiver.announce(c::SessionRejoinProfile,nextOffer,world,witness,t+seconds(14))&&
          owner.sendNext(id,n,h,collect,t+seconds(15))==c::JoinPartSend::Sent&&last&&last->id.serial==2&&
          receiver.part(c::SessionRejoinProfile,*first,firstBytes,firstReceipt,world,witness,pair,t+seconds(15))==c::PartStatus::Stale&&
          !receiver.takeDecode(world,witness,pair,t+seconds(16))&&
          owner.ackPart(id,n,h,1,0,t+seconds(15))==c::AckProgress::Invalid&&
          owner.ackPart(id,n,h,2,0,t+seconds(15))==c::AckProgress::Progress);
    check("actual actor loss permanently closes uninstalled receive owner",
          receiver.expire(world,c::ClientAdmissionWitness<O>{},t+seconds(16))&&
          !receiver.announce(c::SessionRejoinProfile,nextOffer,world,witness,t+seconds(16))&&
          !receiver.takeDecode(world,witness,pair,t+seconds(16)));
    check("replacement cannot renew absolute admission deadline",
          owner.expire(h,t+seconds(30))==c::PeerExpiry::Retiring&&f.step(1)&&
          owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&
          !f.w.valid(p.capsule)&&f.w.bindingValid(host.capsule)&&f.runtime->bundle()->bound==expected->bound);
}
static void nativeDepartureAndGenerationLimit(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;check("generation ceiling actual fixture",f.init()&&f.step(60));
    auto pair=roster;pair[1].generation=c::ProjectionIdMax-1;
    c::Membership m(pair[0],pair[1]);
    c::RemovalAuthority gate(*f.runtime,pair,2,1,20);
    const auto epoch=m.host().capsule.epoch;
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,gate,live(f,pair),V{epoch,{1,1},1,h.connection},h,
                               V{epoch,{1,2},2,r.connection},r,8);
    const auto t=steady_clock::now();
    check("exact departure boundary only, early poll does not poison",
          owner.disconnectController(r.controller)&&owner.finishDeparture(h,{})==c::DepartureStatus::Waiting&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly);
    auto last=owner.reserve(V{epoch,{1,2},3,{3}},h,t);
    bool refusedPolicy=false;
    try{c::SessionReconnectCapability<O> late(owner,{111,225,epoch},c::SessionRejoinProfile,seconds(60),4);}
    catch(const std::invalid_argument&){refusedPolicy=true;}
    check("selected direct identity policy cannot migrate mid-epoch into session capability",refusedPolicy);
    check("last representable generation is allocated by sole binding",
          last&&last->generation==c::ProjectionIdMax&&owner.disconnectConnection(last->connection,{3}));
    check("logical generation exhaustion refuses without wrap or host loss",
          !owner.reserve(V{epoch,{1,2},4,{4}},h,t)&&!owner.reserve(V{epoch,{1,2},5,{5}},h,t)&&
          m.phase()==Phase::HostOnly&&owner.pollHost(h)&&f.step(1));
    Fixture bad;check("invalid departure ledger actual fixture",bad.init()&&bad.step(60));
    c::Membership bm(roster[0],roster[1]);
    c::RemovalAuthority bg(*bad.runtime,roster,2,1,20);
    c::NativeJoinOwner<O> failing(bm,*bad.runtime,*bad.clock,bg,live(bad,roster),V{epoch,{1,1},1,h.connection},h,
                               V{epoch,{1,2},2,r.connection},r,4);
    check("missing actual host-only registry on due boundary closes both layers",
          failing.disconnectController(r.controller)&&bad.step(1)&&
          failing.finishDeparture(h,{})==c::DepartureStatus::Poisoned&&bm.phase()==Phase::Closed&&
          !bad.runtime->healthy()&&!failing.reserve(V{epoch,{1,2},3,{3}},h,t));
}

// Cross-boundary integration: current host has committed destruction while
// remote absent, then exactly one successor native generation and independent
// client snapshot/render/NP activation. Not UE network or account evidence.
static void nativeRejoinAfterFieldEdit(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;
    check("owner field-edit rejoin fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();
    const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}},next{{3},{30},{31},{32}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);
    auto oldId=owner.connectionForController(r.controller);
    const auto t=steady_clock::now();
    const c::SessionScope scope{111,223,epoch};
    c::SessionReconnectCapability<O> capability(owner,scope,c::SessionRejoinProfile,seconds(120),4);
    c::VerifierRef first{},rotated{};first[0]=1;rotated[0]=2; // synthetic refs only
    check("initial exact active owner receives session-only verifier ref",
          oldId&&delivered(capability,scope,*oldId,r,h,first,t));
    const auto originalBound=f.runtime->bundle()->bound;
    auto oldPacket=f.runtime->capture(live(f,roster),old.player);
    auto oldBytes=oldPacket?wire::encode(*oldPacket):std::nullopt;
    check("retired exact native owner loses all previous rights",oldId&&oldBytes&&owner.disconnectController({20,false})&&
          f.step(1)&&owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly&&
          !owner.gameplayIdentity(*oldId,r,h));
    const auto hostFrame=f.clock->nextNative();
    check("host-only input must pass exact owner, not raw numeric coordinator",
          f.clock->submit(hostFrame,{host.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitRemoteInput(*oldId,r,h,hostFrame,{host.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitHostInput(h,hostFrame,{old.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitHostInput(h,hostFrame,{host.capsule,0,0,false})==SubmitResult::Accepted&&
          owner.submitHostInput(h,hostFrame,{host.capsule,0,0,false})==SubmitResult::Duplicate&&
          owner.submitHostInput(h,hostFrame,{host.capsule,100,0,true})==SubmitResult::Conflict&&f.step(1));
    const auto& id=originalBound->id.content;
    const c::RemovalIdentity hostId{host.player,host.generation,host.capsule};
    const c::RemovalIntent intent{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.nextTx,f.clock->tick(),1};
    auto staleHost=h;staleHost.pawn={99};
    check("only exact observed host can submit to claimed native ledger",
          ledger.submit(hostId,intent,singleton(f,m)).status==c::RemovalStatus::Denied&&
          owner.submitHostRemoval(staleHost,intent,singleton(f,m)).status==c::RemovalStatus::Denied&&
          owner.submitHostRemoval(h,intent,singleton(f,m)).status==c::RemovalStatus::Pending);
    check("actual canonical destruction while peer absent",
          f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present());
    auto expected=JA::expect(*f.runtime);
    check("actual successor field bound and original host ledger retained",expected&&expected->bound!=originalBound&&
          expected->bound->id.content.nextTx==2&&owner.submitHostRemoval(h,intent,singleton(f,m)).status==c::RemovalStatus::Committed);
    auto reserved=capability.reserve(c::TrustedSessionClaim<O>{scope,first,next.connection,3,c::SessionRejoinProfile},next.connection,h,t);
    check("fresh stable slot reservation on existing destroyed world",reserved&&reserved->generation==old.generation+1);
    const c::Participant p{old.player,reserved->generation,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{-400,126},{},30,80,80};
    check("native dormant successor preserves actual destruction and clock",
          owner.admit(reserved->connection,next,h,singleton(f,m),*expected,shape,f.ev,t+seconds(1))==JR::Admitted&&
          f.step(1)&&f.clock->admissionPending(p.capsule)&&f.runtime->bundle()->bound==expected->bound);
    const c::Roster pair{host,p};
    const auto dormantFrame=f.clock->nextNative();
    check("dormant native remote cannot submit even with exact valid new key",
          owner.submitRemoteInput(reserved->connection,next,h,dormantFrame,{p.capsule,100,0,true})==SubmitResult::Unknown&&
          f.clock->submit(dormantFrame,{p.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitHostInput(h,dormantFrame,{host.capsule,0,0,false})==SubmitResult::Accepted&&f.step(1)&&
          f.clock->admissionPending(p.capsule));
    check("dormant member cannot spend removal nonce and host ledger frozen during admission",
          owner.submitRemoteRemoval(reserved->connection,next,h,intent,live(f,pair)).status==c::RemovalStatus::Denied&&
          owner.submitHostRemoval(h,intent,live(f,pair)).status==c::RemovalStatus::Busy);
    auto projection=owner.bindingProjection(reserved->connection,next,h,t+seconds(2));
    check("exact successor owner starts repair snapshot offer",projection&&
          owner.offer(reserved->connection,next,h,live(f,pair),1,t+seconds(2)));
    const c::TransferId channel{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,p.player,p.generation,1,2};
    const c::RejoinWorld actualWorld{int32_t(channel.world),int32_t(channel.fieldEpoch),int32_t(channel.domainEpoch)};
    c::ClientAdmissionWitness<O> witness{
        {projection->domainEpoch,projection->host,c::ActorAdmissionStage::Active,h.playerState,h.pawn,false},
        {projection->domainEpoch,projection->remote,c::ActorAdmissionStage::Dormant,next.playerState,next.pawn,true}};
    using Gate=c::RejoinAdmissionGate<O>;
    const c::RejoinProfile legacy{0x33574350u,3};
    auto advertised=c::projectRejoin(c::SessionRejoinProfile,expected->bound,*projection);
    auto wrongWorld=actualWorld;wrongWorld.fieldEpoch=wrongWorld.domainEpoch;
    check("no v3 fallback or wrong independent field epoch before replica creation",
          advertised&&actualWorld.fieldEpoch!=actualWorld.domainEpoch&&
          !Gate::accept(legacy,c::SessionRejoinProfile,*advertised,actualWorld,witness)&&
          !Gate::accept(c::SessionRejoinProfile,legacy,*advertised,actualWorld,witness)&&
          !Gate::accept(c::SessionRejoinProfile,{c::RejoinMagic,5},*advertised,actualWorld,witness)&&
          !Gate::accept(c::SessionRejoinProfile,c::SessionRejoinProfile,*advertised,wrongWorld,witness));
    auto gate=Gate::accept(c::SessionRejoinProfile,c::SessionRejoinProfile,*advertised,actualWorld,witness);
    auto wrongActor=witness;wrongActor.remote.binding.generation=int32_t(old.generation);
    check("version negotiation cannot substitute actual new replicated actor identity",
          gate&&!Gate::accept(c::SessionRejoinProfile,c::SessionRejoinProfile,*advertised,actualWorld,wrongActor));
    auto localRegistry=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    FA::j3wire::Identity localIdentity{expected->bound->finalRoot->config(),localRegistry,channel.fieldEpoch,channel.domainEpoch,{{0,0},1,2}};
    using Receiver=c::DormantJoinReceiver<O>;
    Receiver receiver(*gate,localIdentity,channel);
    // Independent fault-test receiver only; no second production owner or solver.
    Receiver lateReceiver(*gate,localIdentity,channel);
    check("independent test receiver exact offer",lateReceiver.announce(c::SessionRejoinProfile,channel,actualWorld,witness,t+seconds(2)));
    auto unannounced=channel;unannounced.serial=2;
    check("only explicit owner initial serial and exact v4 profile can announce receive",
          !receiver.announce(legacy,channel,actualWorld,witness,t+seconds(2))&&
          !receiver.announce(c::SessionRejoinProfile,unannounced,actualWorld,witness,t+seconds(2))&&
          receiver.announce(c::SessionRejoinProfile,channel,actualWorld,witness,t+seconds(2)));
    std::optional<c::PartHeader> last;
    size_t wireBytes=0;
    auto collect=[&](const c::PartHeader& header,std::span<const uint8_t> bytes,std::span<const uint8_t> receipt){
        auto wrongHeader=header;wrongHeader.id.fieldEpoch=channel.domainEpoch;
        auto staleHeader=header;staleHeader.id.pawnGeneration=old.generation;
        auto wrongSerial=header;wrongSerial.id.serial++;
        if(!gate->part(c::SessionRejoinProfile,channel,header,bytes.size(),receipt.size(),actualWorld,witness)||
           gate->part(legacy,channel,header,bytes.size(),receipt.size(),actualWorld,witness)||
           gate->part(c::SessionRejoinProfile,channel,wrongHeader,bytes.size(),receipt.size(),actualWorld,witness)||
           gate->part(c::SessionRejoinProfile,channel,staleHeader,bytes.size(),receipt.size(),actualWorld,witness)||
           gate->part(c::SessionRejoinProfile,channel,wrongSerial,bytes.size(),receipt.size(),actualWorld,witness)||
           receiver.part(legacy,header,bytes,receipt,actualWorld,witness,pair,t+seconds(2))!=c::PartStatus::Rejected||
           receiver.part(c::SessionRejoinProfile,wrongHeader,bytes,receipt,actualWorld,witness,pair,t+seconds(2))!=c::PartStatus::Rejected||
           receiver.part(c::SessionRejoinProfile,wrongSerial,bytes,receipt,actualWorld,witness,pair,t+seconds(2))!=c::PartStatus::Rejected)return false;
        const auto status=receiver.part(c::SessionRejoinProfile,header,bytes,receipt,actualWorld,witness,pair,t+seconds(2));
        const auto other=lateReceiver.part(c::SessionRejoinProfile,header,bytes,receipt,actualWorld,witness,pair,t+seconds(2));
        if(other!=status||(status!=c::PartStatus::Pending&&status!=c::PartStatus::Complete))return false;
        wireBytes+=bytes.size();last=header;return true;
    };
    bool assembled=false;
    for(size_t i=0;i<c::PartsMax;++i){
        last.reset();
        if(owner.sendNext(reserved->connection,next,h,collect,t+seconds(2))!=c::JoinPartSend::Sent||!last)break;
        const auto ack=owner.ackPart(reserved->connection,next,h,1,last->index,t+seconds(2));
        if(ack==c::AckProgress::Complete){assembled=true;break;}
        if(ack!=c::AckProgress::Progress)break;
    }
    auto raw=FA::J3FieldCodec::encode(expected->bound,FA::j3wire::Kind::Snapshot);
    auto job=receiver.takeDecode(actualWorld,witness,pair,t+seconds(2));
    auto lateJob=lateReceiver.takeDecode(actualWorld,witness,pair,t+seconds(2));
    check("one detached immutable decode job per exact receiver",
          assembled&&job&&lateJob&&!receiver.takeDecode(actualWorld,witness,pair,t+seconds(2))&&
          !receiver.retry(actualWorld,witness,t+seconds(2)));
    std::optional<Receiver::DecodeResult> done,lateDone;
    const auto ownerThread=std::this_thread::get_id();
    std::thread::id workerThread;
    std::thread decodeWorker([&]{workerThread=std::this_thread::get_id();done.emplace(std::move(*job).run());});
    decodeWorker.join();
    std::thread lateWorker([&]{lateDone.emplace(std::move(*lateJob).run());});
    lateWorker.join();
    check("actual detached worker result cannot cross exact receiver identity",
          workerThread!=ownerThread&&done&&lateDone&&
          !receiver.finishDecode(std::move(*lateDone),actualWorld,witness,pair,t+seconds(3)));
    check("late worker result after bounded deadline cannot reopen receiver",
          lateReceiver.expire(actualWorld,witness,t+seconds(12))&&
          !lateReceiver.finishDecode(std::move(*lateDone),actualWorld,witness,pair,t+seconds(12))&&
          !lateReceiver.takeDecode(actualWorld,witness,pair,t+seconds(12)));
    auto prepared=receiver.finishDecode(std::move(*done),actualWorld,witness,pair,t+seconds(3));
    const auto compressedSize=wireBytes;
    check("exact complete receiver handoff uses existing repair snapshot and only one verified lease",
          assembled&&prepared&&prepared->id==channel&&raw&&compressedSize<raw->size()&&
          !receiver.takeDecode(actualWorld,witness,pair,t+seconds(3))&&
          !receiver.finishDecode(std::move(*done),actualWorld,witness,pair,t+seconds(3))&&
          !receiver.announce(c::SessionRejoinProfile,channel,actualWorld,witness,t+seconds(3)));
    const auto reconstructed=FA::J3FieldCodec::encode(prepared->verified->bound(),FA::j3wire::Kind::Snapshot);
    check("repair bytes reconstruct exact canonical successor, not retired root",reconstructed&&*reconstructed==*raw);
    auto decoded=FA::J3FieldCodec::Decoded{FA::j3wire::Status::Ok,prepared->verified};
    auto cutoverBytes=std::span<const uint8_t>(prepared->receipt);
    auto packet=wire::decode(cutoverBytes);
    check("versioned gate binds exact canonical receipt to independent roster and field",
          packet&&gate->receipt(channel,*packet,pair)&&!gate->receipt(channel,*oldPacket,pair));
    c::ClientJoinReplica<O> replica(*gate,actualWorld,witness,std::make_unique<R>(std::make_unique<Mock>()),true);
    auto wrongFieldPacket=*packet;wrongFieldPacket.geometry.fieldEpoch++;
    auto wrongFieldBytes=wire::encode(wrongFieldPacket);
    auto wrongField=*prepared;wrongField.receipt=*wrongFieldBytes;
    auto wrongGeneration=*prepared;wrongGeneration.receipt=*oldBytes;
    check("versioned client refuses wrong field epoch independently of accepted actor pair",
          decoded.value&&wrongFieldBytes&&replica.stageDormant(wrongField,actualWorld,witness,pair)==j::Code::Invalid&&!replica.bound());
    check("old generation NP topology cannot stage against current repair field",decoded.value&&
          replica.stageDormant(wrongGeneration,actualWorld,witness,pair)==j::Code::Invalid&&!replica.bound());
    check("independent new actor and field install succeeds with no gameplay permission",
          replica.stageDormant(*prepared,actualWorld,witness,pair)==j::Code::Pending&&!replica.installationReceipt(actualWorld,witness,pair)&&
          replica.pump(actualWorld,witness,pair)==j::Code::Pending&&!replica.installationReceipt(actualWorld,witness,pair)&&
          replica.pump(actualWorld,witness,pair)==j::Code::Ok&&replica.presentationReady(actualWorld,witness,pair)&&!replica.interactive(actualWorld,witness,pair)&&
          replica.bound()->id==expected->bound->id&&replica.bound()->finalRoot!=expected->bound->finalRoot);
    auto installed=replica.installationReceipt(actualWorld,witness,pair);
    check("only exact displayed successor can produce installation receipt",installed&&*installed==channel);
    // Inject only portable renderer failures. The canonical authority stays
    // intact and the genuine displayed replica above is independent.
    auto uploadBackend=std::make_unique<Mock>();auto* upload=uploadBackend.get();
    c::ClientJoinReplica<O> uploadFailure(*gate,actualWorld,witness,std::make_unique<R>(std::move(uploadBackend)),true);
    check("failed-upload fixture stages exactly once",uploadFailure.stageDormant(*prepared,actualWorld,witness,pair)==j::Code::Pending);
    upload->failUpload=true;
    const auto uploadResult=uploadFailure.pump(actualWorld,witness,pair);
    check("dormant upload failure is terminal without local publication",
          uploadResult!=j::Code::Ok&&uploadResult!=j::Code::Pending&&uploadResult!=j::Code::NotReady&&
          !uploadFailure.bound()&&!uploadFailure.installationReceipt(actualWorld,witness,pair)&&
          uploadFailure.stageDormant(*prepared,actualWorld,witness,pair)==j::Code::Stale&&
          uploadFailure.pump(actualWorld,witness,pair)==j::Code::Stale);
    auto visibilityBackend=std::make_unique<Mock>();auto* visibility=visibilityBackend.get();
    c::ClientJoinReplica<O> visibilityFailure(*gate,actualWorld,witness,std::make_unique<R>(std::move(visibilityBackend)),true);
    check("visibility failure fixture commits field but is not yet presented",
          visibilityFailure.stageDormant(*prepared,actualWorld,witness,pair)==j::Code::Pending&&
          visibilityFailure.pump(actualWorld,witness,pair)==j::Code::Pending&&
          visibilityFailure.bound()&&!visibilityFailure.installationReceipt(actualWorld,witness,pair));
    visibility->failVisibility=true;
    // Explicit membership loss during a pending display must stop all
    // further render/CAS pumping, retaining any already committed field.
    const auto committedBeforeLoss=visibilityFailure.bound();
    auto lost=witness;lost.remote.pawn={99};
    check("membership loss after local CAS cannot rollback or resume display",
          visibilityFailure.pump(actualWorld,lost,pair)==j::Code::Stale&&
          visibilityFailure.bound()==committedBeforeLoss&&
          !visibilityFailure.installationReceipt(actualWorld,witness,pair)&&
          visibilityFailure.pump(actualWorld,witness,pair)==j::Code::Stale&&
          f.runtime->bundle()->bound==expected->bound&&f.clock->admissionPending(p.capsule));
    check("exact owner ACK wrong tx and retired channel denied",
          !owner.install(reserved->connection,next,h,live(f,pair),1,1,t+seconds(3))&&
          !owner.install(*oldId,r,h,live(f,pair),1,2,t+seconds(3))&&f.clock->admissionPending(p.capsule));
    auto dormant=f.runtime->capture(live(f,pair),p.player);
    auto dormantBytes=dormant?wire::encode(*dormant):std::nullopt;
    check("actual dormant authority cannot open client",dormantBytes&&!replica.alignAuthority(*dormantBytes,actualWorld,witness,pair));
    check("only exact current owner finalizes after independently installed field",
          owner.install(reserved->connection,next,h,live(f,pair),installed->serial,installed->transaction,t+seconds(3))&&f.clock->topologyStable());
    check("only actual new active owner can rotate consumed session entitlement",
          !delivered(capability,scope,*oldId,r,h,rotated,t+seconds(4))&&
          delivered(capability,scope,reserved->connection,next,h,rotated,t+seconds(4))&&
          !capability.reserve(c::TrustedSessionClaim<O>{scope,first,{4},4,c::SessionRejoinProfile},{4},h,t+seconds(4)));
    auto activated=owner.bindingProjection(reserved->connection,next,h,t+seconds(4));
    auto observed=witness;observed.remote.stage=c::ActorAdmissionStage::Active;
    observed.remoteActivationFrame=activated?activated->activationFrame:0;
    check("actual activated owner projection exists",bool(activated));
    auto activeAdmission=c::projectRejoin(c::SessionRejoinProfile,expected->bound,*activated);
    check("actual active versioned projection exists",bool(activeAdmission));
    auto wrongActive=*activeAdmission;wrongActive.world.fieldEpoch++;
    check("activation cannot change version, field or role identity",
          !gate->permitsActivation(wrongActive,wrongWorld,observed)&&gate->permitsActivation(*activeAdmission,actualWorld,observed)&&
          !gate->permitsActivation(*advertised,actualWorld,witness)&&gate->admission()==*advertised&&
          !gate->observed(actualWorld,observed));
    check("exact active binding still awaits strictly later common NP receipt",replica.activate(*activeAdmission,actualWorld,observed,pair)&&
          !replica.alignAuthority(*dormantBytes,actualWorld,observed,pair)&&!replica.interactive(actualWorld,observed,pair));
    check("actual active native input uses sole original clock",
          f.clock->submit(f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitRemoteInput(*oldId,r,h,f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitRemoteInput(reserved->connection,next,h,f.clock->nextNative(),{old.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitRemoteInput(reserved->connection,next,staleHost,f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Unknown&&
          owner.submitRemoteInput(reserved->connection,next,h,f.clock->nextNative()-1,{p.capsule,100,0,true})==SubmitResult::Late&&
          owner.submitRemoteInput(reserved->connection,next,h,f.clock->nextNative()+3,{p.capsule,100,0,true})==SubmitResult::Future&&
          owner.submitRemoteInput(reserved->connection,next,h,f.clock->nextNative(),{p.capsule,100,0,true})==SubmitResult::Accepted&&f.step(1));
    auto fresh=f.runtime->capture(live(f,pair),p.player);
    auto freshBytes=fresh?wire::encode(*fresh):std::nullopt;
    check("actual postactivation native receipt resumes client on destroyed geometry",
          freshBytes&&replica.alignAuthority(*freshBytes,actualWorld,observed,pair)&&replica.interactive(actualWorld,observed,pair)&&
          replica.gameplay(actualWorld,observed,pair)->geometryRevision==2&&replica.advance({p.capsule,0,0,false},actualWorld,observed,pair)&&
          replica.bound()->id==expected->bound->id);
    check("host committed nonce survives successor and stale remote cannot remove",
          owner.submitHostRemoval(h,intent,live(f,pair)).status==c::RemovalStatus::Committed&&
          owner.submitRemoteRemoval(*oldId,r,h,intent,live(f,pair)).status==c::RemovalStatus::Denied&&
          owner.submitRemoteRemoval(reserved->connection,next,h,intent,live(f,pair)).status==c::RemovalStatus::Stale);
    auto changedShape=pair;changedShape[1].radius+=1.f;
    check("independently observed changed capsule dimensions close active rejoin replica",
          !replica.interactive(actualWorld,observed,changedShape)&&!replica.interactive(actualWorld,observed,pair)&&
          !replica.alignAuthority(*freshBytes,actualWorld,observed,pair)&&!replica.gameplay(actualWorld,observed,pair));
    // Another exact replica tests the actual observed world boundary
    // independently of the already closed shape-mismatch instance.
    c::ClientJoinReplica<O> worldReplica(*gate,actualWorld,witness,std::make_unique<R>(std::make_unique<Mock>()),true);
    check("actual world change before field installation closes original versioned replica",
          worldReplica.stageDormant(*prepared,wrongWorld,witness,pair)==j::Code::Stale&&
          worldReplica.stageDormant(*prepared,actualWorld,witness,pair)==j::Code::Stale&&!worldReplica.bound());
    std::cout<<"J3_REJOIN_REPAIR_RAW_BYTES "<<raw->size()<<" WIRE_BYTES "<<compressedSize<<std::endl;
}

// Distinct scenario: reconnect to intact tx1, then actually commit a
// terrain edit with the same host ledger and active successor replica.
static void nativeActiveCutover(){
    using O=TestNativeObject;using V=c::VerifiedConnection<O>;using N=c::NativeObjects<O>;
    using namespace std::chrono;
    Fixture f;check("active rejoin cutover actual authority fixture",f.init()&&f.step(60));
    c::Membership m(roster[0],roster[1]);
    c::RemovalAuthority ledger(*f.runtime,roster,2,1,20);
    const auto host=m.host(),old=m.remote();const auto epoch=host.capsule.epoch;
    const c::PeerPrincipal hp{1,1},rp{1,2};
    const N h{{1},{10},{11},{12}},r{{2},{20},{21},{22}},n{{3},{30},{31},{32}};
    c::NativeJoinOwner<O> owner(m,*f.runtime,*f.clock,ledger,live(f,roster),
        V{epoch,hp,1,h.connection},h,V{epoch,rp,2,r.connection},r,8);
    const auto t=steady_clock::now();
    const c::SessionScope scope{111,226,epoch};
    c::SessionReconnectCapability<O> capability(owner,scope,c::SessionRejoinProfile,seconds(120),4);
    c::VerifierRef ref{};ref[0]=1; // synthetic verifier reference, not credentials
    auto oldId=owner.connectionForController(r.controller);
    check("active cutover predecessor retires and capability stays session-scoped",
          oldId&&delivered(capability,scope,*oldId,r,h,ref,t)&&
          owner.disconnectController(r.controller)&&f.step(1)&&
          owner.finishDeparture(h,singleton(f,m))==c::DepartureStatus::HostOnly);
    auto reservation=capability.reserve(c::TrustedSessionClaim<O>{scope,ref,n.connection,3,c::SessionRejoinProfile},n.connection,h,t);
    check("successor has new exact incarnation before intact field",bool(reservation));
    auto expected=JA::expect(*f.runtime);
    const c::Participant p{old.player,reservation->generation,k(f.w.highWater()+1),30,80,80};
    const PawnAdmission shape{p.capsule,{400,126},{},30,80,80};
    check("initial dormant body uses existing intact authority",expected&&expected->bound->id.content.nextTx==1&&
          owner.admit(reservation->connection,n,h,singleton(f,m),*expected,shape,f.ev,t+seconds(1))==JR::Admitted&&f.step(1));
    const c::Roster pair{host,p};
    auto projection=owner.bindingProjection(reservation->connection,n,h,t+seconds(2));
    check("exact initial transfer offer",projection&&owner.offer(reservation->connection,n,h,live(f,pair),1,t+seconds(2)));
    const auto& field=expected->bound->id.content;
    const c::TransferId channel{field.request.world,field.request.fieldEpoch,field.request.domainEpoch,p.player,p.generation,1,1};
    const c::RejoinWorld world{int32_t(channel.world),int32_t(channel.fieldEpoch),int32_t(channel.domainEpoch)};
    c::ClientAdmissionWitness<O> witness{
        {projection->domainEpoch,projection->host,c::ActorAdmissionStage::Active,h.playerState,h.pawn,false},
        {projection->domainEpoch,projection->remote,c::ActorAdmissionStage::Dormant,n.playerState,n.pawn,true}};
    auto advertised=c::projectRejoin(c::SessionRejoinProfile,expected->bound,*projection);
    auto gate=c::RejoinAdmissionGate<O>::accept(c::SessionRejoinProfile,c::SessionRejoinProfile,*advertised,world,witness);
    check("independent v4 world and exact actor pins",bool(gate));
    auto localRegistry=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    FA::j3wire::Identity localIdentity{expected->bound->finalRoot->config(),localRegistry,channel.fieldEpoch,channel.domainEpoch,{{0,0},1,2}};
    using Receiver=c::DormantJoinReceiver<O>;
    Receiver receiver(*gate,localIdentity,channel);
    check("actual intact snapshot receive offer",receiver.announce(c::SessionRejoinProfile,channel,world,witness,t+seconds(2)));
    std::optional<c::PartHeader> last;
    auto collect=[&](const c::PartHeader& header,std::span<const uint8_t> bytes,std::span<const uint8_t> receipt){
        const auto status=receiver.part(c::SessionRejoinProfile,header,bytes,receipt,world,witness,pair,t+seconds(2));
        if(status!=c::PartStatus::Pending&&status!=c::PartStatus::Complete)return false;
        last=header;return true;
    };
    bool assembled=false;
    for(size_t i=0;i<c::PartsMax;++i){
        last.reset();
        if(owner.sendNext(reservation->connection,n,h,collect,t+seconds(2))!=c::JoinPartSend::Sent||!last)break;
        const auto ack=owner.ackPart(reservation->connection,n,h,1,last->index,t+seconds(2));
        if(ack==c::AckProgress::Complete){assembled=true;break;}
        if(ack!=c::AckProgress::Progress)break;
    }
    auto job=receiver.takeDecode(world,witness,pair,t+seconds(2));
    check("actual intact full transfer complete",assembled&&job);
    std::optional<Receiver::DecodeResult> done;
    std::thread worker([&]{done.emplace(std::move(*job).run());});worker.join();
    auto prepared=receiver.finishDecode(std::move(*done),world,witness,pair,t+seconds(3));
    c::ClientJoinReplica<O> replica(*gate,world,witness,std::make_unique<R>(std::make_unique<Mock>()),true);
    check("same replica installs intact field before activation",prepared&&
          replica.stageDormant(*prepared,world,witness,pair)==j::Code::Pending&&
          replica.pump(world,witness,pair)==j::Code::Pending&&replica.pump(world,witness,pair)==j::Code::Ok);
    auto installed=replica.installationReceipt(world,witness,pair);
    check("exact installed receipt finalizes actual native successor",installed&&
          owner.install(reservation->connection,n,h,live(f,pair),installed->serial,installed->transaction,t+seconds(3)));
    auto activated=owner.bindingProjection(reservation->connection,n,h,t+seconds(4));
    check("actual active projection exists",bool(activated));
    auto active=c::projectRejoin(c::SessionRejoinProfile,expected->bound,*activated);
    auto observed=witness;observed.remote.stage=c::ActorAdmissionStage::Active;observed.remoteActivationFrame=activated->activationFrame;
    check("fresh frame required before active cutover",active&&replica.activate(*active,world,observed,pair)&&f.step(1));
    auto initial=f.runtime->capture(live(f,pair),p.player);
    auto initialBytes=initial?wire::encode(*initial):std::nullopt;
    check("actual resumed successor predicts on same intact world",initialBytes&&replica.alignAuthority(*initialBytes,world,observed,pair)&&
          replica.interactive(world,observed,pair)&&replica.advance({p.capsule,0,0,false},world,observed,pair));
    const auto intactReplica=replica.bound();
    auto conflictingInitial=*initial;conflictingInitial.geometry.digest[0]^=1;
    auto conflictingInitialBytes=wire::encode(conflictingInitial);
    check("same committed transaction with conflicting geometry cannot update actual NP watermark",
          conflictingInitialBytes&&!replica.observeAuthority(*conflictingInitialBytes,world,observed,pair)&&
          !replica.alignAuthority(*conflictingInitialBytes,world,observed,pair)&&replica.interactive(world,observed,pair));
    const c::RemovalIntent intent{field.request.world,field.request.fieldEpoch,field.request.domainEpoch,field.nextTx,f.clock->tick(),1};
    check("exact observed host can edit AFTER successor activation",owner.submitHostRemoval(h,intent,live(f,pair)).status==c::RemovalStatus::Pending&&
          f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present());
    auto bound=f.runtime->bundle()->bound;
    auto edited=f.runtime->capture(live(f,pair),p.player);
    auto editedBytes=edited?wire::encode(*edited):std::nullopt;
    auto delta=FA::J3FieldCodec::encode(bound,FA::j3wire::Kind::Delta);
    check("active host destruction keeps native actor identity and new canonical tx",
          bound&&bound->id.content.nextTx==2&&editedBytes&&delta&&
          owner.gameplayIdentity(reservation->connection,n,h)&&
          owner.submitHostRemoval(h,intent,live(f,pair)).status==c::RemovalStatus::Committed);
    check("actual successor NP observation before field bytes suspends old client motion",
          replica.observeAuthority(*editedBytes,world,observed,pair)&&
          replica.bound()==intactReplica&&!replica.interactive(world,observed,pair)&&
          !replica.advance({p.capsule,100,0,true},world,observed,pair)&&
          !replica.observeAuthority(*initialBytes,world,observed,pair)&&
          !replica.alignAuthority(*initialBytes,world,observed,pair));
    auto conflictingEdited=*edited;conflictingEdited.geometry.digest[0]^=1;
    auto conflictingEditedBytes=wire::encode(conflictingEdited);
    check("same future transaction cannot substitute different geometry stamp",
          conflictingEditedBytes&&!replica.observeAuthority(*conflictingEditedBytes,world,observed,pair)&&
          !replica.interactive(world,observed,pair));
    check("duplicate current authority observation alone cannot open motion",
          replica.observeAuthority(*editedBytes,world,observed,pair)&&
          !replica.interactive(world,observed,pair)&&
          replica.stage(prepared->verified,prepared->receipt,world,observed,pair)==j::Code::Stale);
    FA::J3FieldCodec::Decoded decoded;
    std::thread deltaWorker([&]{decoded=FA::J3FieldCodec::decode(*delta,localIdentity,intactReplica->finalRoot,false);});deltaWorker.join();
    check("same rejoined client independently verifies actual active delta",
          decoded.value&&decoded.value->kind()==FA::j3wire::Kind::Delta&&decoded.value->bound()->id==bound->id&&
          replica.stage(decoded.value,*conflictingEditedBytes,world,observed,pair)==j::Code::Invalid&&
          replica.bound()==intactReplica&&replica.stage(decoded.value,*editedBytes,world,observed,pair)==j::Code::Pending&&
          !replica.interactive(world,observed,pair)&&!replica.advance({p.capsule,0,0,false},world,observed,pair));
    check("active geometry display alone cannot resume or accept old transaction",
          replica.pump(world,observed,pair)==j::Code::Pending&&replica.pump(world,observed,pair)==j::Code::Ok&&
          replica.bound()->id==bound->id&&replica.bound()->finalRoot!=bound->finalRoot&&
          !replica.installationReceipt(world,observed,pair)&&!replica.interactive(world,observed,pair)&&
          replica.observeAuthority(*editedBytes,world,observed,pair)&&
          !replica.alignAuthority(*initialBytes,world,observed,pair)&&!replica.interactive(world,observed,pair));
    // The existing active-cutover NPResumeBarrier permits an equal minimum
    // frame AFTER actual independent NP pose alignment. Do not treat the
    // transfer-local preparation receipt as that trusted NP call. The
    // separate strict greater-than join activation floor remains unchanged.
    check("actual next common NP frame after active terrain cutover",f.step(1));
    auto fresh=f.runtime->capture(live(f,pair),p.player);
    auto freshBytes=fresh?wire::encode(*fresh):std::nullopt;
    check("same actor and replica resume only with current active terrain",
          freshBytes&&replica.alignAuthority(*freshBytes,world,observed,pair)&&replica.interactive(world,observed,pair)&&
          replica.gameplay(world,observed,pair)->geometryRevision==2&&
          !replica.observeAuthority(*editedBytes,world,observed,pair)&&replica.interactive(world,observed,pair)&&
          replica.advance({p.capsule,0,0,false},world,observed,pair)&&
          !replica.restore(initial->seed.frame,initial->geometry,world,observed,pair)&&
          !owner.gameplayIdentity(*oldId,r,h));
}
static void admissionProjectionLimits(){
    using O=TestNativeObject;
    const c::RemovalIdentity h{256,1,{9,1}},r{257,2,{9,2}};
    auto p=c::projectAdmission(h,r,c::ActorAdmissionStage::Dormant);
    check("projection rejects epoch and member aliases",p&&
          !c::projectAdmission(h,{r.player,r.generation,{10,2}},c::ActorAdmissionStage::Dormant)&&
          !c::projectAdmission(h,{h.player,2,{9,2}},c::ActorAdmissionStage::Dormant)&&
          !c::projectAdmission(h,{r.player,2,h.capsule},c::ActorAdmissionStage::Dormant));
    check("active projection must carry a bounded actual activation frame",
          !c::projectAdmission(h,r,c::ActorAdmissionStage::Active)&&
          !c::projectAdmission(h,r,c::ActorAdmissionStage::Active,c::ProjectionIdMax)&&
          !c::projectAdmission(h,r,c::ActorAdmissionStage::Dormant,61)&&
          c::projectAdmission(h,r,c::ActorAdmissionStage::Active,61));
    check("projection checked signed transport limits before narrowing",
          c::projectMember({c::ProjectionIdMax,c::ProjectionIdMax,{c::ProjectionIdMax,c::ProjectionCapsuleMax}})&&
          !c::projectMember({c::ProjectionIdMax+1,1,{9,2}})&&!c::projectMember({257,c::ProjectionIdMax+1,{9,2}})&&
          !c::projectMember({257,1,{c::ProjectionIdMax+1,2}})&&!c::projectMember({257,1,{9,c::ProjectionCapsuleMax+1}})&&!c::projectMember({257,1,{9,c::ProjectionKeyMax}}));
    check("actual NP origin plus common frame checked before signed addition",
          c::npFrameFits(500,c::ProjectionIdMax-501,1)&&!c::npFrameFits(500,c::ProjectionIdMax-500,1)&&
          !c::npFrameFits(-1,1)&&!c::npFrameFits(int64_t(c::ProjectionIdMax)+1,0)&&
          !c::npFrameFits(1,UINT64_MAX)&&!c::npFrameFits(1,1,UINT64_MAX));
    topology::Seed seed;seed.epoch=9;seed.revision=1;seed.geometryRevision=1;seed.frame=1;seed.nativeOrigin=500;
    check("NP revision and geometry fit independently",c::npSeedFits(seed,1));
    seed.revision=c::ProjectionIdMax+1;
    check("NP structural revision overflow rejected",!c::npSeedFits(seed));
    seed.revision=1;seed.geometryRevision=c::ProjectionIdMax+1;
    check("NP geometry revision overflow rejected",!c::npSeedFits(seed));
    c::ClientAdmissionWitness<O> w{{9,p->host,c::ActorAdmissionStage::Active,{11},{12},false},
                                  {9,p->remote,c::ActorAdmissionStage::Dormant,{21},{22},true}};
    auto wrong=w;wrong.remote.binding.generation=1;
    check("independent old actor binding cannot validate fresh logical generation",w.matches(*p)&&!wrong.matches(*p));
    wrong=w;wrong.remote.binding.capsule=3;
    check("independent wrong capsule cannot validate logical roster",!wrong.matches(*p));
    wrong=w;wrong.remote.epoch=8;
    check("independent wrong epoch cannot validate logical roster",!wrong.matches(*p));
    wrong=w;wrong.remote.playerState=wrong.host.pawn;
    check("cross-role replicated actor alias denied",!wrong.matches(*p));
    wrong=w;wrong.remote.local=false;
    check("recipient must be actual local pawn",!wrong.matches(*p));
}
static void clientNativePins(){
    using O=TestNativeObject;
    using View=c::ClientRosterObservation<O>;
    View initial;
    initial.members[0]={256,1,{11},{12},false};
    initial.members[1]={257,1,{21},{22},true};
    check("actual client pair pins exact state and pawn incarnations",initial.valid(257)&&initial.matches(initial,257));
    auto actual=initial;
    actual.members[0].pawn={32};
    check("numeric remote identity cannot inherit different pawn",!initial.matches(actual,257));
    actual=initial;actual.members[0].playerState={31};
    check("numeric remote identity cannot inherit different PlayerState",!initial.matches(actual,257));
    actual=initial;actual.members[1].pawn={22,false};
    check("dead exact local pawn cannot continue prediction",!initial.matches(actual,257));
    actual=initial;actual.members[0].pawn=actual.members[1].playerState;
    check("cross-role state/pawn alias rejected",!actual.valid(257)&&!initial.matches(actual,257));
    actual=initial;actual.members[1].generation=2;
    check("fresh generation requires a new replica",actual.valid(257)&&!initial.matches(actual,257));
    actual=initial;actual.members[0].local=true;
    check("one exact autonomous recipient required",!actual.valid(257)&&!initial.valid(256)&&!initial.valid(0));
    actual=initial;std::swap(actual.members[0],actual.members[1]);
    check("noncanonical order cannot substitute pinned pair",!actual.valid(257)&&!initial.matches(actual,257));
}

int main(){try{nativeRegistry();nativeRegistryLifecycle();nativeJoinOwner();nativeInputRetirement();nativeInputFrameEnvelope();nativeOwnerLifetime();nativeHostLoss();nativeRemotePoll();sessionCapabilityLifecycle();capabilityDeliveryFailure();nativeTransferDeadline();nativeDepartureAndGenerationLimit();nativeRejoinAfterFieldEdit();nativeActiveCutover();admissionProjectionLimits();clientNativePins();intact();changedField();cancelledJoin();boundedRecovery();joinTimeouts();trustedBinding();dormantCorrectionBoundary();std::cout<<"J3_JOIN_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;}catch(const std::exception& e){std::cerr<<"J3_JOIN_ABORT "<<e.what()<<std::endl;return 1;}}
