#include "../J3Followthrough/fixture.h"
#include "J3JoinAdmission32.h"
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
    check("retire original remote on common native boundary",retire(f,m));
    auto expectation=JA::expect(*f.runtime);
    check("exact host-only root/frame/revision expectation",expectation&&m.phase()==Phase::HostOnly);
    c::Participant p{257,2,k(f.w.highWater()+1),30,80,80};
    PawnAdmission a{p.capsule,{400,126},{},30,80,80};
    auto old=f.runtime->capture(singleton(f,m),m.host().player);
    auto hash=f.w.stateHash();auto history=f.w.historyCount();auto ev=f.ev;
    auto verify=[&](const c::Participant& member,const PawnAdmission& shape){
        return JA::verify(m,*f.runtime,*f.clock,singleton(f,m),*expectation,member,shape);
    };
    auto admit=[&](const c::Participant& member,const PawnAdmission& shape){
        return JA::admitNativeBoundary(m,*f.runtime,*f.clock,singleton(f,m),*expectation,member,shape,f.ev);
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
    check("old key denied, new key participates on existing clock",f.clock->submit(native,{m.remote().capsule,100,0,true})==SubmitResult::Unknown&&f.clock->submit(native,{p.capsule,0,0,false})==SubmitResult::Accepted&&f.step(1));
    auto now=f.runtime->capture(live(f,next),m.host().player);
    auto own=f.runtime->capture(live(f,next),p.player);
    check("actual coherent pair receipts use new generation and exact old geometry",old&&now&&own&&now->geometry==old->geometry&&now->seed.frame==frame+1&&c::matchesRoster(now->seed,next,m.host().player)&&c::matchesRoster(own->seed,next,p.player)&&!c::matchesRoster(own->seed,roster,p.player));
    auto ob=wire::encode(*old),nb=wire::encode(*now);wire::Gate gate;
    check("monotonic wire identity transition requires reseed without geometry edit",ob&&nb&&gate.commit(*ob,*old,wire::Admission::RequiresReseed)&&gate.inspect(*nb,*now)==wire::Admission::RequiresReseed&&gate.commit(*nb,*now,wire::Admission::RequiresReseed)&&gate.inspect(*ob,*old)==wire::Admission::Rejected);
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
    check("original solid floor refuses proposed capsule",!JA::verify(m,*f.runtime,*f.clock,singleton(f,m),*before,p,a));
    const auto& id=before->bound->id.content;
    auto reply=removal.submit({host.player,host.generation,host.capsule},
        {id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.nextTx,f.clock->tick(),1},singleton(f,m));
    check("actual authorized surviving host intent pending",reply.status==c::RemovalStatus::Pending&&!JA::expect(*f.runtime));
    check("pending terrain edit closes native admission",JA::admitNativeBoundary(m,*f.runtime,*f.clock,singleton(f,m),*before,p,a,f.ev)==JR::Rejected);
    // Actual canonical change from existing owner path; no fabricated air.
    check("real removal after retirement",f.drain()&&f.runtime->pump()==j::Code::Ok&&f.runtime->step(f.clock->nextNative(),f.ev).committed&&f.present());
    check("old root/frame/geometry/highwater cannot authorize join",JA::admitNativeBoundary(m,*f.runtime,*f.clock,singleton(f,m),*before,p,a,f.ev)==JR::Rejected);
    auto expected=JA::expect(*f.runtime);
    check("exact current successor root",expected&&expected->bound->id.content.nextTx==2);
    p.capsule=a.key=k(expected->high+1);
    check("exact deleted cells now admit clearance (not support)",JA::verify(m,*f.runtime,*f.clock,singleton(f,m),*expected,p,a));
    // Actual native admission at a different, clear supported-floor location.
    a.position={-400,126};
    check("new native admission preserves committed destruction",JA::admitNativeBoundary(m,*f.runtime,*f.clock,singleton(f,m),*expected,p,a,f.ev)==JR::Admitted&&f.runtime->bundle()->bound==expected->bound);
    const c::Roster next{m.host(),p};
    check("actual new pair common step",f.step(1));
    auto receipt=f.runtime->capture(live(f,next),p.player);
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
}
int main(){try{intact();changedField();std::cout<<"J3_JOIN_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;}catch(const std::exception& e){std::cerr<<"J3_JOIN_ABORT "<<e.what()<<std::endl;return 1;}}
