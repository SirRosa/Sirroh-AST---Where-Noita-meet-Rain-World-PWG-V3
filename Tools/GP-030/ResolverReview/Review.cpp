// DEC-021 independent consumer review. CP112 implementation is unmodified.
#include "fixture.h"
#include "Query.h"

namespace tr=pwg::field::traversal;
using S=tr::Status;using G=tr::GateDecision;
using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;

static tr::Context context(const j::BoundLease& lease,tr::Mode mode,uint64_t tick){
    const auto& id=lease->id.content;
    return {id.request.fieldEpoch,id.request.domainEpoch,tick,id.job,id.origin,
        {tr::ProfileSource::J2PilotStandingCapsule,30,86,1},mode,1};
}
static tr::Result candidate(const j::BoundLease& lease,uint64_t tick,int64_t x2){
    tr::Request q;
    q.context=context(lease,tr::Mode::Grounded,tick);
    q.ability=tr::Ability::StandingSupport;q.area={x2,x2,6,6};
    q.owners={x2<0?f::Key{-1,0}:f::Key{0,0}};q.expiresAt=tick+30;
    return tr::query(lease->finalRoot,q);
}
static G gate(c::ClientReplica& replica,const j::BoundLease& lease,const j::Root& root,
              const j::FeatureKey& key,const f::Run& run,const c::Roster& members=roster){
    // Identity failure takes precedence over pending. No independent authority.
    if(!replica.healthy()||!root||!lease||lease!=replica.committedBound()||
       root!=replica.committedRoot()||root!=lease->finalRoot||
       key.fieldEpoch!=lease->id.content.request.fieldEpoch||
       key.originRevision!=lease->id.content.origin.revision)return G::Rejected;
    if(!replica.presentationReady()||!replica.npAuthorized()||!replica.interactive())return G::Pending;
    return replica.support(lease,key,run,members)?G::Ready:G::Rejected;
}
// Independent oracle: walk actual canonical contour runs, check full FeatureKey
// and descriptor; compute coordinates from integer owner-local grid rather
// than a1::geometry, CP112 runs_ order, host binding list or exactSegment.
static bool pointEq(f::Point a,f::Point b){return a.x==b.x&&a.z==b.z;}
static bool runEq(const f::Run& a,const f::Run& b){
    return pointEq(a.a,b.a)&&pointEq(a.b,b.b)&&pointEq(a.ghostBefore,b.ghostBefore)&&
        pointEq(a.ghostAfter,b.ghostAfter)&&a.direction==b.direction;
}
static bool directionOK(const f::Run& d){
    const auto x=d.b.x-d.a.x,z=d.b.z-d.a.z;
    return (d.direction==0&&x>0&&z==0)||(d.direction==1&&x==0&&z>0)||
           (d.direction==2&&x<0&&z==0)||(d.direction==3&&x==0&&z<0);
}
static bool shapeEq(const j::BoundLease& l,f::Key owner,const f::Run& d,const topology::Segment& s){
    const auto& cfg=l->finalRoot->config();const auto& o=l->id.content.origin;
    const auto scale=double(cfg.cellCmNumerator)/double(cfg.cellCmDenominator)/100.0;
    auto eq=[&](f::Point p,XZ w){
        const auto x=(owner.x-o.chunk.x)*cfg.side+p.x;
        const auto z=(owner.z-o.chunk.z)*cfg.side+p.z;
        return float(double(x)*scale)*100.f==w.x&&float(double(z)*scale)*100.f==w.z;
    };
    return directionOK(d)&&s.oneSided&&s.friction==.7f&&eq(d.a,s.a)&&eq(d.b,s.b)&&
           eq(d.ghostBefore,s.ghostBefore)&&eq(d.ghostAfter,s.ghostAfter);
}
static std::optional<Key> oracle(const j::BoundLease& l,const j::FeatureKey& k,
                                 const f::Run& d,const wire::Packet& p){
    const auto contour=l->finalRoot->derived(k.owner);
    if(!contour||k.halo!=contour->dependencies||
       k.fieldEpoch!=l->id.content.request.fieldEpoch||
       k.originRevision!=l->id.content.origin.revision)return {};
    int hits=0;
    for(const auto& r:contour->runs)if(r.a==k.start&&r.direction==k.direction){
        if(!runEq(r,d))return {};
        ++hits;
    }
    if(hits!=1)return {};
    std::optional<Key> out;
    for(const auto& s:p.seed.segments)if(shapeEq(l,k.owner,d,s)){
        if(out||!s.key.id||s.key.epoch!=p.seed.epoch)return {};
        out=s.key;
    }
    return out;
}
static void allRuns(c::ClientReplica& replica,const j::BoundLease& lease,const wire::Packet& packet,
                    const char* label){
    // Independent solver witness built from the same accepted test packet.
    // The actual replica's own binding is also checked inside its real support.
    auto witness=topology::FrozenDomain::fromAuthority(packet.seed);
    check("oracle independent native witness constructed",bool(witness));
    const auto closure=c::GeometryClosure::deriveVerified(lease);
    check("oracle independent local closure",closure&&closure->matches(packet));
    size_t count=0;std::set<uint64_t> ids;
    for(const auto& [owner,chunk]:lease->finalRoot->chunks()){
        (void)chunk;
        auto contour=lease->finalRoot->derived(owner);if(!contour)continue;
        for(const auto& d:contour->runs){
            j::FeatureKey key{lease->id.content.request.fieldEpoch,owner,contour->dependencies,
                d.a,d.direction,lease->id.content.origin.revision};
            auto expected=oracle(lease,key,d,packet);
            auto actual=replica.support(lease,key,d,roster);
            const auto* live=replica.gameplay(roster);
            check(label,expected&&actual==expected&&closure->exactSegment(key,d,packet)==expected&&
                 witness->binding(*expected)&&live&&expected->epoch==live->epoch&&
                 std::count_if(live->segments.begin(),live->segments.end(),[&](const auto& s){
                     return s.key==*expected&&shapeEq(lease,owner,d,s);})==1&&ids.insert(expected->id).second);
            ++count;
        }
    }
    check("oracle complete contour/segment bijection",count==packet.seed.segments.size()&&ids.size()==count);
    std::cout<<"ORACLE_RUNS "<<count<<" "<<label<<"\n";
}

int main(){try{
    Fixture source;check("setup authority",source.init()&&source.step(60));
    const auto initial=source.runtime->bundle()->bound;
    auto original=source.packet();check("setup packet",bool(original));
    auto snap=Codec::encode(initial,Kind::Snapshot);check("setup snapshot",bool(snap));
    f::a2::j3wire::Identity identity{initial->finalRoot->config(),
        f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),
        1,9,{{0,0},1,2}};
    auto decode=[&](const std::vector<uint8_t>& data,j::Root local,bool full){
        Codec::Decoded result;std::thread worker([&]{result=Codec::decode(data,identity,local,full);});worker.join();return result;
    };
    // Two fresh controlled sessions with a wire-valid permutation of app IDs.
    // This is a trusted test seed, NOT a valid mid-session ID reassignment.
    auto permuted=*original;
    check("setup multiple distinct segments",permuted.seed.segments.size()>1);
    std::vector<Key> keys;for(const auto& s:permuted.seed.segments)keys.push_back(s.key);
    for(size_t i=0;i<keys.size();++i)permuted.seed.segments[i].key=keys[(i+1)%keys.size()];
    std::sort(permuted.seed.segments.begin(),permuted.seed.segments.end(),
              [](const auto& a,const auto& b){return a.key.id<b.key.id;});
    auto pb=wire::encode(permuted),ob=wire::encode(*original);
    check("permuted fresh seed is wire-valid, not a permitted live ID transition",
          pb&&ob&&wire::decode(*pb)&&!wire::identityTransition(permuted.seed,original->seed));
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true);
    auto v=decode(*snap,{},true);
    check("setup real local replica CAS",v.value&&replica.stage(v.value,*pb,roster)==j::Code::Pending&&
          replica.pump(roster)==j::Code::Pending);
    const auto local=replica.committedBound();
    check("independent local field",local&&local->finalRoot!=initial->finalRoot&&
          replica.matchesCommittedAuthority(permuted));
    auto q=candidate(local,replica.confirmedFrame(),11);
    check("query current exact candidate",q.status==S::GeometryOnly&&q.batch&&q.batch->candidates().size()==1);
    const auto& batch=*q.batch;const auto& feature=batch.candidates()[0].key;
    const auto* run=local->finalRoot->resolve(batch.candidates()[0].feature);
    check("query full descriptor",run!=nullptr);
    const auto start=context(local,tr::Mode::Grounded,replica.confirmedFrame());
    const auto action=context(local,tr::Mode::InAction,replica.confirmedFrame());
    auto live=[&](const j::Root& root,const j::FeatureKey& k,const f::Run& r){return gate(replica,local,root,k,r);};
    auto validate=[&](bool starting,auto&& g){return tr::validateGameplay(batch,0,local->finalRoot,
        starting?start:action,starting,g);};
    check("adapter current pending presentation = GatePending, both phases",
          validate(true,live)==S::GatePending&&validate(false,live)==S::GatePending);
    auto foreign=[&](const j::Root& root,const j::FeatureKey& k,const f::Run& r){return gate(replica,initial,root,k,r);};
    check("foreign lease while pending = OwnerRejected",validate(true,foreign)==S::OwnerRejected);
    auto wrongEpoch=feature;wrongEpoch.fieldEpoch++;
    check("bad identity while pending rejects, not pending",live(local->finalRoot,wrongEpoch,*run)==G::Rejected);
    check("adapter presentation alone remains pending NP",replica.pump(roster)==j::Code::Ok&&
          replica.presentationReady()&&!replica.npAuthorized()&&validate(false,live)==S::GatePending);
    check("setup portable NP alignment",replica.alignAuthority(*pb,roster)&&replica.interactive());
    const auto expected=oracle(local,feature,*run,permuted),oldExpected=oracle(local,feature,*run,*original);
    check("selected ID differs from host ID and matches full oracle",expected&&oldExpected&&*expected!=*oldExpected&&
          replica.support(local,feature,*run,roster)==expected);
    check("actual Query consumer GeometryOnly start/continuation",validate(true,live)==S::GeometryOnly&&
          validate(false,live)==S::GeometryOnly);
    allRuns(replica,local,permuted,"permuted fresh replica exact full descriptor");
    c::ClientReplica normal(257,std::make_unique<R>(std::make_unique<Mock>()),true,true);
    auto nv=decode(*snap,{},true);
    check("setup original fresh replica",nv.value&&normal.stage(nv.value,*ob,roster)==j::Code::Pending&&
          normal.pump(roster)==j::Code::Pending&&normal.pump(roster)==j::Code::Ok&&normal.alignAuthority(*ob,roster));
    allRuns(normal,normal.committedBound(),*original,"original replica exact full descriptor");
    auto closure=c::GeometryClosure::deriveVerified(local);
    check("setup closure for controlled negatives",bool(closure));
    auto reversed=permuted;std::reverse(reversed.seed.segments.begin(),reversed.seed.segments.end());
    check("closure selection independent of iteration order; wire rejects unsorted IDs",
          closure->exactSegment(feature,*run,reversed)==expected&&!wire::encode(reversed));

    // Exercise actual resolver on ready replica. Mutations are test-only
    // arguments, no bypass of private state or substitute owner callback.
    auto rejectRun=[&](const char* label,const f::Run& bad){
        auto g=[&](const j::Root& r,const j::FeatureKey& k,const f::Run&){return live(r,k,bad);};
        check(label,!replica.support(local,feature,bad,roster)&&
              !closure->exactSegment(feature,bad,permuted)&&validate(false,g)==S::OwnerRejected);
    };
    auto bad=*run;bad.ghostBefore.x++;rejectRun("wrong ghostBefore = OwnerRejected",bad);
    bad=*run;bad.ghostAfter.z++;rejectRun("wrong ghostAfter = OwnerRejected",bad);
    bad=*run;bad.direction=uint8_t((bad.direction+1)%4);rejectRun("wrong direction = OwnerRejected",bad);
    bad=*run;bad.b.x++;rejectRun("wrong endpoint = OwnerRejected",bad);
    auto missing=feature;missing.start.x++;
    auto missingGate=[&](const j::Root& r,const j::FeatureKey&,const f::Run& d){return live(r,missing,d);};
    check("missing key ready = OwnerRejected",!replica.support(local,missing,*run,roster)&&
          validate(false,missingGate)==S::OwnerRejected);
    auto badHalo=feature;badHalo.halo[0].revision++;
    check("incorrect halo refused by actual field owner",!replica.support(local,badHalo,*run,roster));
    check("ready stale/foreign bound = OwnerRejected",validate(false,foreign)==S::OwnerRejected);

    // Direct closure and admission validator controls. No mutable owner access,
    // fabricated success, private-member exposure or faulting live native world.
    const auto it=std::find_if(permuted.seed.segments.begin(),permuted.seed.segments.end(),
                              [&](const auto& s){return s.key==*expected;});
    check("setup exact selected segment",it!=permuted.seed.segments.end());
    const auto idx=size_t(std::distance(permuted.seed.segments.begin(),it));
    const auto other=(idx+1)%permuted.seed.segments.size();
    auto rejectClosure=[&](const char* label,wire::Packet p){
        auto bytes=wire::encode(p);c::ClientDomain test(257);
        check(label,bytes&&!closure->matches(p)&&!closure->exactSegment(feature,*run,p)&&
              !test.prepareCutover(*bytes,roster,closure,c::FieldInstall::Snapshot));
    };
    auto duplicate=permuted;auto saved=duplicate.seed.segments[other].key;
    duplicate.seed.segments[other]=duplicate.seed.segments[idx];duplicate.seed.segments[other].key=saved;
    rejectClosure("ambiguous duplicate full shape rejected by closure/admission",duplicate);
    auto ghost=permuted;ghost.seed.segments[idx].ghostBefore.x+=1.f;
    rejectClosure("wire-valid wrong ghost shape rejected by closure/admission",ghost);
    auto friction=permuted;friction.seed.segments[idx].friction=.8f;
    rejectClosure("wire-valid wrong friction rejected by closure/admission",friction);
    auto sided=permuted;sided.seed.segments[idx].oneSided=false;
    sided.seed.segments[idx].ghostBefore={};sided.seed.segments[idx].ghostAfter={};
    rejectClosure("wire-valid wrong sidedness rejected by closure/admission",sided);
    auto invalid=permuted;invalid.seed.segments[idx].key.id=0;
    check("zero selected ID refused by closure and wire validator",
          !closure->exactSegment(feature,*run,invalid)&&!wire::encode(invalid));
    invalid=permuted;invalid.seed.segments[idx].key.epoch++;
    check("wrong epoch selected ID refused by closure and wire validator",
          !closure->exactSegment(feature,*run,invalid)&&!wire::encode(invalid));
    invalid=permuted;invalid.seed.segments[idx].key=invalid.seed.segments[other].key;
    check("duplicate app key cannot be admitted by wire/native seed validator",
          !wire::encode(invalid)&&!topology::FrozenDomain::fromAuthority(invalid.seed));
    auto witness=topology::FrozenDomain::fromAuthority(permuted.seed);
    check("unknown native ID fails real binding API (separate witness)",
          witness&&!witness->binding({permuted.seed.epoch,permuted.seed.high+1}));
    // No direct post-admission corruption of private client world; the actual
    // support's !world_->binding branch remains NOT_EXERCISED.

    // Minimal successor witness for new resolver adapter. Keep DEC-020 support
    // loss/geometry gate campaign intact; no replay of 41 or CP112 37 checks.
    auto normalLease=normal.committedBound();auto nq=candidate(normalLease,normal.confirmedFrame(),11);
    check("setup normal old query",nq.status==S::GeometryOnly&&nq.batch&&nq.batch->candidates().size()==1);
    check("setup real seam cut",source.remove(1));
    auto p2=source.packet();auto next=source.runtime->bundle()->bound;
    check("setup successor receipt",bool(p2));
    auto b2=wire::encode(*p2),delta=Codec::encode(next,Kind::Delta);
    check("setup successor data",b2&&delta);
    auto ng=[&](const j::Root& r,const j::FeatureKey& k,const f::Run& d){return gate(normal,normalLease,r,k,d);};
    check("new authority before local geometry = GatePending",
          normal.receive(*b2,roster)==c::Receive::WaitingGeometry&&
          tr::validateGameplay(*nq.batch,0,normalLease->finalRoot,
              context(normalLease,tr::Mode::InAction,normal.confirmedFrame()),false,ng)==S::GatePending);
    auto v2=decode(*delta,normal.committedRoot(),false);
    check("setup successor CAS",v2.value&&normal.stage(v2.value,*b2,roster)==j::Code::Pending&&
          normal.pump(roster)==j::Code::Pending);
    auto local2=normal.committedBound();int called=0;
    auto successor=[&](const j::Root& r,const j::FeatureKey& k,const f::Run& d){++called;return gate(normal,local2,r,k,d);};
    check("removed feature = LostHandle before callback even while pending",
          tr::validateGameplay(*nq.batch,0,local2->finalRoot,
              context(local2,tr::Mode::InAction,normal.confirmedFrame()),false,successor)==S::LostHandle&&called==0);
    auto newq=candidate(local2,normal.confirmedFrame(),61);
    check("setup new distinct query",newq.status==S::GeometryOnly&&newq.batch&&newq.batch->candidates().size()==1);
    const auto newctx=context(local2,tr::Mode::Grounded,normal.confirmedFrame());
    check("old lease after CAS = OwnerRejected, not pending",
          tr::validateGameplay(*newq.batch,0,local2->finalRoot,newctx,true,ng)==S::OwnerRejected);
    check("setup successor alignment",normal.pump(roster)==j::Code::Ok&&normal.alignAuthority(*b2,roster));
    check("successor new exact query GeometryOnly",
          tr::validateGameplay(*newq.batch,0,local2->finalRoot,newctx,true,successor)==S::GeometryOnly);
    auto wrongRoster=roster;wrongRoster[1].generation++;
    auto rg=[&](const j::Root& r,const j::FeatureKey& k,const f::Run& d){return gate(replica,local,r,k,d,wrongRoster);};
    check("ready wrong roster actual owner rejection",validate(false,rg)==S::OwnerRejected);
    std::cout<<"C_DEC021_REVIEW "<<total<<"/"<<total<<" PASS; PortableMock; private post-admission binding fault NOT_EXERCISED; AST/UE NOT_RUN\n";
    return fail?1:0;
}catch(const std::exception& e){std::cerr<<"C_DEC021_REVIEW FAIL: "<<e.what()<<"\n";return 1;}}
