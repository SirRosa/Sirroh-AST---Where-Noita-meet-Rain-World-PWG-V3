// DEC-019: changed-risk test only. Uses the pinned D9 fixture and actual owner gates.
#include "fixture.h"
#include "Query.h"

namespace tr=pwg::field::traversal;
using Lease=std::shared_ptr<const terrain::ActiveBundle>;

// No reconstructed mapping or raw field owner in this bridge.
static tr::GateDecision hostGate(const terrain::JointRuntime& host,const Lease& lease,
                                 const j::Root& root,const j::FeatureKey& key,const f::Run& run){
    if(!host.healthy()||!lease||lease!=host.bundle()||!lease->bound||
       root!=lease->bound->finalRoot)return tr::GateDecision::Rejected;
    if(!host.interactive())return tr::GateDecision::Pending;
    const auto it=std::find_if(lease->features.begin(),lease->features.end(),
        [&](const auto& binding){return binding.feature==key&&tr::sameRun(binding.descriptor,run);});
    if(it==lease->features.end())return tr::GateDecision::Rejected;
    const auto native=host.support(key,lease);
    return native&&*native==it->key?tr::GateDecision::Ready:tr::GateDecision::Rejected;
}

// Current ReplicaDomain exposes readiness, immutable root/bound and exact
// receipt matching, but not a checked FeatureKey -> installed native support
// resolver. Do NOT infer a mapping from packet ordering, positions, or keys.
// A ready replica therefore still fails closed for traversal, not for motion.
static tr::GateDecision clientGate(c::ClientReplica& replica,const j::BoundLease& lease,
                                  const j::Root& root,const j::FeatureKey&,const f::Run&){
    if(!replica.healthy()||!root||!lease||lease!=replica.committedBound()||
       root!=replica.committedRoot()||root!=lease->finalRoot)return tr::GateDecision::Rejected;
    if(!replica.presentationReady()||!replica.npAuthorized()||!replica.interactive())
        return tr::GateDecision::Pending;
    if(!replica.gameplay(roster))return tr::GateDecision::Rejected;
    return tr::GateDecision::Rejected; // missing exact local owner/native support API
}

static tr::Context context(const j::BoundLease& lease,tr::Mode mode,uint64_t tick){
    const auto& id=lease->id.content;
    // 30/86 is the accepted conservative geometry-query profile, NOT the
    // portable D9 fixture capsule (30/80) or an actual mantle profile.
    return {id.request.fieldEpoch,id.request.domainEpoch,tick,id.job,id.origin,
        {tr::ProfileSource::J2PilotStandingCapsule,30,86,1},mode,1};
}
static tr::Result candidate(const j::BoundLease& lease,uint64_t tick,int64_t x2){
    tr::Request q;
    q.context=context(lease,tr::Mode::Grounded,tick);
    q.ability=tr::Ability::StandingSupport;
    q.area={x2,x2,6,6}; // top of the exact fixture floor z=3 cells
    q.owners={{0,0}};q.expiresAt=tick+30;
    return tr::query(lease->finalRoot,q);
}

int main(){
    try{
        using S=tr::Status;using G=tr::GateDecision;
        using Codec=f::a2::J3FieldCodec;using Kind=f::a2::j3wire::Kind;
        Fixture source;
        check("setup: actual pinned D9 JointRuntime fixture",source.init()&&source.step(60));
        const auto lease1=source.runtime->bundle();
        const auto initial=lease1->bound;
        const auto hctx=context(initial,tr::Mode::Grounded,source.w.tick());
        const auto hq=candidate(initial,source.w.tick(),11);
        check("host exact affected standing geometry candidate (not admission)",
              hq.status==S::GeometryOnly&&hq.batch&&hq.batch->candidates().size()==1);
        const auto& h=*hq.batch;
        const auto& hk=h.candidates()[0].key;
        const auto* hr=initial->finalRoot->resolve(h.candidates()[0].feature);
        check("host exact immutable run",hr!=nullptr);
        const auto native=source.runtime->support(hk,lease1);
        check("host actual owner and native binding",native&&source.runtime->authorityWorld()&&
              source.runtime->authorityWorld()->valid(*native));
        auto hg=[&](const j::Root& r,const j::FeatureKey& k,const f::Run& run){
            return hostGate(*source.runtime,lease1,r,k,run);
        };
        check("host gameplay validation GeometryOnly",tr::validateGameplay(h,0,initial->finalRoot,hctx,true,hg)==S::GeometryOnly);
        auto missing=hk;missing.start.x+=1;
        check("host missing exact owner binding rejected",!source.runtime->support(missing,lease1)&&
              hg(initial->finalRoot,missing,*hr)==G::Rejected);
        check("host wrong root rejected",hg({},hk,*hr)==G::Rejected);
        auto wrongRun=*hr;wrongRun.b.x+=1;
        check("host full descriptor mismatch rejected",hg(initial->finalRoot,hk,wrongRun)==G::Rejected);

        const auto p1=source.packet();check("setup: actual initial authority receipt",bool(p1));
        const auto b1=wire::encode(*p1);const auto snapshot=Codec::encode(initial,Kind::Snapshot);
        check("setup: existing wire and field snapshot codecs",b1&&snapshot);
        f::a2::j3wire::Identity identity{initial->finalRoot->config(),
            f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),
            1,9,{{0,0},1,2}};
        auto decode=[&](const std::vector<uint8_t>& data,j::Root local,bool full){
            Codec::Decoded result;
            std::thread worker([&]{result=Codec::decode(data,identity,local,full);});worker.join();return result;
        };
        const auto v1=decode(*snapshot,{},true);
        c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true);
        check("client no local geometry fails closed",clientGate(replica,{}, {},hk,*hr)==G::Rejected);
        check("setup: verified replica staged",v1.value&&replica.stage(v1.value,*b1,roster)==j::Code::Pending);
        check("client no committed root before CAS",!replica.committedRoot()&&!replica.interactive());
        check("setup: real replica CAS",replica.pump(roster)==j::Code::Pending);
        const auto local1=replica.committedBound();
        check("client independent local root",local1&&local1->finalRoot==replica.committedRoot()&&
              local1->finalRoot!=initial->finalRoot&&replica.matchesCommittedAuthority(*p1));
        const auto cq=candidate(local1,replica.confirmedFrame(),11);
        check("client local exact geometry candidate",cq.status==S::GeometryOnly&&cq.batch&&
              cq.batch->candidates().size()==1&&cq.batch->candidates()[0].key==hk);
        const auto& cb=*cq.batch;
        auto cg=[&](const j::Root& r,const j::FeatureKey& k,const f::Run& run){
            return clientGate(replica,local1,r,k,run);
        };
        const auto cctx=context(local1,tr::Mode::Grounded,replica.confirmedFrame());
        auto cin=cctx;cin.mode=tr::Mode::InAction;
        check("client CAS before presentation blocks start/progression",
              !replica.presentationReady()&&!replica.interactive()&&
              tr::validateGameplay(cb,0,local1->finalRoot,cctx,true,cg)==S::GatePending&&
              tr::validateGameplay(cb,0,local1->finalRoot,cin,false,cg)==S::GatePending&&
              !replica.advance({k(2),0,0,false},roster));
        check("client presentation alone cannot authorize NP",
              replica.pump(roster)==j::Code::Ok&&replica.presentationReady()&&
              !replica.npAuthorized()&&!replica.interactive()&&
              tr::validateGameplay(cb,0,local1->finalRoot,cin,false,cg)==S::GatePending);
        check("client actual portable alignment gate",
              replica.alignAuthority(*b1,roster)&&replica.npAuthorized()&&replica.interactive());
        check("client aligned but no checked exact support resolver: reject",
              tr::validateGameplay(cb,0,local1->finalRoot,cctx,true,cg)==S::OwnerRejected&&
              tr::validateGameplay(cb,0,local1->finalRoot,cin,false,cg)==S::OwnerRejected);
        check("client rejects host root despite matching canonical geometry",cg(initial->finalRoot,hk,*hr)==G::Rejected);

        // Real two-owner cut in the existing authority. Check only traversal
        // consequences, not the previously accepted motion/terrain campaign.
        check("setup: real authoritative seam removal",source.remove(1));
        const auto lease2=source.runtime->bundle();const auto next=lease2->bound;
        check("authority records exact invalidation",next->id.content.nextTx==initial->id.content.nextTx+1&&
              std::count(next->source->invalidated.begin(),next->source->invalidated.end(),hk)==1);
        check("old exact native support retired",!source.runtime->support(hk,lease1)&&
              !source.runtime->support(hk,lease2)&&!source.runtime->authorityWorld()->valid(*native));
        check("stale lease callback rejected",hg(initial->finalRoot,hk,*hr)==G::Rejected);
        int hostGateCalls=0;
        auto hg2=[&](const j::Root& r,const j::FeatureKey& k,const f::Run& run){
            ++hostGateCalls;return hostGate(*source.runtime,lease2,r,k,run);
        };
        check("host in-action lost handle precedes gate, no rebind",
              tr::validateGameplay(h,0,next->finalRoot,
                 context(next,tr::Mode::InAction,source.w.tick()),false,hg2)==S::LostHandle&&hostGateCalls==0);
        const auto hole=candidate(next,source.w.tick(),11);
        check("removed footprint has no new candidate",hole.status==S::GeometryOnly&&hole.batch&&hole.batch->candidates().empty());

        const auto p2=source.packet();check("setup: successor authority receipt",bool(p2));
        const auto b2=wire::encode(*p2);const auto delta=Codec::encode(next,Kind::Delta);
        check("setup: successor encoded",b2&&delta);
        const auto receive=replica.receive(*b2,roster);
        check("client receives successor before geometry: blocks continuation",
              receive==c::Receive::WaitingGeometry&&replica.committedRoot()==local1->finalRoot&&
              !replica.interactive()&&!replica.advance({k(2),0,0,false},roster)&&
              tr::validateGameplay(cb,0,local1->finalRoot,cin,false,cg)==S::GatePending);
        const auto v2=decode(*delta,replica.committedRoot(),false);
        check("setup: verified successor staging",v2.value&&replica.stage(v2.value,*b2,roster)==j::Code::Pending);
        check("staged client blocks old traversal",tr::validateGameplay(cb,0,local1->finalRoot,cin,false,cg)==S::GatePending);
        check("setup: successor local CAS",replica.pump(roster)==j::Code::Pending);
        const auto local2=replica.committedBound();
        check("client committed exact successor",local2&&local2->finalRoot==replica.committedRoot()&&
              replica.matchesCommittedAuthority(*p2)&&local2->id==next->id);
        int clientGateCalls=0;
        auto cg2=[&](const j::Root& r,const j::FeatureKey& k,const f::Run& run){
            ++clientGateCalls;return clientGate(replica,local2,r,k,run);
        };
        check("client old handle loss precedes pending presentation",
              tr::validateGameplay(cb,0,local2->finalRoot,
              context(local2,tr::Mode::InAction,replica.confirmedFrame()),false,cg2)==S::LostHandle&&clientGateCalls==0);
        check("client stale bound rejected",cg(local1->finalRoot,hk,*hr)==G::Rejected);
        const auto newq=candidate(local2,replica.confirmedFrame(),61);
        check("client unaffected new geometry candidate",newq.status==S::GeometryOnly&&newq.batch&&
              newq.batch->candidates().size()==1);
        const auto nc=context(local2,tr::Mode::Grounded,replica.confirmedFrame());
        auto ni=nc;ni.mode=tr::Mode::InAction;
        check("new client geometry cannot progress before presentation",
              tr::validateGameplay(*newq.batch,0,local2->finalRoot,nc,true,cg2)==S::GatePending&&
              tr::validateGameplay(*newq.batch,0,local2->finalRoot,ni,false,cg2)==S::GatePending);
        check("new client presentation alone still cannot progress",
              replica.pump(roster)==j::Code::Ok&&replica.presentationReady()&&!replica.npAuthorized()&&
              tr::validateGameplay(*newq.batch,0,local2->finalRoot,ni,false,cg2)==S::GatePending&&
              !replica.advance({k(2),0,0,false},roster));
        check("old authority cannot align new geometry",!replica.alignAuthority(*b1,roster)&&!replica.npAuthorized());
        check("actual successor NP alignment still fails closed for traversal",
              replica.alignAuthority(*b2,roster)&&replica.interactive()&&
              tr::validateGameplay(*newq.batch,0,local2->finalRoot,nc,true,cg2)==S::OwnerRejected&&
              tr::validateGameplay(*newq.batch,0,local2->finalRoot,ni,false,cg2)==S::OwnerRejected);
        std::cout<<"GATE_PROBE "<<total<<"/"<<total<<" PASS; render=PortableMock; client resolver=ABSENT_FAIL_CLOSED; AST=NOT_RUN\n";
        return fail?1:0;
    }catch(const std::exception& e){std::cerr<<"GATE_PROBE FAIL: "<<e.what()<<"\n";return 1;}
}
