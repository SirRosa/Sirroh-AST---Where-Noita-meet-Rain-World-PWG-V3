#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "WorldField/GP050/CheckpointActivationEnvelope.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include <iostream>
#include <fstream>
namespace C=pwg::gp050::catchup;
namespace F=pwg::field;
namespace Q=F::a2::f5;
namespace W=F::a2::j3wire;
namespace J=pwg::j1;
Q::Bytes read(const Q::fs::path& p){
    std::ifstream in(p,std::ios::binary);
    if(!in)throw std::runtime_error("input unavailable");
    return Q::Bytes(std::istreambuf_iterator<char>(in),{});
}
J::Digest hex(std::string_view s){
    J::Digest d{};if(s.size()!=64)throw std::runtime_error("hash size");
    auto v=[](char c){if(c>='0'&&c<='9')return unsigned(c-'0');if(c>='a'&&c<='f')return unsigned(c-'a'+10);throw std::runtime_error("hash char");};
    for(size_t n=0;n<d.size();++n)d[n]=uint8_t(v(s[2*n])*16+v(s[2*n+1]));return d;
}
int main(int argc,char** argv){
    try{
        size_t checks=0;
        auto check=[&](bool v){if(!v)throw std::runtime_error("check "+std::to_string(checks+1));++checks;};
        check(argc==2);Q::fs::path dir(argv[1]);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847; // actual host-ready.json effective seed, not launch override 0
        auto active=F::a2::scaledfixture::SelectFixture(cfg,128);check(bool(reg)&&bool(active));
        W::Identity id{cfg,reg,1,1,{{0,0},1,2},*active,true};check(id.valid());
        // Independently pinned actual I1K acknowledged record/root chain, not
        // merely hashes obtained from the input directory under test.
        const std::array<std::string_view,4> records{
            "e6e631d2acc47a81a1322d4a197a7a1ebe49b5d23064b44b8d3826db510b5e4d",
            "86cf7b5e37944f82626940cf8d5012f19e74c1e93261e17473be6f985706cd26",
            "324fe38fab06eed76ce83b9cc86cd866af52b7547f7b6e661aa24d9dc69f134b",
            "0a1c7cd4fdc0bd52f5b32d24b59239d34d6a561b4a5df32c6150eb2eac013294"};
        const std::array<std::string_view,4> roots{
            "c6e8b0ff47dc28ce0eac56aa5416765cc2adec1969c067b8d12552bd4fd429f0",
            "35309459b875c3ebb35a1610fa680504bd5f3961fa9a6134e7f3644872c53036",
            "54b12452e8a167883e408abf5b01de6f8a3130d0574697903e6f8302d8e4e569",
            "1e5790be477d378a325e30988119538cf211626278cd5c42428526d4217d0523"};
        std::array<J::BoundLease,4> bounds;
        std::array<Q::Receipt,4> receipts;
        std::array<C::Payload,4> payloads;
        J::Root prior;J::Digest previous{};auto ledger=Q::emptyLedger(id);
        for(size_t n=0;n<4;++n){
            auto base=std::to_string(n+1);auto raw=read(dir/(base+".record"));
            check(W::hash(raw)==hex(records[n]));check(Q::sealed(raw));
            W::Reader reader{std::span<const uint8_t>(raw).subspan(176)};
            auto size=reader.u(4);check(reader.ok&&size<=reader.bytes.size()-reader.pos);
            auto packet=reader.bytes.subspan(reader.pos,size_t(size));
            payloads[n]=std::make_shared<const Q::Bytes>(packet.begin(),packet.end());
            if(!prior){
                auto initial=C::Codec::decode(packet,id,{},true);check(initial.status==W::Status::Ok&&bool(initial.value));
                prior=initial.value->bound()->source->base;
            }
            auto decoded=Q::decode(raw,id,prior,previous);check(bool(decoded));
            bounds[n]=decoded->bound;check(W::rootHash(*bounds[n]->finalRoot)==hex(roots[n]));
            auto next=Q::accumulate(ledger,bounds[n]->source->sink,id);check(bool(next));ledger=*next;
            receipts[n]={uint64_t(n+1),hex(records[n]),hex(roots[n]),ledger};
            auto manifest=Q::decodeWitnessV2(read(dir/(base+".manifest")),*reg);
            check(manifest&&*manifest==receipts[n]);
            check(read(dir/(base+".commit"))==Q::marker(Q::CommitMagic,receipts[n].tx,receipts[n].record,receipts[n].root,ledger));
            prior=bounds[n]->finalRoot;previous=receipts[n].record;
        }
        // Capture at actual Tx1 then observe all three real successors before
        // snapshot serialization completes. Fixture accounting is conservative
        // test data; production logical lease/RSS measurement remains open.
        auto account=[&](size_t n){J::FieldAccounting a{};a.rootCount=3;a.contentCount=1;
            a.rootChargeBytes=active->cells()*sizeof(F::MaterialId)*3;a.contentChargeBytes=bounds[n]->source->chargedBytes;return a;};
        const C::Budget budget{32*1024*1024,512*1024,3};
        const C::TransferScope scope{pwg::gp050::ExactIdentity("J1-offline-I1K"),1,1,1,1};
        C::Capture cap(id,budget);check(cap.capture(scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
        check(cap.retainedMinTx()==1);check(cap.observe(scope,bounds[0],receipts[0],payloads[0])==C::Result::Duplicate);
        for(size_t n=1;n<4;++n){
            check(cap.observe(scope,bounds[n],receipts[n],payloads[n])==C::Result::Accepted);
            check(cap.observe(scope,bounds[n],receipts[n],payloads[n])==C::Result::Duplicate);
        }
        check(cap.head()==receipts[3]&&cap.tail().size()==3&&!cap.snapshotBytes());
        check(cap.snapshot(scope,payloads[0])==C::Result::Accepted);
        C::Stage stage(id);check(stage.start(scope,cap.baseReceipt(),*cap.snapshotBytes()));
        check(stage.apply(scope,cap.tail()[1])==C::Result::Rejected);
        check(stage.head()==receipts[0]);
        for(const auto& row:cap.tail()){
            auto bad=row;auto corrupt=std::make_shared<Q::Bytes>(*row.bytes);corrupt->back()^=1;bad.bytes=corrupt;
            check(stage.apply(scope,bad)==C::Result::Rejected);
            check(stage.apply(scope,row)==C::Result::Accepted);
            check(stage.apply(scope,row)==C::Result::Duplicate);
            check(stage.apply(scope,bad)==C::Result::Rejected);
        }
        check(stage.head()==receipts[3]&&W::rootHash(*stage.content())==hex(roots[3]));
        check(cap.chargedBytes()<=budget.retainedBytes);auto charge=cap.chargedBytes();
        check(cap.release(scope)&&!cap.retainedMinTx()&&!cap.base()&&!cap.snapshotBytes()&&cap.chargedBytes()==0);
        check(cap.capture(scope,bounds[3],receipts[3],account(3))==C::Result::Stale);
        auto next=scope;next.generation=2;next.serial=2;
        check(cap.capture(next,bounds[3],receipts[3],account(3))==C::Result::Accepted);
        check(cap.observe(scope,bounds[3],receipts[3],payloads[3])==C::Result::Stale);
        auto snap=C::Codec::encode(bounds[3],W::Kind::Snapshot,*active,true);check(bool(snap));
        check(cap.snapshot(next,std::make_shared<const Q::Bytes>(*snap))==C::Result::Accepted);
        check(stage.start(next,receipts[3],*snap));check(stage.head()==receipts[3]);
        check(stage.apply(scope,C::Record{})==C::Result::Stale);
        check(cap.release(next));
        // Overflow and missing-boundary successor cause bounded restart, not
        // host poisoning or retained leases. New generation starts at head.
        C::Capture limited(id,{budget.retainedBytes,budget.tailBytes,1});
        check(limited.capture(scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
        check(limited.observe(scope,bounds[1],receipts[1],payloads[1])==C::Result::Accepted);
        check(limited.observe(scope,bounds[2],receipts[2],payloads[2])==C::Result::Restart);
        check(!limited.open()&&!limited.retainedMinTx()&&limited.chargedBytes()==0);
        check(limited.capture(next,bounds[2],receipts[2],account(2))==C::Result::Accepted);
        check(limited.observe(next,bounds[3],receipts[3],payloads[3])==C::Result::Accepted);
        C::Capture gap(id,budget);
        check(gap.capture(scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
        check(gap.observe(scope,bounds[2],receipts[2],payloads[2])==C::Result::Restart);
        check(!gap.retainedMinTx());
        C::Capture byteLimit(id,{budget.retainedBytes,1,3});
        check(byteLimit.capture(scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
        check(byteLimit.observe(scope,bounds[1],receipts[1],payloads[1])==C::Result::Restart);
        check(!byteLimit.open()&&!byteLimit.retainedMinTx());
        C::Capture wrongThread(id,budget);
        C::Result other=C::Result::Accepted;
        std::thread t([&]{other=wrongThread.capture(scope,bounds[0],receipts[0],account(0));});t.join();
        check(other==C::Result::Rejected&&!wrongThread.open());
        C::Capture changed(id,budget);
        check(changed.capture(scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
        check(changed.observe(scope,bounds[1],receipts[1],payloads[1])==C::Result::Accepted);
        auto bad=std::make_shared<Q::Bytes>(*payloads[1]);bad->back()^=1;
        check(changed.observe(scope,bounds[1],receipts[1],bad)==C::Result::Restart);
        check(!changed.retainedMinTx());
        std::cout<<"J1_ACTUAL_I1K_PORTABLE_PASS "<<checks<<" checks; exact head Tx4; logical fixture charge "<<charge<<" bytes\n";
        const auto j1Checks=checks;
        namespace R=pwg::gp050::fresh;
        const R::Domain archived{pwg::gp050::ExactIdentity("archived-I1K-test"),1};
        const R::Domain live{pwg::gp050::ExactIdentity("fresh-I1K-test"),2};
        const auto tick=bounds[3]->finalRoot->tick();
        check(tick==5497);
        auto pin=R::CheckpointPin::make(bounds[3],receipts[3],id,archived,live,tick+1,19);
        check(bool(pin));check(pin->archivedRoot==bounds[3]->finalRoot);
        check(pin->archivedReceipt==receipts[3]&&pin->archivedActivation==bounds[3]->id);
        check(pin->archivedRoot->tick()==tick&&pin->archivedRoot->transaction()==4&&W::rootHash(*pin->archivedRoot)==hex(roots[3]));
        const auto& m=pin->liveMap;
        check(m.native(live,tick+1)==19);check(m.native(live,tick+2)==20);
        check(m.logical(live,19)==tick+1);check(m.logical(live,20)==tick+2);
        check(!m.native(archived,tick+1)&&!m.logical(archived,19));
        check(!m.native(live,tick)&&!m.logical(live,18)&&!m.logical(live,-1));
        check(!m.native(live,UINT64_MAX)&&!m.logical(live,int64_t(INT32_MAX)+1));
        const auto lastTick=tick+1+uint64_t(INT32_MAX-19);
        check(m.native(live,lastTick)==INT32_MAX&&m.logical(live,INT32_MAX)==lastTick);
        check(!m.native(live,lastTick+1));
        check(!R::FrameMap::create(archived,archived,tick,tick+1,19));
        check(!R::FrameMap::create(archived,{archived.session,2},tick,tick+1,19));
        check(!R::FrameMap::create(archived,{live.session,1},tick,tick+1,19));
        check(!R::FrameMap::create(archived,live,tick,tick,19));
        check(!R::FrameMap::create(archived,live,tick,tick+1,-1));
        check(!R::FrameMap::create(archived,live,tick,tick+1,INT32_MAX));
        auto edge=R::FrameMap::create(archived,live,tick,UINT64_MAX-1,19);check(bool(edge));
        check(edge->native(live,UINT64_MAX)==20&&!edge->logical(live,21));
        auto forged=receipts[3];forged.root[0]^=1;
        check(!R::CheckpointPin::make(bounds[3],forged,id,archived,live,tick+1,19));
        check(!R::CheckpointPin::make(bounds[3],receipts[3],id,{archived.session,2},live,tick+1,19));
        std::cout<<"R3_ACTUAL_I1K_FRAME_MAP_PASS "<<(checks-j1Checks)<<" checks; archived Tx4/tick5497 unchanged; no live activation\n";
        const auto r3Checks=checks;
        auto envelope=R::ActivationEnvelope::encode(bounds[3],receipts[3],id,archived,live,tick+1,19);
        check(bool(envelope));
        auto verify=[&](std::span<const uint8_t> bytes){
            return R::ActivationEnvelope::verify(bytes,bounds[3],receipts[3],id,archived,live,tick+1,19);
        };
        auto accepted=verify(*envelope);
        check(accepted&&accepted->archivedRoot==bounds[3]->finalRoot&&accepted->archivedActivation==bounds[3]->id&&accepted->liveMap.native(live,tick+1)==19);
        for(size_t n=0;n<envelope->size();++n){
            auto corrupt=*envelope;corrupt[n]^=1;check(!verify(corrupt));
            check(!verify(std::span<const uint8_t>(*envelope).first(n)));
        }
        // Re-seal the changed envelope; integrity alone is not trust.
        for(size_t n=0;n<envelope->size()-32;++n){
            auto forgedBytes=*envelope;forgedBytes.resize(forgedBytes.size()-32);forgedBytes[n]^=1;
            W::Writer writer;writer.bytes=std::move(forgedBytes);Q::seal(writer);check(!verify(writer.bytes));
        }
        auto trailing=*envelope;trailing.push_back(0);check(!verify(trailing));
        auto stale=R::ActivationEnvelope::encode(bounds[3],receipts[3],id,archived,{pwg::gp050::ExactIdentity("other-session"),3},tick+2,20);
        check(stale&&!verify(*stale));
        check(!R::ActivationEnvelope::verify(*envelope,bounds[3],receipts[3],id,archived,live,tick+1,20));
        check(!R::ActivationEnvelope::verify(*envelope,bounds[2],receipts[2],id,archived,live,tick+1,19));
        check(!R::ActivationEnvelope::encode(bounds[3],receipts[3],id,archived,archived,tick+1,19));
        check(pin->archivedRoot->tick()==5497&&W::rootHash(*pin->archivedRoot)==hex(roots[3]));
        std::cout<<"R3_CHECKPOINT_ENVELOPE_PASS "<<(checks-r3Checks)<<" checks; exact immutable archived identity and independent live anchors; bytes "<<envelope->size()<<"\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
