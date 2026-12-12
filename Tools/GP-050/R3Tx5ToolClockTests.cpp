#include "WorldField/GP050/R3ToolClock.h"
#include "WorldField/GP050/IntentQueue.h"
#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "WorldField/GP050/CheckpointActivationEnvelope.h"
#include "WorldField/GP050/DomainBoundaryRecord.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include <iostream>
#include <fstream>
#include <source_location>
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
        auto check=[&](bool v,const std::source_location where=std::source_location::current()){if(!v)throw std::runtime_error("check "+std::to_string(checks+1)+" line "+std::to_string(where.line()));++checks;};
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

        namespace R=pwg::gp050::fresh;
        namespace G=pwg::gp050;
        namespace A=F::a2;
        const auto archive=bounds[3];const auto head=receipts[3];
        auto tail=Q::decode(read(dir/"4.record"),id,bounds[2]->finalRoot,receipts[2].record);
        check(tail&&tail->metadata&&archive->id.content.request.id==3);
        const R::Domain archived{tail->metadata->key.scope.sessionEpoch,1};
        const R::Domain live{G::ExactIdentity("R3-TX5-portable-live"),2};
        const auto base=archive->finalRoot->tick()+1;
        constexpr int64_t nativeBase=5283; // actual CP31 native anchor; new session synthetic
        const auto pin=R::CheckpointPin::make(archive,head,id,archived,live,base,nativeBase);
        check(pin&&base==5498);
        const auto& map=pin->liveMap;
        check(R::toolDomainEpoch(archive)==1&&R::toolDomainEpoch(archive,&*pin)==2);
        auto other=std::make_shared<J::BoundView>(*archive);other->finalRoot=bounds[2]->finalRoot;
        check(!R::toolDomainEpoch(other,&*pin));
        other->finalRoot=archive->finalRoot;other->id.content.request.domainEpoch=2;
        check(!R::toolDomainEpoch(other,&*pin));
        check(!R::toolDomainEpoch(bounds[2],&*pin));
        constexpr uint64_t np=120,lead=90;
        auto accepted=R::toolCompletedTick(np,nativeBase+int64_t(np),live,&map);
        check(accepted==base+np);
        check(!R::toolCompletedTick(np,nativeBase+int64_t(np)+1,live,&map));
        check(!R::toolCompletedTick(np,nativeBase+int64_t(np),archived,&map));
        check(!R::toolCompletedTick(0,nativeBase,live,&map));
        check(!R::toolCompletedTick(UINT64_MAX,nativeBase,live,&map));
        check(R::toolCompletedTick(np,nativeBase+int64_t(np),live)==np);
        check(R::recentToolIntent(np,np)&&R::recentToolIntent(np-30,np));
        check(!R::recentToolIntent(np+1,np)&&!R::recentToolIntent(np-31,np)&&!R::recentToolIntent(0,np));
        check(!R::recentToolIntent(*accepted,np)); // durable tick is not a wire ordinal
        // Actual recovered head, new request identity and real canonical D2
        // raster. Portable target selection is NOT native LOS or movement.
        G::ValidatedIntent intent;
        intent.key={41,"fresh-connection",3,1,"R3-TX5-portable-live",live.epoch};
        intent.world=17;intent.fieldEpoch=1;intent.baseTx=head.tx;intent.intentTick=np-1;intent.acceptedTick=*accepted;
        auto address=A::addressFromLocalCm(cfg,id.origin,-400.,25.);
        check(bool(address));intent.target.cell=*address;
        intent.target.offsetXmm=intent.target.offsetZmm=50;
        G::RequestIdentity<> ids(17,1,live.session,2,archive->id.content.request.id);
        check(ids.bind(G::scopeOf(intent.key)));
        auto retired=intent;retired.key.sessionEpoch="archived-session";retired.key.domainEpoch=1;
        auto denied=ids.admitValidated(retired,retired.key);
        check(!denied.execute&&ids.requestHighwater()==3);
        auto admission=ids.admitValidated(intent,intent.key);
        check(admission.execute&&admission.outcome.j1==J::RequestKey{17,1,2,4});
        check(admission.outcome.acceptedTick==*accepted);
        check(!ids.admitValidated(intent,intent.key).execute&&ids.requestHighwater()==4);
        G::IntentQueue<> queue;check(queue.push(intent,admission));
        check(!queue.expired(*accepted+180)&&queue.expired(*accepted+181));
        check(queue.expired(np)); // mixed clocks would incorrectly expire immediately
        const auto prepared=queue.prepare(archive->finalRoot,*active);
        check(prepared.code==G::RasterCode::Ready&&prepared.request&& !prepared.request->cells.empty());
        const auto& req=*prepared.request;
        check(req.key==admission.outcome.j1&&req.intentTick==*accepted&&req.baseTransaction==4);
        check(ids.beginDurable(G::keyOf(intent.key),req.key));
        const auto meta=ids.durableMetadata(G::keyOf(intent.key),req.key);
        check(meta&&meta->acceptedTick==*accepted&&meta->key.scope.sessionEpoch==live.session);
        // Independent detached store reconstructs exact archive bytes; no
        // production FieldStore/CAS or native authority is substituted.
        auto store=F::FieldStore::create(cfg,reg,archive->finalRoot->chunks(),active->fieldLimits());
        check(bool(store));
        const auto restored=store->prepare(store->read(),head.tx,archive->finalRoot->tick(),{},active->owners());
        check(restored.error==F::PublishError::None);
        check(store->commit(restored.prepared,archive->finalRoot->tick())==F::PublishError::None);
        const auto old=store->read();check(W::rootHash(*old)==head.root);
        std::vector<A::j1prep::Removal> cells;
        for(const auto& c:req.cells)cells.push_back({c.address,c.expectedOwner,c.expectedSolid});
        auto c=A::j1prep::prepareRemoval(*store,old,1,4,cells,id.origin,archive->id.content.job+1,64*1024*1024,*active);
        check(c.error==A::j1prep::Error::None&&c.content);
        auto content=std::make_shared<J::ContentView>();
        auto& src=*c.content;
        content->id={req.key,4,5,archive->id.content.job+1,archive->id.content.geometryRevision+1,id.origin,{}};
        content->base=archive->finalRoot;content->unboundPreview=src.prepared.preview();
        content->geometry=src.geometry;content->render=src.render;
        content->totalCells=src.cells;content->totalRuns=src.runs;content->chargedBytes=src.chargedBytes;
        for(auto key:active->owners()){
            auto owner=content->unboundPreview->derived(key);check(bool(owner));
            content->owners.push_back({key,owner->owner,owner->dependencies});
        }
        for(const auto& item:src.sink)content->sink.push_back({item.first,item.second});
        for(const auto& f:src.invalidated)
            content->invalidated.push_back({f.owner.epoch,f.owner.key,f.halo,f.descriptor.a,f.descriptor.direction,id.origin.revision});
        std::sort(content->invalidated.begin(),content->invalidated.end(),A::j1prep::featureLess);
        content->id.digest=A::j1prep::canonicalDigest(*content);
        auto activation=map.reserve(live,content->id,np,nativeBase+int64_t(np),lead);
        check(activation&&activation->completedDomainTick==*accepted+lead&&activation->activationTick==*accepted+lead+1);
        check(pin->localActivation(*activation)==np+lead+1);
        A::j1prep::RemovalPlan removal;
        check(A::j1prep::removalPlan(*old,1,cells,removal,*active)==A::j1prep::Error::None);
        const auto final=store->prepare(old,5,activation->activationTick,removal.edits);
        check(final.error==F::PublishError::None);
        // The detached test produced two independently prepared roots.
        // Match the exact final immutable chunks/contours for codec input;
        // the canonical content hash must not change with the tick bind.
        content->unboundPreview=final.prepared.preview();
        check(A::j1prep::canonicalDigest(*content)==activation->content.digest);
        // Use the ordinary canonical field encoder and independent decoder
        // against the ACTUAL archived lease; no fake final receipt.
        J::BoundLease synthetic=std::make_shared<J::BoundView>(J::BoundView{*activation,content,final.prepared.preview()});
        auto newId=id;newId.domainEpoch=2;
        auto packet=C::Codec::encode(synthetic,W::Kind::Delta,*active,true);check(bool(packet));
        const auto decoded=C::Codec::decode(*packet,newId,archive->finalRoot,false);
        check(decoded.status==W::Status::Ok&&decoded.value);
        const auto successor=decoded.value->bound();
        check(successor->source->base==archive->finalRoot&&R::toolDomainEpoch(successor,&*pin)==2);
        check(successor->id.content.request.id==4&&successor->finalRoot->transaction()==5);
        auto boundary=R::VerifiedDomainBoundary::create(archive,head,id,newId,archived,live,base,nativeBase,3);
        check(bool(boundary)&&boundary->validateLive(successor,*meta));
        auto stale=*meta;stale.acceptedTick=np;
        check(!boundary->validateLive(successor,stale)&&!boundary->encodeBoundary(archive,successor,stale));
        auto wrong=*meta;wrong.key.scope.sessionEpoch=archived.session;
        check(!boundary->validateLive(successor,wrong));
        auto envelope=boundary->encodeBoundary(archive,successor,*meta);check(bool(envelope));
        auto result=R::DomainBoundaryRecord::decode(*envelope,archive,head,id,newId,archived,live,base,nativeBase,3);
        check(result&&result->receipt.tx==5&&result->metadata==*meta);
        const auto expected=result->receipt;
        // Real original journal I/O on an isolated scratch COPY.
        check(Q::fs::create_directory(scratch));
        for(int n=1;n<=4;++n)for(auto suffix:{".record",".commit",".manifest"}){
            auto name=std::to_string(n)+suffix;check(Q::fs::copy_file(dir/name,scratch/name));
        }
        const auto access=Q::P::Access::ServerInternal;
        auto physical=[](const Q::fs::path& p){return p.is_absolute()&&!Q::fs::is_symlink(p);};
        {
            Q::Journal journal(scratch,physical,id,bounds[0]->source->base,true,boundary);
            auto view=journal.recover(access,&head);check(view.status==Q::Status::Ok&&view.root->transaction()==4);
            Q::Receipt ack;
            check(journal.append(access,archive->finalRoot,successor,ack,Q::Fault::None,{},stale)==Q::Status::Invalid);
            check(!Q::fs::exists(scratch/"5.record"));
            check(journal.append(access,archive->finalRoot,successor,ack,Q::Fault::None,{},*meta)==Q::Status::Ok);
            check(ack==expected);
        }
        {
            Q::Journal journal(scratch,physical,id,bounds[0]->source->base,true,boundary);
            auto reopened=journal.recover(access,&expected);
            check(reopened.status==Q::Status::Ok&&!reopened.tail&&!reopened.needsManifest&&reopened.root->transaction()==5);
            check(reopened.highestRequest==4&&reopened.requests.size()==4&&reopened.sequenceHighwater(meta->key.scope)==1);
            check(reopened.lastRecord==expected.record&&reopened.ledger==expected.ledger);
            check(W::rootHash(*reopened.root)==expected.root);
            Q::Receipt duplicate;
            check(journal.append(access,archive->finalRoot,successor,duplicate,Q::Fault::None,{},*meta)==Q::Status::Duplicate&&duplicate==expected);
        }
        for(int n=1;n<=4;++n)for(auto suffix:{".record",".commit",".manifest"}){
            auto name=std::to_string(n)+suffix;check(read(dir/name)==read(scratch/name));
        }
        check(read(scratch/"5.record")==*envelope);
        std::cout<<"R3_TX5_TOOL_CLOCK_PASS "<<checks<<" checks; actual archived Tx4, new request4 Tx5, local NP="<<np
                 <<" durable accepted="<<*accepted<<" activation="<<activation->activationTick
                 <<" native="<<activation->nativeOutputFrame<<" cells="<<req.cells.size()
                 <<"; detached raster/codec and isolated original Journal reopen; NO UE/NP gameplay\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
