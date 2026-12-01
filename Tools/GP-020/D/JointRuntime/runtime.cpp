#include "JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include <iostream>
#include <thread>
#include <atomic>
#include <fstream>
using namespace d32;
namespace j=pwg::j1;namespace f=pwg::field;namespace a=f::a1;
using R=f::a2::J1RenderOwner;
static int total=0,fail=0;
static void check(const char* label,bool pass){++total;fail+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t id){return {9,id};}
// Independent D-owned serialization of the canonical v1 byte stream.
// Hash primitive reused from A; CI checks independent Python hashlib digest.
static std::vector<uint8_t> bytes(const j::ContentView& c){
    std::vector<uint8_t> b;auto u=[&](uint64_t x,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(8*i)));};
    auto key=[&](f::Key x){u(uint64_t(x.x),8);u(uint64_t(x.z),8);};
    auto stamp=[&](const f::Stamp& s){key(s.key);u(s.epoch,8);u(s.revision,8);};
    auto point=[&](f::Point p){u(uint32_t(p.x),4);u(uint32_t(p.z),4);};
    for(char ch:std::string("PWG-J1-CONTENT-V1"))u(uint8_t(ch),1);
    auto& root=*c.unboundPreview;auto& cfg=root.config();auto& id=c.id;
    for(uint64_t x:{cfg.world,cfg.generatorVersion,cfg.generatorHash,cfg.seed})u(x,8);
    u(cfg.schema,4);u(cfg.cellCmNumerator,4);u(cfg.cellCmDenominator,4);u(cfg.side,2);
    for(auto x:{id.request.world,id.request.fieldEpoch,id.request.domainEpoch,id.request.id,id.baseTx,id.nextTx,id.geometryRevision})u(x,8);
    key(id.origin.chunk);u(id.origin.revision,8);u(uint32_t(id.origin.radius),4);
    u(root.registry().materials().size(),8);
    for(auto& [mid,m]:root.registry().materials()){
        u(mid,2);u(m.family,2);u(m.phase,2);u(m.density,4);u(m.resistance,4);u(m.traversal,4);u(m.reaction,4);u(m.solid,1);
    }
    u(root.chunks().size(),8);
    for(auto& [ck,ch]:root.chunks()){
        stamp(ch->stamp());u(ch->side(),2);
        for(size_t i=0;i<size_t(ch->side())*ch->side();++i)u(ch->at(uint16_t(i%ch->side()),uint16_t(i/ch->side())),2);
    }
    u(c.owners.size(),8);
    for(auto& owner:c.owners){
        stamp(owner.owner);for(auto& h:owner.halo)stamp(h);
        auto contour=root.derived(owner.key);u(contour->runs.size(),8);
        for(auto& run:contour->runs){point(run.ghostBefore);point(run.a);point(run.b);point(run.ghostAfter);u(run.direction,1);}
    }
    u(c.sink.size(),8);for(auto s:c.sink){u(s.id,2);u(s.removed,8);}
    u(c.invalidated.size(),8);
    for(auto& x:c.invalidated){u(x.fieldEpoch,8);key(x.owner);for(auto& h:x.halo)stamp(h);point(x.start);u(x.direction,1);u(x.originRevision,8);}
    return b;
}
struct Backend final:R::Backend{
    struct B final:R::Batch{uint64_t tx;explicit B(uint64_t t):tx(t){}};
    bool upload=true,presentation=true,failPresentation=false;
    uint64_t visible=0;int builds=0,submits=0,retired=0;
    j::RenderEvidence evidence()const noexcept override{return j::RenderEvidence::PortableMock;}
    R::Build buildHidden(const j::ContentLease& c)override{++builds;return {j::Code::Ok,std::make_unique<B>(c->id.nextTx)};}
    j::Code pollUpload(R::Batch&)override{return upload?j::Code::Ok:j::Code::Pending;}
    j::Code submitVisibility(R::Batch& b,R::Batch*,uint64_t& frame)override{
        ++submits;if(failPresentation)return j::Code::Invalid;
        frame=uint64_t(submits);visible=static_cast<B&>(b).tx;return j::Code::Ok;
    }
    j::Code pollVisibility(R::Batch&)override{return presentation?j::Code::Ok:j::Code::Pending;}
    j::Code beginRetire(R::Batch&)override{return j::Code::Ok;}
    j::Code pollRetired(R::Batch&)override{++retired;return j::Code::Ok;}
};
int main(){
    using Owner=f::a2::J1FieldOwner;
    f::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.side=128;cfg.cellCmNumerator=10;
    auto reg=f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}});
    if(!reg)return 1;
    auto chunks=f::a2::j1prep::fixture(cfg,*reg,1,2,1,7,42);
    std::thread worker;std::atomic<bool> release{false};
    auto dispatch=[&](std::function<void()> work){
        if(worker.joinable())return false;
        release=false;worker=std::thread([&,work=std::move(work)](){while(!release.load(std::memory_order_acquire))std::this_thread::yield();work();});return true;
    };
    struct Join {std::thread& t;std::atomic<bool>& flag;~Join(){flag=true;if(t.joinable())t.join();}} join{worker,release};
    auto owner=Owner::create(cfg,reg,std::move(chunks),1,dispatch,true);if(!owner)return 1;
    auto* f=owner.get();auto initial=f->diagnosticRoot();
    auto backend=std::make_unique<Backend>();auto* b=backend.get();
    World w(9,4,8*1024*1024,61);
    if(!w.capsule(k(1),{0,160},30,80,80)||!w.capsule(k(2),{400,160},30,80,80)||!w.setPawn(k(1))||!w.setPawn(k(2)))return 1;
    Session session(w,9,{k(1),k(2)});Coordinator clock(session,9,500);
    std::vector<Event> ev;int digests=0;bool corrupt=false;
    terrain::JointRuntime runtime(std::move(owner),std::make_unique<R>(std::move(backend)),initial,[&](const j::ContentView& c){
        auto raw=bytes(c);f::a2::j1prep::Sha256 h;for(auto v:raw)h.byte(v);auto digest=h.finish();
        std::ofstream out("digest-"+std::to_string(++digests)+".bin",std::ios::binary);
        out.write(reinterpret_cast<const char*>(raw.data()),std::streamsize(raw.size()));
        std::ofstream hex("digest-"+std::to_string(digests)+".sha");
        const char* alphabet="0123456789abcdef";for(auto v:c.id.digest)hex<<alphabet[v>>4]<<alphabet[v&15];hex<<"\n";
        return !corrupt&&digest==c.id.digest;
    });
    check("real async begin, not initial-ready",runtime.begin(9,1,{{0,0},1,2})&&!runtime.initialReady());
    check("worker pending does not create solver step",runtime.pump()==j::Code::Pending&&w.tick()==0&&!runtime.attach(clock));
    release=true;worker.join();b->upload=false;
    check("real renderer stage hidden and upload pending",runtime.pump()==j::Code::Pending&&b->builds==1&&b->visible==0&&!runtime.initialReady());
    b->upload=true;check("ready permits actual clock attachment",runtime.pump()==j::Code::Ok&&runtime.initialReady()&&runtime.attach(clock));
    auto first=runtime.step(clock.nextNative(),ev);
    check("single real initial CAS and step, visibility closed",first.committed&&first.stepped&&w.tick()==1&&!runtime.interactive()&&b->visible==0);
    b->presentation=false;check("submission alone does not open gate",runtime.pump()==j::Code::Pending&&!runtime.interactive()&&b->visible==1);
    check("input queued before visibility is neutralized",clock.submit(clock.nextNative(),{k(1),375,0,true})==SubmitResult::Accepted&&runtime.step(clock.nextNative(),ev).stepped&&clock.lastUsed()[0].missing);
    b->presentation=true;runtime.pump();check("explicit portable visibility opens gate",runtime.interactive());
    for(int i=0;i<58;++i)if(!runtime.step(clock.nextNative(),ev).stepped)return 1;
    auto root=f->diagnosticRoot();auto old=runtime.bundle();auto pose=w.pose(k(1)),peer=w.pose(k(2));
    check("real native capsule grounded before edit",std::abs(pose.p.z-110)<2&&std::abs(peer.p.z-110)<2);
    auto registry=[&](){topology::Registry r;r.bodies={k(1),k(2)};
        for(size_t i=0;i<2;++i){auto in=clock.lastUsed()[i];r.members.push_back({256+i,1,in.input.pawn,0,in.input,0});}return r;};
    auto oldPacket=runtime.capture(registry(),256);
    check("actual complete authority wire receipt initial",oldPacket&&oldPacket->geometry.transaction==1&&oldPacket->seed.geometryRevision==1&&oldPacket->seed.frame==w.tick()&&oldPacket->seed.segments.size()==old->keys.size());
    j::Request q;q.key={17,1,9,1};q.authorityPlayer=256;q.intentTick=w.tick();q.baseTransaction=root->transaction();
    for(uint16_t i=108;i<128;++i)q.cells.push_back({{{-1,0},i,2},root->chunks().at({-1,0})->stamp(),7});
    for(uint16_t i=0;i<20;++i)q.cells.push_back({{{0,0},i,2},root->chunks().at({0,0})->stamp(),42});
    check("actual owner accepts removal",runtime.submit(q).code==j::Code::Pending);
    for(int i=0;i<5;++i)if(!runtime.step(clock.nextNative(),ev).stepped)return 1;
    check("pending worker leaves old canonical root active",runtime.pump()==j::Code::Pending&&runtime.bundle()==old&&f->diagnosticRoot()==root);
    release=true;worker.join();check("actual content verified and hidden ready",runtime.pump()==j::Code::Ok&&b->visible==1);
    auto rev=w.rev(),high=w.highWater();auto rejected=runtime.step(clock.nextNative(),ev,nullptr,nullptr,true);
    check("actual A pre-CAS failure restores old native/field/visible",rejected.stepped&&!rejected.committed&&w.rev()==rev&&w.highWater()==high&&f->diagnosticRoot()==root&&b->visible==1&&runtime.bundle()==old&&runtime.interactive());
    runtime.pump();check("same exact failed request can retry",runtime.submit(q).code==j::Code::Pending);
    release=true;worker.join();if(runtime.pump()!=j::Code::Ok)return 1;
    auto at=w.tick();auto done=runtime.step(clock.nextNative(),ev);
    auto next=runtime.bundle();
    check("real owner/renderer logical cutover actual N+1",done.stepped&&done.committed&&next&&next->bound->finalRoot->tick()==at+1&&w.tick()==at+1&&b->visible==1&&!runtime.interactive());
    auto newPacket=runtime.capture(registry(),256);
    check("actual complete wire receipt after cutover",newPacket&&newPacket->geometry.transaction==2&&newPacket->geometry.activationTick==at+1&&newPacket->seed.geometryRevision==2&&newPacket->seed.segments.size()==next->keys.size()&&newPacket->seed.high==w.highWater());
    wire::Gate gate;auto oldBytes=oldPacket?wire::encode(*oldPacket):std::nullopt;auto newBytes=newPacket?wire::encode(*newPacket):std::nullopt;
    check("actual packets require validated replacement for changed geometry",oldBytes&&newBytes&&gate.commit(*oldBytes,*oldPacket,wire::Admission::RequiresReseed)&&gate.inspect(*newBytes,*newPacket)==wire::Admission::RequiresReseed);
    runtime.pump();check("actual A renderer pump switches once and retires old batch",runtime.interactive()&&b->visible==2&&b->submits==2&&b->retired>=2);
    check("actual duplicate committed request idempotent",runtime.submit(q).code==j::Code::DuplicateCommitted);
    for(int i=0;i<20;++i)if(!runtime.step(clock.nextNative(),ev).stepped)return 1;
    std::cout<<"fall_cm="<<pose.p.z-w.pose(k(1)).p.z<<" peer_delta_cm="<<w.pose(k(2)).p.z-peer.p.z<<"\n";
    check("real physical fall unaffected peer",pose.p.z-w.pose(k(1)).p.z>30&&std::abs(w.pose(k(2)).p.z-peer.p.z)<2);
    auto q2=q;q2.key.id=2;q2.baseTransaction=f->diagnosticRoot()->transaction();q2.intentTick=w.tick();q2.cells.clear();
    auto latest=f->diagnosticRoot();
    q2.cells.push_back({{{-1,0},107,2},latest->chunks().at({-1,0})->stamp(),7});
    q2.cells.push_back({{{0,0},20,2},latest->chunks().at({0,0})->stamp(),42});
    check("next distinct removal dispatched",runtime.submit(q2).code==j::Code::Pending);
    corrupt=true;release=true;worker.join();
    check("digest verifier denial leaves canonical field unchanged",runtime.pump()==j::Code::Invalid&&runtime.bundle()==next&&f->diagnosticRoot()==latest&&b->visible==2&&!runtime.busy());
    std::cout<<"J1_RUNTIME_RESULT "<<total-fail<<"/"<<total<<" PASS\n";return fail?1:0;
}
