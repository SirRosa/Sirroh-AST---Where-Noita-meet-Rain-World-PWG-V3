#include "J3ClientDomain32.h"
#include "J3RemovalAuthority32.h"
#include "J3FieldFraming32.h"
#include "J3ReplicaDomain32.h"
#include "JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include <iostream>
#include <functional>
#include <thread>
#include <stdexcept>
#include <iomanip>
using namespace d32;
namespace j=pwg::j1;namespace f=pwg::field;namespace c=terrain::j3;
using R=f::a2::J1RenderOwner;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<std::endl;if(!pass)throw std::runtime_error(label);}
static Key k(uint64_t id){return {9,id};}
static c::Roster roster={c::Participant{256,1,k(1),30,80,80},c::Participant{257,1,k(2),30,80,80}};
struct Mock final:R::Backend{
    struct B final:R::Batch{};
    uint64_t frame=0;
    bool failUpload=false,failVisibility=false;
    j::RenderEvidence evidence()const noexcept override{return j::RenderEvidence::PortableMock;}
    R::Build buildHidden(const j::ContentLease&)override{return {j::Code::Ok,std::make_unique<B>()};}
    j::Code pollUpload(R::Batch&)override{return failUpload?j::Code::Invalid:j::Code::Ok;}
    j::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& submitted)override{submitted=++frame;return j::Code::Ok;}
    j::Code pollVisibility(R::Batch&)override{return failVisibility?j::Code::Invalid:j::Code::Ok;}
    j::Code beginRetire(R::Batch&)override{return j::Code::Ok;}
    j::Code pollRetired(R::Batch&)override{return j::Code::Ok;}
};
// Two separately constructed canonical fields and independent solver instances
// in the portable test. Mirror reconstructs via existing J1 API, NOT via a
// claimed network decoder. Actual UE transport and rendered proof are pending.
struct Fixture {
    World w{9,4,8*1024*1024,61};
    std::unique_ptr<Session> session;std::unique_ptr<Coordinator> clock;
    f::a2::J1FieldOwner* owner=nullptr;
    std::function<void()> pending;
    std::unique_ptr<terrain::JointRuntime> runtime;
    std::vector<Event> ev;
    bool drain(){if(!pending)return false;auto job=std::move(pending);pending={};std::thread worker(std::move(job));worker.join();return true;}
    bool present(){
        for(int i=0;i<8&&!runtime->interactive();++i)runtime->pump();
        return runtime->healthy()&&runtime->interactive();
    }
    bool init(){
        f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
        auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
        if(!reg)return false;
        auto chunks=f::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
        auto dispatch=[&](std::function<void()> job){if(pending)return false;pending=std::move(job);return true;};
        auto own=f::a2::J1FieldOwner::create(cfg,reg,std::move(chunks),1,dispatch,true);
        if(!own||!w.capsule(k(1),{0,160},30,80,80)||!w.capsule(k(2),{400,160},30,80,80)||
           !w.setPawn(k(1))||!w.setPawn(k(2)))return false;
        owner=own.get();auto root=owner->diagnosticRoot();
        session=std::make_unique<Session>(w,9,std::vector<Key>{k(1),k(2)});
        clock=std::make_unique<Coordinator>(*session,9,500);
        runtime=std::make_unique<terrain::JointRuntime>(std::move(own),std::make_unique<R>(std::make_unique<Mock>()),root,
            [](const j::ContentView& x){return terrain::digest::validateContent(x);});
        if(!runtime->begin(9,1,{{0,0},1,2})||!drain()||runtime->pump()!=j::Code::Ok||!runtime->attach(*clock))return false;
        auto first=runtime->step(clock->nextNative(),ev);
        return first.committed&&first.stepped&&present();
    }
    bool step(int n){for(int i=0;i<n;++i)if(!runtime->step(clock->nextNative(),ev).stepped)return false;return true;}
    topology::Registry registry(){
        topology::Registry r;r.bodies={k(1),k(2)};
        const auto& used=clock->lastUsed();if(used.size()!=2)return {};
        for(size_t i=0;i<2;++i)r.members.push_back({256+i,1,used[i].input.pawn,0,used[i].input,0});
        return r;
    }
    std::optional<wire::Packet> packet(uint64_t recipient=257){return runtime->capture(registry(),recipient);}
    c::InstalledField installed(c::FieldInstall kind){
        auto b=runtime->bundle();auto lease=b?b->bound:j::BoundLease{};
        return {c::GeometryClosure::deriveVerified(lease),owner->diagnosticRoot(),runtime->interactive()?lease:j::BoundLease{},kind};
    }
    bool remove(uint64_t req){
        auto root=owner->diagnosticRoot();j::Request q;
        q.key={17,1,9,req};q.authorityPlayer=256;q.intentTick=w.tick();q.baseTransaction=root->transaction();
        const uint16_t half=req==1?20:21;
        const uint16_t left=uint16_t(128-half),right=uint16_t(half-1);
        for(uint16_t i=left;i<(req==1?128:left+1);++i)q.cells.push_back({{{-1,0},i,2},root->chunks().at({-1,0})->stamp(),7});
        for(uint16_t i=(req==1?0:right);i<=right;++i)q.cells.push_back({{{0,0},i,2},root->chunks().at({0,0})->stamp(),42});
        if(runtime->submit(q).code!=j::Code::Pending||!drain()||runtime->pump()!=j::Code::Ok)return false;
        auto done=runtime->step(clock->nextNative(),ev);
        return done.committed&&done.stepped&&present();
    }
};
int run(){
    Fixture server,mirror;
    if(!server.init()){std::cerr<<"FAIL server init\n";return 2;}
    if(!mirror.init()){std::cerr<<"FAIL independent mirror init\n";return 2;}
    if(!server.step(60)||!mirror.step(60)){std::cerr<<"FAIL fixture step\n";return 2;}
    auto p1=server.packet();auto q1=mirror.installed(c::FieldInstall::Snapshot);
    if(!p1||!q1.coherent()){std::cerr<<"FAIL initial closure packet="<<bool(p1)<<" coherent="<<q1.coherent()<<"\n";return 3;}
    auto b1=wire::encode(*p1);if(!b1)return 4;
    check("independent local field root and canonical geometry",server.owner->diagnosticRoot()!=q1.committedRoot&&q1.closure->matches(*p1));
    for(const auto& body:p1->seed.bodies)std::cout<<"CAPSULE_DESCRIPTOR key="<<body.key.id<<" radius="<<std::setprecision(10)<<body.half.x<<" half="<<body.half.z<<" mass="<<body.mass<<std::endl;
    check("independently admitted AST descriptors match actual capsule floats",c::matchesRoster(p1->seed,roster,257));
    auto wrongShape=roster;wrongShape[1].radius+=1.f;
    check("materially wrong capsule descriptor rejected",!c::matchesRoster(p1->seed,wrongShape,257));
    auto wrongRecipient=server.packet(256);auto badRecipient=wrongRecipient?wire::encode(*wrongRecipient):std::nullopt;
    c::ClientDomain client(257),gapClient(257),bad(257);
    check("wrong recipient rejected before prediction",badRecipient&&bad.receive(*badRecipient,roster,q1)==c::Receive::Rejected&&!bad.ready());
    auto partial=*b1;partial.pop_back();
    auto wrongVersion=*b1;wrongVersion[4]^=1;
    check("partial and version mismatch rejected",bad.receive(partial,roster,q1)==c::Receive::Rejected&&bad.receive(wrongVersion,roster,q1)==c::Receive::Rejected);
    auto forged=*p1;forged.seed.segments.front().a.x+=1;
    auto forgedBytes=wire::encode(forged);
    check("digest copied onto altered geometry cannot authorize it",!q1.closure->matches(forged)&&(!forgedBytes||bad.receive(*forgedBytes,roster,q1)==c::Receive::NeedSnapshot)&&!bad.ready());
    c::Roster wrong=roster;wrong[1].generation=2;
    check("mismatched actual roster generation rejected",client.receive(*b1,wrong,q1)==c::Receive::Rejected&&!client.ready());
    check("missing initial field requires full snapshot",client.receive(*b1,roster,{})==c::Receive::NeedSnapshot&&!client.advance({k(2),0,0,false},roster,q1));
    auto deltaOnly=q1;deltaOnly.kind=c::FieldInstall::Delta;
    check("initial delta cannot stand in for full snapshot",client.receive(*b1,roster,deltaOnly)==c::Receive::NeedSnapshot&&!client.ready());
    check("exact snapshot and two capsules install",client.receive(*b1,roster,q1)==c::Receive::Reseeded&&client.ready()&&client.frames()==1);
    check("exact duplicate is idempotent",client.receive(*b1,roster,q1)==c::Receive::Duplicate&&client.frames()==1);
    check("second recipient-specific client initial gate",gapClient.receive(*b1,roster,q1)==c::Receive::Reseeded);
    bool steps=true;for(int i=0;i<6;++i)steps&=client.advance({k(2),0,0,false},roster,q1);
    check("one persistent domain advances and records history",steps&&client.frames()==7&&client.receipt()->frame==p1->seed.frame+6);
    auto futureFrame=client.receipt()->frame;
    check("local rollback uses exact active geometry only",client.restoreLocal(futureFrame-3,p1->geometry,roster,q1)&&client.receipt()->frame==futureFrame-3);
    check("old support actually exists before removal",server.w.ground(k(1)).support.id!=0);
    const auto oldSupport=server.w.ground(k(1)).support;
    auto oldPeer=server.w.pose(k(2)).p.z;
    if(!server.remove(1)){std::cerr<<"FAIL server removal1\n";return 5;}
    auto p2=server.packet();if(!p2)return 6;auto b2=wire::encode(*p2);if(!b2)return 7;
    check("server successor contains actual changed geometry",p2->geometry.transaction==2&&p2->seed.geometryRevision==2&&p2->geometry.activationTick==server.w.tick());
    check("receipt ahead of local field stops prediction",client.receive(*b2,roster,q1)==c::Receive::WaitingGeometry&&!client.ready()&&!client.advance({k(2),0,0,false},roster,q1));
    check("stale receipt cannot reopen blocked history",client.receive(*b1,roster,q1)==c::Receive::Rejected&&!client.ready());
    if(!mirror.remove(1)){std::cerr<<"FAIL mirror removal1\n";return 8;}auto q2=mirror.installed(c::FieldInstall::Delta);
    check("independent successor field matches authority geometry",q2.coherent()&&q2.closure->matches(*p2));
    auto notRendered=q2;notRendered.observedRender={};
    check("new root without matching presentation is withheld",client.receive(*b2,roster,notRendered)==c::Receive::WaitingGeometry&&!client.ready());
    auto wrongRoot=q2;wrongRoot.committedRoot=q1.committedRoot;
    check("old published root cannot authorize new collision",client.receive(*b2,roster,wrongRoot)==c::Receive::WaitingGeometry&&!client.ready());
    check("exact successor replaces prediction history",client.receive(*b2,roster,q2)==c::Receive::Reseeded&&client.frames()==1&&client.ready());
    check("retired support and old history denied",!server.w.valid(oldSupport)&&client.ground(k(1),roster,q2).support!=oldSupport&&
          !client.restoreLocal(p1->seed.frame,p1->geometry,roster,q2));
    bool ok=true;for(int i=0;i<20;++i)ok&=client.advance({k(2),0,0,false},roster,q2);
    auto after=client.receipt();
    check("client reconstructed Box2D fall with unaffected peer",ok&&after&&after->bodies[0].pose.p.z<70&&std::abs(after->bodies[1].pose.p.z-oldPeer)<2);
    auto staleEpoch=*p2;staleEpoch.geometry.fieldEpoch=2;
    auto stale=wire::encode(staleEpoch);
    check("wrong field epoch rejected without changing active client",stale&&client.receive(*stale,roster,q2)==c::Receive::Rejected&&client.ready());
    if(!server.remove(2)||!mirror.remove(2)){std::cerr<<"FAIL removal2\n";return 9;}
    auto p3=server.packet();auto q3=mirror.installed(c::FieldInstall::Delta);if(!p3||!q3.coherent())return 10;
    auto b3=wire::encode(*p3);if(!b3)return 11;
    check("geometry transaction gap requires explicit snapshot",gapClient.receive(*b3,roster,q3)==c::Receive::NeedSnapshot&&!gapClient.ready());
    q3.kind=c::FieldInstall::Snapshot;
    check("explicit independently verified full resync installs newest geometry",gapClient.receive(*b3,roster,q3)==c::Receive::Reseeded&&gapClient.frames()==1);
    check("old revision cannot reopen after resync",gapClient.receive(*b2,roster,q3)==c::Receive::Rejected&&gapClient.ready());
    // Changed-risk tests: live lease on every use, bounded lead and exact
    // retained history, no same-generation identity changes.
    c::ClientDomain bounded(257),cutover(257),membership(257),corrected(257);
    check("changed-risk setup independent current geometry",
        bounded.receive(*b3,roster,q3)==c::Receive::Reseeded&&
        cutover.receive(*b1,roster,q1)==c::Receive::Reseeded&&
        membership.receive(*b3,roster,q3)==c::Receive::Reseeded&&
        corrected.receive(*b3,roster,q3)==c::Receive::Reseeded);
    bool lead=true;for(uint64_t i=0;i<c::ClientDomain::maxLead();++i)
        lead&=bounded.advance({k(2),0,0,false},roster,q3);
    check("bounded lead stops at thirty and preserves exact frame",lead&&
        bounded.receipt()->frame==p3->seed.frame+c::ClientDomain::maxLead()&&
        !bounded.advance({k(2),0,0,false},roster,q3)&&
        bounded.receipt()->frame==p3->seed.frame+c::ClientDomain::maxLead());
    check("duplicate authority cannot extend speculative lead",
        bounded.receive(*b3,roster,q3)==c::Receive::Duplicate&&
        !bounded.advance({k(2),0,0,false},roster,q3));
    check("local published revision ahead of network closes gameplay immediately",
        !cutover.gameplay(roster,q2)&&!cutover.advance({k(2),0,0,false},roster,q2)&&
        !cutover.restoreLocal(p1->seed.frame,p1->geometry,roster,q2)&&
        !cutover.ground(k(1),roster,q2).support.id);
    check("old lease and duplicate cannot reopen observed cutover",
        !cutover.advance({k(2),0,0,false},roster,q1)&&
        cutover.receive(*b1,roster,q1)==c::Receive::WaitingGeometry);
    check("actual successor reopens only with matching local field",
        cutover.receive(*b2,roster,q2)==c::Receive::Reseeded&&cutover.gameplay(roster,q2));
    auto missingRender=q3;missingRender.observedRender={};
    check("loss of current render receipt closes predicted step",
        !bounded.advance({k(2),0,0,false},roster,missingRender)&&!bounded.ready());
    auto changedRoster=roster;changedRoster[1].generation++;
    check("trusted membership change seals old client domain",
        !membership.advance({k(2),0,0,false},changedRoster,q3)&&
        membership.receive(*b3,roster,q3)==c::Receive::Rejected&&!membership.ready());
    check("explicit lifecycle reset permits fresh snapshot", (membership.reset(),
        membership.receive(*b3,roster,q3)==c::Receive::Reseeded));
    // Exact match oracle deliberately derived from local retained state;
    // tests reconciliation mechanics only, not a received native authority.
    check("predicted exact history prepared",corrected.advance({k(2),0,0,false},roster,q3));
    auto exact=wire::encode({p3->geometry,*corrected.receipt()});
    check("predicted history advanced beyond exact oracle",exact&&corrected.advance({k(2),0,0,false},roster,q3));
    check("matching authority oracle restores retained exact snapshot",
        corrected.receive(*exact,roster,q3)==c::Receive::Restored&&corrected.receipt()->frame==p3->seed.frame+1);
    // Actual portable authority advances independently; unequal command
    // ledger/pose may require approximate reseed, never fabricated match.
    if(!server.step(3))return 12;
    auto catchup=server.packet();auto catchBytes=catchup?wire::encode(*catchup):std::nullopt;
    check("fresh authority after hold reopens bounded domain",catchBytes&&
        bounded.receive(*catchBytes,roster,q3)==c::Receive::Reseeded&&
        bounded.receipt()->frame==catchup->seed.frame&&bounded.advance({k(2),0,0,false},roster,q3));
    Fixture authority;
    check("removal authority actual native two-member fixture",authority.init()&&authority.step(60));
    c::RemovalAuthority gate(*authority.runtime,roster,2,1,20);
    const c::RemovalIdentity remote{256,1,k(1)},peer{257,1,k(2)},unbound{256,2,k(1)};
    auto intent=c::RemovalIntent{17,1,9,1,authority.w.tick(),1};
    auto submit=[&](const c::RemovalIdentity& who,const c::RemovalIntent& req){return gate.submit(who,req,authority.registry());};
    using RS=c::RemovalStatus;
    auto original=authority.owner->diagnosticRoot();
    auto oldKey=authority.w.ground(k(1)).support;
    auto oldZ=authority.w.pose(k(1)).p.z,peerZ=authority.w.pose(k(2)).p.z;
    check("no client self-asserted or stale identity admitted",submit(unbound,intent).status==RS::Denied&&authority.owner->diagnosticRoot()==original);
    auto wrongEpoch=intent;wrongEpoch.domainEpoch++;
    auto future=intent;future.clientTick++;
    auto ancient=intent;ancient.clientTick-=31;
    auto wrongBase=intent;wrongBase.baseTx++;
    check("wrong epoch base future and expired intent denied",submit(remote,wrongEpoch).status==RS::Stale&&
        submit(remote,future).status==RS::Stale&&submit(remote,ancient).status==RS::Stale&&submit(remote,wrongBase).status==RS::Stale);
    check("authenticated peer outside removal reach denied",submit(peer,intent).status==RS::Denied&&!authority.runtime->busy());
    auto accepted=submit(remote,intent);
    check("authenticated remote member admitted once without client cells",accepted.status==RS::Pending&&accepted.request==1&&authority.runtime->busy()&&authority.owner->diagnosticRoot()==original);
    check("exact retransmission does not dispatch another operation",submit(remote,intent).status==RS::Pending&&submit(remote,intent).request==accepted.request);
    auto conflict=intent;conflict.clientTick--;
    auto next=intent;next.nonce++;
    check("conflicting duplicate and cooldown denied",submit(remote,conflict).status==RS::Conflict&&submit(remote,next).status==RS::Cooldown);
    check("concurrent peer intent bounded to one pending request",submit(peer,intent).status==RS::Busy);
    check("server worker prepares exact canonical edit",authority.drain()&&authority.runtime->pump()==j::Code::Ok);
    auto activation=authority.w.tick()+1;
    auto commit=authority.runtime->step(authority.clock->nextNative(),authority.ev);
    check("single canonical commit at N+1",commit.committed&&commit.stepped&&authority.present()&&authority.owner->diagnosticRoot()->transaction()==2&&authority.owner->diagnosticRoot()->tick()==activation);
    auto reply=submit(remote,intent);
    check("committed retransmission returns exact original activation",reply.status==RS::Committed&&reply.request==1&&reply.committed&&reply.committed->activationTick==activation);
    auto finalRoot=authority.owner->diagnosticRoot();
    size_t removed=0;bool exactCells=true;
    for(const auto& [key,chunk]:original->chunks())for(uint16_t z=0;z<128;++z)for(uint16_t x=0;x<128;++x){
        bool expected=key.z==0&&z==2&&((key.x==-1&&x>=108)||(key.x==0&&x<20));
        auto old=chunk->at(x,z),now=finalRoot->chunks().at(key)->at(x,z);
        removed+=old!=now;
        exactCells&=expected?(old!=0&&now==0):(old==now);
    }
    check("server removes exactly forty canonical cells across two owners",exactCells&&removed==40&&!authority.w.valid(oldKey));
    check("actual authorized removal falls only affected capsule",authority.step(20)&&authority.w.pose(k(1)).p.z<oldZ-30&&std::abs(authority.w.pose(k(2)).p.z-peerZ)<2);
    check("replayed committed nonce after elapsed ticks stays idempotent",submit(remote,intent).status==RS::Committed&&authority.owner->diagnosticRoot()==finalRoot&&!authority.runtime->busy());
    // New staged closure cannot be used before the actual owner commit
    // and display; this test exercises the D-only preallocation path.
    c::ClientDomain beforeCas(257);
    auto staged=beforeCas.prepareCutover(*b1,roster,q1.closure,c::FieldInstall::Snapshot);
    check("replacement physics preallocated but unavailable before CAS",staged&&!staged->ready()&&
        !staged->gameplay(roster,q1)&&!staged->advance({k(2),0,0,false},roster,q1));
    check("staged replacement cannot open without exact local root/display",!staged->openCutover(roster,{}));
    check("exact local owner view opens preallocated domain",staged->openCutover(roster,q1)&&staged->gameplay(roster,q1));
    auto newer=staged->prepareCutover(*b2,roster,q2.closure,c::FieldInstall::Delta);
    check("pre-CAS next revision seals old and staged gameplay",newer&&!staged->ready()&&!newer->ready());
    check("new staged revision cannot open against old root",!newer->openCutover(roster,q1));
    check("new staged revision opens only after exact owner view",newer->openCutover(roster,q2)&&newer->frames()==1);
    check("staged full gap requires snapshot",!staged->prepareCutover(*b3,roster,q3.closure,c::FieldInstall::Delta));
    // Bounded framing uses full payload bytes with independently checked digest.
    c::TransferId tid{17,1,9,257,1,1,1};
    std::vector<uint8_t> payload(c::PartMax*2+37);
    for(size_t i=0;i<payload.size();++i)payload[i]=uint8_t(i*17+3);
    std::vector<std::pair<c::PartHeader,std::vector<uint8_t>>> parts;
    check("frame payload into exact bounded parts",c::emitField(tid,payload,[&](auto h,auto b){
        parts.push_back({h,{b.begin(),b.end()}});return true;})&&parts.size()==3);
    c::FieldAssembler assembly(tid);
    using PS=c::PartStatus;
    auto push=[&](size_t i){return assembly.accept(parts[i].first,parts[i].second);};
    auto alien=parts[0].first;alien.id.player++;
    auto oversized=parts[0].first;oversized.total=c::FieldMax+1;
    check("reject foreign recipient and excessive sizes before allocation",
        assembly.accept(alien,parts[0].second)==PS::Rejected&&
        assembly.accept(oversized,parts[0].second)==PS::Rejected);
    check("out-of-order and duplicate parts remain pending",push(2)==PS::Pending&&push(0)==PS::Pending&&push(0)==PS::Duplicate&&!assembly.take());
    auto futurePart=parts[1].first;futurePart.id.serial++;
    check("no second concurrent generation allocated",assembly.accept(futurePart,parts[1].second)==PS::Busy);
    check("full exact reassembly validates digest",push(1)==PS::Complete&&assembly.take()==std::optional<std::vector<uint8_t>>(payload));
    check("consumed generation cannot be replayed",push(0)==PS::Stale);
    c::FieldAssembler conflictAssembly(tid);
    auto corrupt=parts[0].second;corrupt[1]^=1;
    check("conflicting duplicate discards generation",
        conflictAssembly.accept(parts[0].first,parts[0].second)==PS::Pending&&
        conflictAssembly.accept(parts[0].first,corrupt)==PS::Conflict&&!conflictAssembly.take());
    c::FieldAssembler digestAssembly(tid);
    check("corrupted payload fails final digest",
        digestAssembly.accept(parts[0].first,corrupt)==PS::Pending&&
        digestAssembly.accept(parts[1].first,parts[1].second)==PS::Pending&&
        digestAssembly.accept(parts[2].first,parts[2].second)==PS::Conflict&&!digestAssembly.take());
    c::FieldAssembler timed(tid);auto time=std::chrono::steady_clock::now();
    check("partial generation expires and cannot be revived",
        timed.accept(parts[0].first,parts[0].second,time)==PS::Pending&&
        timed.expire(time+std::chrono::seconds(11))&&
        timed.accept(parts[1].first,parts[1].second,time+std::chrono::seconds(11))==PS::Stale);
    // Real A codec -> byte framing -> worker decode -> D5 native staged
    // replacement -> A single-store CAS and exact local render identity.
    namespace FA=pwg::field::a2;
    using Codec=FA::J3FieldCodec;using Kind=FA::j3wire::Kind;
    Fixture source;
    check("combined actual authority fixture",source.init()&&source.step(60));
    auto initial=source.runtime->bundle()->bound;
    auto firstPacket=source.packet();auto firstBytes=firstPacket?wire::encode(*firstPacket):std::nullopt;
    auto snap=Codec::encode(initial,Kind::Snapshot);
    FA::j3wire::Identity identity{initial->finalRoot->config(),
        f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),
        1,9,{{0,0},1,2}};
    auto backend=std::make_unique<Mock>();auto* backendPtr=backend.get();
    auto render=std::make_unique<R>(std::move(backend));
    c::ClientReplica replica(257,std::move(render),true);
    auto decodeWorker=[&](const std::vector<uint8_t>& data,j::Root local,bool full){
        Codec::Decoded result;
        std::thread worker([&]{result=Codec::decode(data,identity,local,full);});worker.join();return result;
    };
    c::FieldAssembler combinedAssembler(tid);
    check("actual authoritative field snapshot fragments reassemble",snap&&c::emitField(tid,*snap,[&](auto h,auto b){
        auto status=combinedAssembler.accept(h,b);return status==PS::Pending||status==PS::Complete;})&&combinedAssembler.take()==snap);
    auto v1=decodeWorker(*snap,{},true);
    check("A independently decodes actual authority field",v1.value&&v1.value->bound()->id==initial->id&&v1.value->bound()->finalRoot!=initial->finalRoot);
    check("real replica staging keeps unadmitted root and domain hidden",firstBytes&&replica.stage(v1.value,*firstBytes,roster)==j::Code::Pending&&!replica.committedRoot()&&!replica.gameplay(roster));
    check("actual first coordinated CAS publishes but still holds gameplay",replica.pump(roster)==j::Code::Pending&&replica.committedRoot()==v1.value->bound()->finalRoot&&!replica.gameplay(roster));
    check("matching mock presentation opens exact local closure",replica.pump(roster)==j::Code::Ok&&replica.interactive()&&replica.gameplay(roster));
    check("current exact payload replay classified without a second CAS",replica.inspectField(*snap)==j::Code::DuplicateCommitted);
    auto altered=*snap;altered.back()^=1;
    check("conflicting same transaction payload rejected",replica.inspectField(altered)==j::Code::Conflict);
    auto local1=replica.committedRoot();
    check("combined authority executes real deletion",source.remove(1));
    auto second=source.runtime->bundle()->bound;auto secondPacket=source.packet();
    auto secondBytes=secondPacket?wire::encode(*secondPacket):std::nullopt;
    auto actualDelta=Codec::encode(second,Kind::Delta);
    check("actual delta encodes successor",actualDelta&&secondBytes&&replica.inspectField(*actualDelta)==j::Code::Ok);
    auto v2=decodeWorker(*actualDelta,local1,false);
    check("decoded delta uses real previous client root",v2.value&&v2.value->expectedLocal()==local1&&v2.value->bound()->id==second->id);
    auto wrongPacket=*secondPacket;wrongPacket.seed.segments.front().a.x+=1;
    auto wrongBytes=wire::encode(wrongPacket);
    check("bad topology cannot publish verified field",(!wrongBytes||replica.stage(v2.value,*wrongBytes,roster)==j::Code::Stale)&&replica.committedRoot()==local1);
    check("actual replica delta stages without changing root",replica.stage(v2.value,*secondBytes,roster)==j::Code::Pending&&replica.committedRoot()==local1&&!replica.gameplay(roster));
    check("second actual CAS and presentation",replica.pump(roster)==j::Code::Pending&&replica.committedRoot()==v2.value->bound()->finalRoot&&!replica.gameplay(roster)&&replica.pump(roster)==j::Code::Ok&&replica.interactive());
    check("actual combined prediction advances on independently decoded geometry",replica.advance({k(2),0,0,false},roster)&&replica.gameplay(roster)->geometryRevision==2);
    auto local2=replica.committedRoot();
    // Fresh late replica receives an edited snapshot using authentic prior
    // occupancy, never an invented tx0, and a per-recipient packet.
    auto lateSnapshot=Codec::encode(second,Kind::Snapshot);
    auto lateVerified=lateSnapshot?decodeWorker(*lateSnapshot,{},true):Codec::Decoded{};
    auto lateR=std::make_unique<R>(std::make_unique<Mock>());
    c::ClientReplica late(257,std::move(lateR),true);
    check("edited late snapshot retains authentic prior transaction",
        lateVerified.value&&lateVerified.value->bound()->source->base->transaction()==1&&
        late.stage(lateVerified.value,*secondBytes,roster)==j::Code::Pending&&
        late.pump(roster)==j::Code::Pending&&late.pump(roster)==j::Code::Ok&&late.interactive()&&
        late.committedRoot()->transaction()==2&&late.committedRoot()!=local2);
    // Real failure before CAS retains canonical root and old presentation.
    auto gapBackend=std::make_unique<Mock>();auto* gapBackendPtr=gapBackend.get();
    c::ClientReplica gapReplica(257,std::make_unique<R>(std::move(gapBackend)),true);
    auto gapV1=decodeWorker(*snap,{},true);
    check("gap replica independently installs first snapshot",
        gapV1.value&&gapReplica.stage(gapV1.value,*firstBytes,roster)==j::Code::Pending&&gapReplica.pump(roster)==j::Code::Pending&&gapReplica.pump(roster)==j::Code::Ok);
    // Do not share a canonical root between owning clients: decode a new
    // initial lease for each later test, and verify exact expected local base.
    auto gapLocal=gapReplica.committedRoot();
    auto gapV2=decodeWorker(*actualDelta,gapLocal,false);
    gapBackendPtr->failUpload=true;
    check("renderer upload failure aborts before actual CAS",
        gapV2.value&&gapReplica.stage(gapV2.value,*secondBytes,roster)==j::Code::Pending&&
        gapReplica.pump(roster)==j::Code::Invalid&&gapReplica.committedRoot()==gapLocal&&!gapReplica.gameplay(roster));
    gapBackendPtr->failUpload=false;
    check("discarded renderer retirement completes",gapReplica.pump(roster)==j::Code::Ok);
    check("authority commits third revision",source.remove(2));
    auto third=source.runtime->bundle()->bound;auto thirdPacket=source.packet();auto thirdBytes=thirdPacket?wire::encode(*thirdPacket):std::nullopt;
    auto thirdDelta=Codec::encode(third,Kind::Delta);auto thirdSnapshot=Codec::encode(third,Kind::Snapshot);
    check("real delta cannot bridge missing field revision",thirdDelta&&thirdSnapshot&&thirdBytes&&
        decodeWorker(*thirdDelta,gapLocal,false).status==FA::j3wire::Status::NeedSnapshot);
    auto gapV3=decodeWorker(*thirdSnapshot,gapLocal,true);
    check("actual resync prior proof differs from local CAS base",gapV3.value&&gapV3.value->expectedLocal()==gapLocal&&
        gapV3.value->bound()->source->base!=gapLocal&&gapV3.value->bound()->source->base->transaction()==2);
    check("gap resync uses real current local CAS base",gapReplica.stage(gapV3.value,*thirdBytes,roster)==j::Code::Pending&&
        gapReplica.committedRoot()==gapLocal&&gapReplica.pump(roster)==j::Code::Pending&&
        gapReplica.committedRoot()->transaction()==3&&!gapReplica.gameplay(roster)&&
        gapReplica.pump(roster)==j::Code::Ok&&gapReplica.interactive());
    auto v3=decodeWorker(*thirdDelta,local2,false);
    backendPtr->failVisibility=true;
    check("post-CAS visibility failure closes rather than rolls back",v3.value&&
        replica.stage(v3.value,*thirdBytes,roster)==j::Code::Pending&&replica.pump(roster)==j::Code::Pending&&
        replica.committedRoot()->transaction()==3&&replica.pump(roster)==j::Code::Poisoned&&
        !replica.healthy()&&!replica.gameplay(roster)&&replica.committedRoot()->transaction()==3);
    // Real Mover NP bridge uses exact history bytes, never treats locally
    // generated state as a correction. Active A replica provides owner view.
    check("NP exact local current seed aligns against admitted root",gapReplica.alignExact(*thirdBytes,roster));
    check("NP prediction stores actual retained local snapshot",gapReplica.advance({k(2),0,0,false},roster));
    const auto exactLocal=wire::encode({thirdPacket->geometry,*gapReplica.gameplay(roster)});
    check("NP local second frame advances",exactLocal&&gapReplica.advance({k(2),0,0,false},roster));
    auto forgedLocal=wire::decode(*exactLocal);forgedLocal->seed.bodies.front().pose.p.x+=1;
    auto forgedLocalBytes=wire::encode(*forgedLocal);
    const auto lastFrame=gapReplica.gameplay(roster)->frame;
    check("NP local bytes cannot reconstruct forged state",forgedLocalBytes&&
        !gapReplica.alignExact(*forgedLocalBytes,roster)&&gapReplica.gameplay(roster)->frame==lastFrame);
    check("NP exact retained state rolls back to its own frame",gapReplica.alignExact(*exactLocal,roster)&&
        gapReplica.gameplay(roster)->frame==lastFrame-1);
    check("NP historical state cannot cross geometry revision",!gapReplica.alignExact(*firstBytes,roster)&&
        gapReplica.gameplay(roster)->geometryRevision==3);
    check("NP authentic duplicate at authority frame can restore only retained exact history",
        gapReplica.receive(*thirdBytes,roster)==c::Receive::Duplicate&&gapReplica.alignExact(*thirdBytes,roster)&&
        gapReplica.gameplay(roster)->frame==thirdPacket->seed.frame);
    std::cout<<"J3_CLIENT_RESULT "<<total-fail<<"/"<<total<<" PASS\n";
    return fail?1:0;
}

int main(){try{return run();}catch(const std::exception& e){std::cerr<<"J3_CLIENT_ABORT "<<e.what()<<std::endl;return 1;}}
