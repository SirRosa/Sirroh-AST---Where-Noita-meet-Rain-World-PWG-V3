#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "WorldField/GP050/CheckpointActivationEnvelope.h"
#include "WorldField/GP050/DomainBoundaryRecord.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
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
        check(argc==3);Q::fs::path dir(argv[1]);Q::fs::path scratch(argv[2]);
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
        // A synthetic first mutation in the fresh domain, using the exact
        // actual archived Tx3 root and actual Tx4 removal geometry. Never
        // rewrite any archived bytes or pretend this was native gameplay.
        const auto boundaryChecks=checks;
        auto newId=id;newId.domainEpoch=2;
        const auto baseTick=bounds[2]->finalRoot->tick();
        const auto oldHigh=bounds[2]->id.content.request.id;
        const auto domainBase=baseTick+1;
        const int64_t nativeBase=19;
        const auto& original=*bounds[3];
        auto content=std::make_shared<J::ContentView>(*original.source);
        content->id.request.domainEpoch=2;
        content->id.digest=F::a2::j1prep::canonicalDigest(*content);
        auto activation=original.id;activation.content=content->id;
        auto map=R::FrameMap::create(archived,live,baseTick,domainBase,nativeBase);
        check(bool(map));
        auto native=map->native(live,activation.completedDomainTick);check(bool(native));
        activation.nativeOutputFrame=*native;
        J::BoundLease synthetic=std::make_shared<J::BoundView>(J::BoundView{activation,content,original.finalRoot});
        auto oldRaw=read(dir/"4.record");auto originalRecord=Q::decode(oldRaw,id,bounds[2]->finalRoot,receipts[2].record);
        check(originalRecord&&originalRecord->metadata);
        auto meta=*originalRecord->metadata;
        meta.request=activation.content.request;
        meta.key.scope.sessionEpoch=live.session;
        meta.key.scope.domainEpoch=live.epoch;
        meta.key.scope.connectionIncarnation=pwg::gp050::ExactIdentity("fresh-connection-test");
        meta.key.scope.pawnGeneration=3;meta.key.sequence=1;
        meta.acceptedTick=std::max(domainBase,meta.acceptedTick);
        auto inner=Q::encode(synthetic,newId,meta,receipts[2].record);check(bool(inner));
        auto detached=Q::decode(*inner,newId,bounds[2]->finalRoot,receipts[2].record);
        check(detached&&detached->metadata&&*detached->metadata==meta);
        using B=R::DomainBoundaryRecord;
        auto buildBoundary=[&](const J::BoundLease& b,const Q::RequestMetadata& m,uint64_t high){
            return B::encode(bounds[2],receipts[2],id,newId,archived,live,domainBase,nativeBase,high,b,m);
        };
        auto bytes=buildBoundary(detached->bound,meta,oldHigh);check(bool(bytes));
        auto decodeBoundary=[&](std::span<const uint8_t> b){
            return B::decode(b,bounds[2],receipts[2],id,newId,archived,live,domainBase,nativeBase,oldHigh);
        };
        auto verified=decodeBoundary(*bytes);check(bool(verified));
        check(verified->successor->source->base==bounds[2]->finalRoot);
        check(verified->successor->id.content.request.domainEpoch==2&&verified->successor->id.nativeOutputFrame==*native);
        check(verified->receipt.tx==4&&verified->receipt.root==receipts[3].root&&verified->receipt.ledger==receipts[3].ledger);
        check(verified->receipt.record==W::hash(*bytes)&&verified->receipt.record!=W::hash(*inner)&&verified->receipt.record!=receipts[3].record);
        check(!Q::decode(*bytes,newId,bounds[2]->finalRoot,receipts[2].record));
        check(!decodeBoundary(oldRaw)&&!decodeBoundary(*inner));
        check(!buildBoundary(detached->bound,meta,activation.content.request.id));
        auto wrong=meta;wrong.key.scope.sessionEpoch=archived.session;
        check(!buildBoundary(detached->bound,wrong,oldHigh));
        wrong=meta;wrong.acceptedTick=baseTick;
        check(!buildBoundary(detached->bound,wrong,oldHigh));
        auto wrongFrame=std::make_shared<J::BoundView>(*detached->bound);++wrongFrame->id.nativeOutputFrame;
        check(!buildBoundary(wrongFrame,meta,oldHigh));
        check(!B::decode(*bytes,bounds[2],receipts[2],id,newId,archived,live,domainBase,nativeBase+1,oldHigh));
        check(!B::decode(*bytes,bounds[2],receipts[2],id,id,archived,live,domainBase,nativeBase,oldHigh));
        check(!B::decode(*bytes,bounds[1],receipts[1],id,newId,archived,live,domainBase,nativeBase,oldHigh));
        // Verify outer seal, inner record seal, exact prior receipt and
        // activation envelope against independently supplied expectation.
        for(size_t n:{size_t(0),size_t(4),size_t(8),size_t(12),size_t(64),bytes->size()/2,bytes->size()-33,bytes->size()-1}){
            auto altered=*bytes;altered[n]^=1;check(!decodeBoundary(altered));
            check(!decodeBoundary(std::span<const uint8_t>(*bytes).first(n)));
            if(n<bytes->size()-32){
                altered.resize(altered.size()-32);W::Writer w;w.bytes=std::move(altered);Q::seal(w);
                check(!decodeBoundary(w.bytes));
            }
        }
        check(read(dir/"4.record")==oldRaw&&W::rootHash(*bounds[2]->finalRoot)==receipts[2].root);
        std::cout<<"R3_BOUNDARY_RECORD_PASS "<<(checks-boundaryChecks)<<" checks; actual archived Tx3 plus detached synthetic fresh-domain successor; outer hash chained; no journal I/O or native activation; bytes "<<bytes->size()<<"\n";
        // Actual old archive prefix and actual old request metadata are
        // independently pinned above. First new-domain mutation remains
        // detached/synthetic; now exercise actual existing Journal I/O.
        const auto ioChecks=checks;
        auto raw3=read(dir/"3.record");
        auto rec3=Q::decode(raw3,id,bounds[1]->finalRoot,receipts[1].record);
        check(rec3&&rec3->metadata);
        const R::Domain actualArchived{rec3->metadata->key.scope.sessionEpoch,1};
        check(actualArchived.valid()&&actualArchived.session!=live.session);
        auto plan=R::VerifiedDomainBoundary::create(bounds[2],receipts[2],id,newId,actualArchived,live,domainBase,nativeBase,oldHigh);
        check(bool(plan));
        auto boundary=plan->encodeBoundary(bounds[2],detached->bound,meta);check(bool(boundary));
        auto verifiedBoundary=B::decode(*boundary,bounds[2],receipts[2],id,newId,actualArchived,live,domainBase,nativeBase,oldHigh);
        check(bool(verifiedBoundary));
        const auto expected=verifiedBoundary->receipt;
        auto physical=[](const Q::fs::path& p){return p.is_absolute()&&!Q::fs::is_symlink(p);};
        auto copyPrefix=[&](const Q::fs::path& dst){
            check(Q::fs::create_directory(dst));
            for(int n=1;n<=3;++n)for(auto suffix:{".record",".commit",".manifest"}){
                auto name=std::to_string(n)+suffix;
                check(Q::fs::copy_file(dir/name,dst/name));
            }
        };
        check(Q::fs::create_directory(scratch));
        const std::array<Q::Fault,7> faults{Q::Fault::None,Q::Fault::BeforePrepare,Q::Fault::PartialRecord,
            Q::Fault::AfterPrepare,Q::Fault::AfterCommit,Q::Fault::AfterManifest,Q::Fault::FlushError};
        size_t index=0;
        for(auto fault:faults){
            auto dst=scratch/std::to_string(index++);copyPrefix(dst);
            Q::Receipt ack;
            {
                Q::Journal journal(dst,physical,id,bounds[0]->source->base,true,plan);
                auto recoveredPrior=journal.recover(Q::P::Access::ServerInternal,&receipts[2]);
                check(recoveredPrior.status==Q::Status::Ok&&recoveredPrior.root->transaction()==3&&recoveredPrior.boundaryPrior);
                auto status=journal.append(Q::P::Access::ServerInternal,bounds[2]->finalRoot,detached->bound,ack,fault,{},meta);
                check(status==(fault==Q::Fault::None?Q::Status::Ok:(fault==Q::Fault::FlushError?Q::Status::Io:Q::Status::Interrupted)));
                if(fault==Q::Fault::None)check(ack==expected);else check(ack.tx==0);
            }
            {
                Q::Journal journal(dst,physical,id,bounds[0]->source->base,true,plan);
                const bool durable=fault==Q::Fault::None||fault==Q::Fault::AfterCommit||fault==Q::Fault::AfterManifest;
                auto recovered=journal.recover(Q::P::Access::ServerInternal,durable?&expected:&receipts[2]);
                check(recovered.status==Q::Status::Ok&&recovered.root->transaction()==(durable?4u:3u));
                if(durable){
                    check(recovered.lastRecord==expected.record&&recovered.ledger==expected.ledger);
                    check(recovered.needsManifest==(fault==Q::Fault::AfterCommit));
                    if(recovered.needsManifest)check(journal.finishCheckpoint(Q::P::Access::ServerInternal)==Q::Status::Ok);
                }else if(recovered.tail){
                    check(journal.abort(Q::P::Access::ServerInternal)==Q::Status::Ok);
                }
                check(journal.append(Q::P::Access::ServerInternal,bounds[2]->finalRoot,detached->bound,ack,Q::Fault::None,{},meta)==
                      (durable?Q::Status::Duplicate:Q::Status::Ok));
                check(ack==expected);
                auto head=journal.recover(Q::P::Access::ServerInternal,&expected);
                check(head.status==Q::Status::Ok&&!head.tail&&!head.needsManifest&&head.root->transaction()==4&&head.requests.size()==3);
                check(head.sequenceHighwater(meta.key.scope)==1&&head.find(meta.key)!=nullptr);
                check(!journal.readCommitted(Q::P::Access::ServerInternal,bounds[2]->finalRoot,receipts[2].ledger,expected,receipts[2].record));
            }
            {
                Q::Journal legacy(dst,physical,id,bounds[0]->source->base,true);
                check(legacy.recover(Q::P::Access::ServerInternal).status==Q::Status::Corrupt);
            }
            for(int n=1;n<=3;++n)for(auto suffix:{".record",".commit",".manifest"}){
                auto name=std::to_string(n)+suffix;check(read(dir/name)==read(dst/name));
            }
            check(read(dst/"4.record")==*boundary);
            check(read(dst/"4.commit")==Q::marker(Q::CommitMagic,expected.tx,expected.record,expected.root,expected.ledger));
            check(read(dst/"4.manifest")==Q::marker(Q::ManifestMagic,expected.tx,expected.record,expected.root,expected.ledger));
        }
        check(read(dir/"4.record")==oldRaw);
        // Missing pinned prefix must never permit writes or an alternate old history.
        auto shortDir=scratch/"short";check(Q::fs::create_directory(shortDir));
        for(auto suffix:{".record",".commit",".manifest"}){
            auto name=std::string("1")+suffix;check(Q::fs::copy_file(dir/name,shortDir/name));
        }
        {
            Q::Journal missing(shortDir,physical,id,bounds[0]->source->base,true,plan);
            check(missing.recover(Q::P::Access::ServerInternal).status==Q::Status::Corrupt);
            Q::Receipt denied;check(missing.append(Q::P::Access::ServerInternal,bounds[2]->finalRoot,detached->bound,denied,Q::Fault::None,{},meta)==Q::Status::Corrupt);
        }
        auto two=scratch/"continuation";check(Q::fs::create_directory(two));
        for(int n=1;n<=2;++n)for(auto suffix:{".record",".commit",".manifest"}){
            auto name=std::to_string(n)+suffix;check(Q::fs::copy_file(dir/name,two/name));
        }
        auto raw2=read(dir/"2.record");
        auto rec2=Q::decode(raw2,id,bounds[0]->finalRoot,receipts[0].record);
        check(rec2&&rec2->metadata&&rec2->metadata->key.scope.sessionEpoch==actualArchived.session);
        auto high2=bounds[1]->id.content.request.id;
        auto base2=bounds[1]->finalRoot->tick()+1;
        auto map2=R::FrameMap::create(actualArchived,live,bounds[1]->finalRoot->tick(),base2,nativeBase);
        check(bool(map2));
        auto plan2=R::VerifiedDomainBoundary::create(bounds[1],receipts[1],id,newId,actualArchived,live,base2,nativeBase,high2);
        check(bool(plan2));
        auto makeLive=[&](size_t n,const Q::RequestMetadata& originalMeta){
            auto c=std::make_shared<J::ContentView>(*bounds[n]->source);
            c->id.request.domainEpoch=live.epoch;c->id.digest=F::a2::j1prep::canonicalDigest(*c);
            auto a=bounds[n]->id;a.content=c->id;
            auto f=map2->native(live,a.completedDomainTick);check(bool(f));a.nativeOutputFrame=*f;
            J::BoundLease b=std::make_shared<J::BoundView>(J::BoundView{a,c,bounds[n]->finalRoot});
            auto m=originalMeta;m.request=a.content.request;m.key.scope.sessionEpoch=live.session;
            m.key.scope.domainEpoch=live.epoch;m.key.scope.pawnGeneration=3;
            m.key.scope.connectionIncarnation=pwg::gp050::ExactIdentity("fresh-connection-test");
            m.key.sequence=uint64_t(n-1);m.acceptedTick=std::max(base2,m.acceptedTick);
            return std::pair{b,m};
        };
        auto first=makeLive(2,*rec3->metadata),freshNext=makeLive(3,*originalRecord->metadata);
        Q::Receipt firstAck,nextAck;
        {
            Q::Journal journal(two,physical,id,bounds[0]->source->base,true,plan2);
            check(journal.append(Q::P::Access::ServerInternal,bounds[1]->finalRoot,first.first,firstAck,Q::Fault::None,{},first.second)==Q::Status::Ok);
            check(firstAck.tx==3&&firstAck.record==W::hash(read(two/"3.record"))&&firstAck.record!=receipts[2].record);
            auto wrongMeta=freshNext.second;wrongMeta.key.scope.sessionEpoch=actualArchived.session;
            check(journal.append(Q::P::Access::ServerInternal,bounds[2]->finalRoot,freshNext.first,nextAck,Q::Fault::None,{},wrongMeta)==Q::Status::Invalid);
            check(!Q::fs::exists(two/"4.record"));
            check(journal.append(Q::P::Access::ServerInternal,bounds[2]->finalRoot,freshNext.first,nextAck,Q::Fault::None,{},freshNext.second)==Q::Status::Ok);
            check(nextAck.tx==4&&nextAck.root==receipts[3].root&&nextAck.ledger==receipts[3].ledger);
            check(Q::decode(read(two/"4.record"),newId,bounds[2]->finalRoot,firstAck.record).has_value());
            check(!Q::decode(read(two/"4.record"),newId,bounds[2]->finalRoot,receipts[2].record));
        }
        {
            Q::Journal reopened(two,physical,id,bounds[0]->source->base,true,plan2);
            auto finalHead=reopened.recover(Q::P::Access::ServerInternal,&nextAck);
            check(finalHead.status==Q::Status::Ok&&finalHead.root->transaction()==4&&finalHead.lastRecord==nextAck.record);
            check(finalHead.sequenceHighwater(freshNext.second.key.scope)==2);
            Q::Receipt duplicate;
            check(reopened.append(Q::P::Access::ServerInternal,bounds[1]->finalRoot,first.first,duplicate,Q::Fault::None,{},first.second)==Q::Status::Duplicate&&duplicate.tx==0);
            check(reopened.append(Q::P::Access::ServerInternal,bounds[2]->finalRoot,freshNext.first,duplicate,Q::Fault::None,{},freshNext.second)==Q::Status::Duplicate&&duplicate==nextAck);
        }
        std::cout<<"R3_MIXED_JOURNAL_PASS "<<(checks-ioChecks)<<" checks; actual old Tx1-3; seven fault boundaries; new domain synthetic; exclusive original Journal I/O; no native activation\n";
        const auto workerChecks=checks;
        const auto access=Q::P::Access::ServerInternal;
        const auto anchor=bounds[0]->source->base;
        const auto archivedRoot=bounds[2]->finalRoot;
        auto expectedPlan=R::VerifiedDomainBoundary::createExpected(receipts[2],id,newId,actualArchived,live,
            baseTick,domainBase,nativeBase,oldHigh);
        check(bool(expectedPlan));
        check(!R::VerifiedDomainBoundary::createExpected(receipts[2],id,newId,actualArchived,live,
            baseTick,baseTick,nativeBase,oldHigh));
        check(!R::VerifiedDomainBoundary::createExpected(receipts[2],id,newId,actualArchived,live,
            baseTick,domainBase,nativeBase,0));
        check(!R::VerifiedDomainBoundary::createExpected(receipts[1],id,newId,actualArchived,actualArchived,
            baseTick,domainBase,nativeBase,oldHigh));
        auto wrongPlan=R::VerifiedDomainBoundary::createExpected(receipts[2],id,newId,archived,live,
            baseTick,domainBase,nativeBase,oldHigh);
        check(bool(wrongPlan));
        auto wrongPlanDir=scratch/"checkpoint-wrong-plan";copyPrefix(wrongPlanDir);
        {
            Q::DurableOwner owner(wrongPlanDir,physical,id,anchor,true,wrongPlan);
            check(owner.inspectCheckpoint(access,receipts[2]).status==Q::Status::Corrupt);
            check(!owner.readyForAdmission()&&!Q::fs::exists(wrongPlanDir/"4.record"));
        }
        auto workerDir=scratch/"checkpoint-worker";copyPrefix(workerDir);
        {
            Q::DurableOwner owner(workerDir,physical,id,anchor,true,expectedPlan);
            check(!owner.readyForAdmission());
            check(owner.startNew(access,anchor)==Q::Status::NotReady);
            check(owner.beginReplay(access,anchor,&receipts[2])==Q::Status::NotReady);
            check(owner.confirmRecovered(access,receipts[2],archivedRoot)==Q::Status::NotReady);
            check(owner.inspectCheckpoint(access,receipts[1]).status==Q::Status::Conflict);
            auto view=owner.inspectCheckpoint(access,receipts[2]);
            check(view.status==Q::Status::Ok&&view.boundaryPrior&&view.root->transaction()==3);
            check(!owner.readyForAdmission()&&view.root!=archivedRoot);
            check(owner.confirmCheckpoint(access,receipts[2],bounds[1]->finalRoot)==Q::Status::Conflict);
            check(!owner.readyForAdmission());
            check(owner.confirmCheckpoint(access,receipts[2],archivedRoot)==Q::Status::Ok);
            check(owner.readyForAdmission());
            Q::Receipt ack;
            check(owner.persistBound(access,archivedRoot,detached->bound,ack,Q::Fault::None,{},meta)==Q::Status::Ok);
            check(!owner.readyForAdmission()&&ack==expected);
            check(owner.observePublished(access,detached->bound,detached->bound->finalRoot,ack)==Q::Status::Ok);
            check(owner.readyForAdmission()&&owner.matchesPublished(access,detached->bound));
        }
        // Reopening an already crossed boundary is not another R3 activation.
        {
            Q::DurableOwner owner(workerDir,physical,id,anchor,true,plan);
            check(owner.inspectCheckpoint(access,receipts[2]).status==Q::Status::Conflict);
            check(!owner.readyForAdmission());
        }
        auto wait=[&](auto poll){
            auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);
            for(;;){
                auto result=poll();if(result)return result;
                if(std::chrono::steady_clock::now()>=deadline)throw std::runtime_error("worker poll timeout");
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        };
        auto asyncDir=scratch/"checkpoint-async";copyPrefix(asyncDir);
        {
            Q::AsyncCommitGate gate(asyncDir,physical,id,anchor,2,{},expectedPlan);
            check(!gate.readyForAdmission()&&!gate.schedule(detached->bound));
            check(gate.startNew(access,anchor)==Q::Status::Denied);
            check(!gate.queueVerifiedReplay(access,anchor,receipts[2],1,10000));
            check(gate.queueCheckpoint(access,receipts[2]));
            check(!gate.queueCheckpoint(access,receipts[2]));
            auto view=wait([&]{return gate.pollCheckpoint();});
            check(view&&view->status==Q::Status::Ok&&view->boundaryPrior);
            check(!gate.readyForAdmission()&&!gate.schedule(detached->bound));
            check(!gate.queueCheckpointInstall(access,receipts[1],archivedRoot));
            check(!gate.queueCheckpointInstall(access,receipts[2],archivedRoot)); // distinct worker pointer
            check(gate.queueCheckpointInstall(access,receipts[2],view->root));
            check(!gate.readyForAdmission());
            check(wait([&]{return gate.pollCheckpointInstall();})==Q::Status::Ok);
            check(gate.recoveredHead(view->boundaryPrior)&&gate.publishedReceipt(view->boundaryPrior)==receipts[2]);
            check(!gate.publishedMetadata(view->boundaryPrior)&&!gate.ioMetrics().flushes&&!gate.ioMetrics().renames);
            auto actual=Q::decode(*inner,newId,view->root,receipts[2].record);
            check(actual&&actual->bound->source->base==view->root);
            check(gate.readyForAdmission()&&gate.setRequestMetadata(meta));
            check(gate.schedule(actual->bound));
            wait([&]()->std::optional<bool>{
                if(!gate.pollIO())throw std::runtime_error("worker persist");
                return gate.prepared(actual->bound)?std::optional<bool>(true):std::nullopt;
            });
            check(gate.published(actual->bound,actual->bound->finalRoot));
            wait([&]()->std::optional<bool>{
                if(!gate.pollIO())throw std::runtime_error("worker publish");
                return gate.publishedReceipt(actual->bound)?std::optional<bool>(true):std::nullopt;
            });
            check(gate.publishedReceipt(actual->bound)==expected);
        }
        {
            Q::Journal reopened(asyncDir,physical,id,anchor,true,plan);
            auto r=reopened.recover(access,&expected);
            check(r.status==Q::Status::Ok&&r.root->transaction()==4&&r.lastRecord==expected.record);
        }
        auto deniedDir=scratch/"checkpoint-denied";copyPrefix(deniedDir);
        {
            Q::AsyncCommitGate gate(deniedDir,physical,id,anchor,2,{},plan);
            check(gate.queueCheckpoint(access,receipts[2]));
            check(wait([&]{return gate.pollCheckpoint();})->status==Q::Status::Ok);
            check(!gate.queueCheckpointInstall(access,receipts[2],bounds[1]->finalRoot));
            check(gate.pollCheckpointInstall()==Q::Status::Denied);
            check(!gate.readyForAdmission()&&!gate.schedule(detached->bound)&&!Q::fs::exists(deniedDir/"4.record"));
        }
        std::cout<<"R3_CHECKPOINT_WORKER_PASS "<<(checks-workerChecks)<<" checks; actual archived prefix, synthetic successor, no native activation\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
