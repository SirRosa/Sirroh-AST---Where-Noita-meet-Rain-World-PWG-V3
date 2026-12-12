#include "Physics2D/GP020Terrain/J3J2HostCapture32.h"
#include "Physics2D/GP020Terrain/J3J2PartBridge32.h"
#include "WorldField/J3ReplicaOwnerA.h"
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

        namespace T=d32::terrain::j3;namespace X=T::gp050join;
        using namespace std::chrono;
        const auto now=X::Clock::time_point{}+seconds(1000);
        const X::Pin pin{{pwg::gp050::ExactIdentity("J2-I1K"),1,1,3,9},{1,{1,41},18},17,41,7,10};
        auto account=[&](size_t n){J::FieldAccounting a{};a.rootCount=3;a.contentCount=1;
            a.rootChargeBytes=active->cells()*sizeof(F::MaterialId)*3;a.contentChargeBytes=bounds[n]->source->chargedBytes;return a;};
        auto fence=std::make_shared<Q::RetentionFence>(id);
        C::Capture cap(id,{32*1024*1024,512*1024,3},fence);
        check(cap.capture(pin.scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
        check(cap.snapshot(pin.scope,payloads[0])==C::Result::Accepted);
        X::Sender sender(pin,id,cap,now);X::Receiver rx(pin,id,receipts[0],now);
        auto wrong=pin;wrong.connection.incarnation++;auto old=pin;old.scope.generation--;
        unsigned nativeCalls=0;bool nativeOK=true;
        // Transport-only native receipt fixture; actual native semantic
        // validation and committed barrier are MAIN-owned, not proven here.
        const Q::Bytes native{0x4e,0x50,0x39,1,2,3,4};
        auto verifier=[&](const X::Barrier& b,const J::Root& root,std::span<const uint8_t> bytes){
            ++nativeCalls;return nativeOK&&W::rootHash(*root)==b.ready.head.root&&Q::equal(bytes,native);
        };
        namespace Paced=X::paced;
        Paced::Ingress ingress(pin,rx);
        auto deliver=[&](X::Receiver& to,bool activation=false){
            size_t count=0;
            while(auto v=sender.peek(pin,now)){
                const auto h=v->header;Q::Bytes copy(v->bytes.begin(),v->bytes.end());
                auto future=h;future.id.serial++;
                check(to.part(pin,future,copy,verifier,now)==X::Result::Rejected);
                check(to.part(wrong,h,copy,verifier,now)==X::Result::Stale);
                check(to.part(old,h,copy,verifier,now)==X::Result::Stale);
                auto wire=Paced::logical(pin,h,copy);check(bool(wire)&&wire->size()==Paced::HeaderBytes+copy.size());
                auto body=Paced::payload(pin,h,*wire);check(body&&Q::equal(*body,copy));
                auto corrupt=*wire;corrupt[5]^=1;check(!Paced::payload(pin,h,corrupt));
                auto first=std::span<const uint8_t>(*wire).first(std::min<size_t>(512,wire->size()));
                check(ingress.push(wrong.connection,pin.scope,h,0,first,verifier,now).result==X::Result::Stale);
                check(ingress.push(pin.connection,old.scope,h,0,first,verifier,now).result==X::Result::Stale);
                check(ingress.push(pin.connection,pin.scope,future,0,first,verifier,now).result==X::Result::Rejected);
                X::Result r=X::Result::Rejected;
                for(size_t offset=0;offset<wire->size();){
                    const size_t n=std::min<size_t>(512,wire->size()-offset);
                    auto bytes=std::span<const uint8_t>(*wire).subspan(offset,n);
                    const bool final=offset+n==wire->size();
                    if(final)check(sender.sent(pin,h,now));
                    auto got=ingress.push(pin.connection,pin.scope,h,int32_t(offset),bytes,verifier,now);
                    r=got.result;
                    if(!final){
                        check(r==X::Result::Pending&&!got.ack&&ingress.active()&&!ingress.ready());
                        if(offset==0){
                            check(ingress.push(pin.connection,pin.scope,h,0,bytes,verifier,now).result==X::Result::Duplicate);
                            check(!ingress.push(pin.connection,pin.scope,h,8,bytes,verifier,now).ack);
                        }
                    }else{
                        check(got.ack==X::control::PartAck{h.id.serial,h.index}&&!ingress.active());
                    }
                    offset+=n;
                }
                check(r==(h.index+1==h.count?X::Result::Accepted:X::Result::Pending));
                check(ingress.push(pin.connection,pin.scope,h,0,first,verifier,now).result==X::Result::Stale);
                check(sender.ack(wrong,h.id.serial,h.index,now)==T::AckProgress::Ignored);
                check(sender.ack(pin,h.id.serial,h.index,now)==(h.index+1==h.count?T::AckProgress::Complete:T::AckProgress::Progress));
                ++count;
            }
            check(count!=0&&sender.wireCapacity()==0&&bool(to.prepared(pin))==activation);
        };
        check(!rx.ready(pin)&&!rx.prepared(pin)&&!sender.abort(wrong)&&!rx.abort(old));
        check(sender.pumpContent(pin,now)==X::Result::Accepted);deliver(rx);
        auto initial=rx.ready(pin);check(bool(initial)&&initial->head==receipts[0]);
        check(sender.acceptReady(*initial,receipts[0],now)==X::Result::Accepted);
        check(sender.acceptReady(*initial,receipts[0],now)==X::Result::Duplicate);
        for(size_t n=1;n<4;++n)check(cap.observe(pin.scope,bounds[n],receipts[n],payloads[n])==C::Result::Accepted);
        check(sender.acceptReady(*initial,receipts[3],now)==X::Result::Rejected);
        for(size_t n=1;n<4;++n){
            check(sender.pumpContent(pin,now)==X::Result::Accepted);deliver(rx);
            check(rx.ready(pin)->head==receipts[n]&&!rx.prepared(pin));
        }
        auto ready=rx.ready(pin);check(bool(ready)&&ready->head==receipts[3]);
        namespace Ctrl=X::control;
        auto readyWire=Ctrl::encodeReady(*ready,id);
        check(bool(readyWire)&&readyWire->size()<=Ctrl::MaxBytes);
        auto decoded=Ctrl::decodeReady(*readyWire,pin,pin.connection,id);
        check(decoded&&*decoded==*ready);
        for(size_t n=0;n<readyWire->size();++n)
            check(!Ctrl::decodeReady(std::span<const uint8_t>(*readyWire).first(n),pin,pin.connection,id));
        auto trailing=*readyWire;trailing.push_back(0);
        check(!Ctrl::decodeReady(trailing,pin,pin.connection,id));
        auto badWire=*readyWire;badWire[4]++;check(!Ctrl::decodeReady(badWire,pin,pin.connection,id));
        badWire=*readyWire;badWire[7]=1;check(!Ctrl::decodeReady(badWire,pin,pin.connection,id));
        badWire=*readyWire;badWire[8]=81;check(!Ctrl::decodeReady(badWire,pin,pin.connection,id));
        badWire=*readyWire;badWire.back()^=1;check(!Ctrl::decodeReady(badWire,pin,pin.connection,id));
        badWire.assign(Ctrl::MaxBytes+1,0);check(!Ctrl::decodeReady(badWire,pin,pin.connection,id));
        auto foreign=pin.connection;foreign.incarnation++;check(!Ctrl::decodeReady(*readyWire,pin,foreign,id));
        foreign=pin.connection;foreign.principal.subject++;check(!Ctrl::decodeReady(*readyWire,pin,foreign,id));
        auto stale=pin;stale.scope.serial++;check(!Ctrl::decodeReady(*readyWire,stale,pin.connection,id));
        stale=pin;stale.scope.generation++;check(!Ctrl::decodeReady(*readyWire,stale,pin.connection,id));
        stale=pin;stale.scope.session=pwg::gp050::ExactIdentity("new-session");check(!Ctrl::decodeReady(*readyWire,stale,pin.connection,id));
        stale=pin;stale.pawnGeneration++;check(!Ctrl::decodeReady(*readyWire,stale,pin.connection,id));
        stale=pin;stale.firstWireSerial++;check(!Ctrl::decodeReady(*readyWire,stale,pin.connection,id));
        stale=pin;stale.player++;check(!Ctrl::decodeReady(*readyWire,stale,pin.connection,id));
        stale=pin;stale.scope.field++;check(!Ctrl::decodeReady(*readyWire,stale,pin.connection,id));
        auto altered=*ready;altered.content.activationTick++;check(!Ctrl::encodeReady(altered,id));
        altered=*ready;altered.wireSerial=pin.firstWireSerial-1;check(!Ctrl::encodeReady(altered,id));
        altered=*ready;altered.head.tx++;check(!Ctrl::encodeReady(altered,id));
        const Ctrl::PartAck ack{ready->wireSerial,0};
        auto ackBytes=Ctrl::encodePartAck(pin,ack);check(bool(ackBytes));
        check(Ctrl::decodePartAck(*ackBytes,pin,pin.connection)==ack);
        check(!Ctrl::decodeReady(*ackBytes,pin,pin.connection,id));
        check(!Ctrl::decodePartAck(*readyWire,pin,pin.connection));
        check(!Ctrl::decodePartAck(*ackBytes,pin,foreign));
        check(!Ctrl::encodePartAck(pin,{pin.firstWireSerial-1,0}));
        check(!Ctrl::encodePartAck(pin,{pin.firstWireSerial,uint16_t(T::transport::parts(X::Profile))}));
        for(size_t n=0;n<ackBytes->size();++n)
            check(!Ctrl::decodePartAck(std::span<const uint8_t>(*ackBytes).first(n),pin,pin.connection));
        check(!sender.readyAccepted(*ready,receipts[3],now));
        auto wrongReady=*ready;wrongReady.head.root[0]^=1;
        check(sender.acceptReady(wrongReady,receipts[3],now)==X::Result::Rejected);
        check(sender.acceptReady(*decoded,receipts[3],now)==X::Result::Accepted);
        check(sender.readyAccepted(*ready,receipts[3],now));
        namespace O=T::j2owner;
        const O::Scope ownerScope{pin.scope,{pin.connection,1,2,3},pin.player,91,
            T::ProductJoinPin{pin.connection,42,pin.pawnGeneration,now+seconds(30)}};
        auto ownerCut=O::ContentPin::ready(ownerScope,cap,sender,*ready,bounds[3],receipts[3],id,now);
        check(bool(ownerCut)&&ownerCut->scope().generation()==7);
        check(!O::ContentPin::captured(ownerScope,cap,ready->head,bounds[3],receipts[3],id,ownerScope.product->deadline,now));
        check(ownerCut->scope().transfer.generation==3&&ownerCut->scope().product->serial==42);
        auto wrongOwner=ownerScope;wrongOwner.product->generation++;
        check(!O::ContentPin::ready(wrongOwner,cap,sender,*ready,bounds[3],receipts[3],id,now));
        wrongOwner=ownerScope;wrongOwner.possession.connection.incarnation++;
        check(!O::ContentPin::ready(wrongOwner,cap,sender,*ready,bounds[3],receipts[3],id,now));
        check(!O::ContentPin::ready(ownerScope,cap,sender,*ready,bounds[3],receipts[3],id,now+seconds(31)));
        check(!O::ContentPin::ready(ownerScope,cap,sender,*ready,bounds[2],receipts[3],id,now));
        C::Capture otherCapture(id,{32*1024*1024,512*1024,3},fence);
        check(otherCapture.capture(pin.scope,bounds[3],receipts[3],account(3))==C::Result::Accepted);
        auto otherSnapshot=C::Codec::encode(bounds[3],W::Kind::Snapshot,*active,true);
        check(bool(otherSnapshot)&&otherCapture.snapshot(pin.scope,std::make_shared<const Q::Bytes>(*otherSnapshot))==C::Result::Accepted);
        check(!O::ContentPin::ready(ownerScope,otherCapture,sender,*ready,bounds[3],receipts[3],id,now));
        check(otherCapture.release(pin.scope));
        auto hold=cap.retentionHold();check(bool(hold)&&hold->minimum()==1);
        check(!fence->freeze());
        check(!sender.readyAccepted(wrongReady,receipts[3],now));
        check(!sender.readyAccepted(*ready,receipts[2],now));
        check(!sender.readyAccepted(*ready,receipts[3],now+seconds(31)));
        check(!sender.ownerCommitted()&&!rx.prepared(pin)&&nativeCalls==0);
        X::Barrier b{*ready,bounds[3]->id.activationTick+1,19,bounds[3]->id.nativeOutputFrame+1,T::payloadHash(native)};
        auto barrierWire=Ctrl::encodeBarrier(b,id);check(bool(barrierWire)&&barrierWire->size()<=Ctrl::MaxBytes);
        auto decodedBarrier=Ctrl::decodeBarrier(*barrierWire,pin,pin.connection,id);
        check(decodedBarrier&&*decodedBarrier==b);
        for(size_t n=0;n<barrierWire->size();++n)
            check(!Ctrl::decodeBarrier(std::span<const uint8_t>(*barrierWire).first(n),pin,pin.connection,id));
        auto bad=b;bad.nativeDigest={};check(!Ctrl::encodeBarrier(bad,id));
        bad=b;bad.nativeOutputFrame=0;check(!Ctrl::encodeBarrier(bad,id));
        bad=b;bad.nativeOutputFrame=int64_t(INT32_MAX)+1;check(!Ctrl::encodeBarrier(bad,id));
        bad=b;bad.domainTick=b.ready.content.activationTick-1;check(!Ctrl::encodeBarrier(bad,id));
        check(!Ctrl::decodeBarrier(*readyWire,pin,pin.connection,id));
        check(!Ctrl::decodeBarrier(*barrierWire,pin,foreign,id));
        bad=b;bad.ready.head.root[0]^=1;
        check(!rx.expectBarrier(bad,now)&&!sender.prepareBarrier(bad,native,receipts[3],now));
        check(sender.prepareBarrier(b,native,receipts[3],now)&&sender.barrierPrepared(pin,b,receipts[3],now));
        check(!sender.peek(pin,now)&&!sender.ownerCommitted());
        // Simulated actual owner publication, then independently trusted AP announcement.
        check(sender.ownerPublished(pin,&b,receipts[3],now)==X::Result::Accepted&&sender.ownerCommitted());
        check(ingress.expectBarrier(*decodedBarrier,now)&&!rx.prepared(pin)&&!rx.ready(pin));
        check(!sender.finish(b,now)&&!sender.completed()&&!rx.completed());deliver(rx,true);
        auto prep=rx.prepared(pin);check(bool(prep)&&prep->lastWireSerial==14&&prep->barrier==b);
        check(W::rootHash(*prep->root)==receipts[3].root&&nativeCalls==1);
        check(prep->verified&&prep->verified->bound()->finalRoot==prep->root);
        check(prep->verified->bound()->id==bounds[3]->id);
        check(prep->verified->kind()==W::Kind::Delta&&prep->verified->expectedLocal());
        check(prep->initial&&prep->initial->bound()==prep->verified->bound()&&
              prep->initial->kind()==W::Kind::Snapshot&&!prep->initial->expectedLocal());
        auto canonical=C::Codec::encode(prep->initial->bound(),W::Kind::Snapshot,*active,true);
        check(canonical&&W::hash(*canonical)==prep->initial->packetHash());
        check(!F::a2::J3ReplicaOwner::create(prep->verified,true,{},*active));
        auto replica=F::a2::J3ReplicaOwner::create(prep->initial,true,{},*active);
        check(bool(replica)&&!replica->committedRoot());
        check(replica->stage(prep->initial)==J::Code::Ok&&replica->stagedBound()==prep->verified->bound());
        check(!replica->committedRoot()); // still no native permit or display
        replica->discard();
        check(!replica->stagedBound()&&!replica->committedRoot());
        check(!sender.readyAccepted(*ready,receipts[3],now));
        check(!rx.finish(bad,now)&&!sender.finish(bad,now)&&!rx.completed()&&!sender.completed());
        check(cap.open()&&rx.finish(b,now)&&sender.finish(b,now)&&!cap.open()&&!cap.retainedMinTx());
        check(!cap.chargedBytes()&&!rx.wireCapacity()&&!rx.prepared(pin));
        const auto& hostDone=sender.completed();const auto& clientDone=rx.completed();
        check(hostDone&&clientDone&&hostDone->terminal()==clientDone->terminal()&&hostDone->barrier()==b);
        T::gp050::SubscriptionFence hostFence,clientFence;
        auto init=[&](auto& fence){return fence.BeginSubscription(1,1,*active,active->owners(),active->resident());};
        check(init(hostFence)&&init(clientFence));
        T::TransferRecovery recovery(X::Profile);
        pwg::j3pace::ProgressWindow progress;
        const auto terminal=hostDone->terminal();
        check(terminal.id.serial==14&&terminal.id.transaction==4);
        auto foreignPin=pin;foreignPin.connection.incarnation++;
        check(!hostDone->adoptHost(foreignPin,b,id,hostFence));
        auto wrongIdentity=id;wrongIdentity.config.seed++;
        check(!hostDone->adoptHost(pin,b,wrongIdentity,hostFence));
        check(!clientDone->adoptHost(pin,b,id,hostFence));
        check(!hostDone->adoptClient(pin,b,id,clientFence,recovery,progress,now));
        check(!clientDone->adoptClient(pin,bad,id,clientFence,recovery,progress,now));
        check(!clientFence.highSerial()&&!recovery.current()&&!progress.transaction());
        T::TransferRecovery legacy;
        check(!clientDone->adoptClient(pin,b,id,clientFence,legacy,progress,now));
        check(!clientFence.highSerial()&&!legacy.current()&&!progress.transaction());
        check(hostDone->adoptHost(pin,b,id,hostFence));
        check(clientDone->adoptClient(pin,b,id,clientFence,recovery,progress,now));
        check(hostFence.highSerial()==14&&clientFence.highSerial()==14&&recovery.current()==14);
        check(hostFence.generation()==pin.scope.generation&&clientFence.firstSerial()==pin.firstWireSerial);
        check(!hostFence.needsSnapshot()&&!clientFence.needsSnapshot()&&progress.transaction()==4&&!progress.pending());
        check(!hostDone->adoptHost(pin,b,id,hostFence)&&!clientDone->adoptClient(pin,b,id,clientFence,recovery,progress,now));
        using SA=T::gp050::SubscriptionAdmission;
        check(hostFence.classifyWire(13)==SA::Stale&&hostFence.classifyWire(15)==SA::Next&&hostFence.classifyWire(16)==SA::Rejected);
        check(recovery.classify(14)==T::TransferRecovery::Admit::Stale&&recovery.classify(15)==T::TransferRecovery::Admit::New);
        auto nextEnvelope=T::gp050::TransferEnvelope{5,terminal.total,terminal.count,terminal.digest};
        check(hostFence.observeWire(15,nextEnvelope)&&clientFence.observeWire(15,nextEnvelope)&&recovery.start(15,now));
        pwg::j3pace::Key nextKey{17,1,41,7,int32_t(terminal.total),15,5,0,terminal.count,terminal.digest,X::Profile};
        const int32_t nextTotal=pwg::j3pace::LogicalHeader+int32_t(std::min<size_t>(T::PartMax,terminal.total));
        check(progress.observe(nextKey,nextTotal,0,std::min(512,nextTotal),true,true,now));
        check(progress.pending()&&progress.serial()==15&&progress.transaction()==5);
        check(!progress.observe(nextKey,nextTotal,0,std::min(512,nextTotal),true,true,now));
        check(!fence->freeze()); // detached consumer still holds the shared fence
        hold.reset();
        auto freeze=fence->freeze();check(bool(freeze));freeze.reset();
        auto cp=X::encode(pin,id,10,X::Kind::Checkpoint,nullptr,receipts[0],bounds[0]->id,*payloads[0]);check(bool(cp));
        auto gap=X::encode(pin,id,11,X::Kind::Tail,&receipts[1],receipts[2],bounds[2]->id,*payloads[2]);check(bool(gap));
        auto feed=[&](X::Receiver& r,const Q::Bytes& data,const X::Pin& p,uint64_t serial,uint64_t tx){
            X::Result result=X::Result::Pending;
            check(T::emitField(p.id(serial-p.firstWireSerial,tx),data,[&](auto h,auto bytes){result=r.part(p,h,bytes,verifier,now);return true;},X::Profile));
            return result;
        };
        // An expired prepared receiver cannot mint a terminal proof.
        X::Receiver expiredRx(pin,id,receipts[0],now);
        check(feed(expiredRx,*cp,pin,10,1)==X::Result::Accepted);
        auto expReady=expiredRx.ready(pin);check(bool(expReady));
        X::Barrier expBarrier{*expReady,bounds[0]->id.activationTick+1,19,bounds[0]->id.nativeOutputFrame+1,T::payloadHash(native)};
        auto expBytes=X::encode(pin,id,11,X::Kind::Activation,nullptr,receipts[0],bounds[0]->id,native,&expBarrier);
        check(expBytes&&expiredRx.expectBarrier(expBarrier,now));
        check(feed(expiredRx,*expBytes,pin,11,1)==X::Result::Accepted&&expiredRx.prepared(pin));
        check(!expiredRx.finish(expBarrier,now+seconds(30))&&!expiredRx.completed()&&expiredRx.state()==X::State::Aborted);
        X::Receiver missing(pin,id,receipts[0],now);
        check(feed(missing,*gap,pin,11,3)==X::Result::Rejected&&!missing.ready(pin));
        check(!missing.poll(pin,now+seconds(31))&&missing.state()==X::State::Aborted);
        X::Receiver gapRx(pin,id,receipts[0],now);
        check(feed(gapRx,*cp,pin,10,1)==X::Result::Accepted);
        check(feed(gapRx,*gap,pin,11,3)==X::Result::Rejected&&gapRx.ready(pin)->head==receipts[0]);
        auto malformed=*cp;malformed[4]++;
        X::Receiver malformedRx(pin,id,receipts[0],now);
        check(feed(malformedRx,malformed,pin,10,1)==X::Result::Abort&&!malformedRx.wireCapacity());
        auto other=receipts[0];other.record[0]^=1;
        X::Receiver wrongRx(pin,id,other,now);
        check(feed(wrongRx,*cp,pin,10,1)==X::Result::Abort&&!wrongRx.prepared(pin));
        auto next=pin;next.scope.generation++;next.scope.serial++;next.firstWireSerial=15;
        X::Receiver newRx(next,id,receipts[0],now);
        check(!newRx.abort(pin)&&!newRx.poll(pin,now));
        auto cp2=X::encode(next,id,15,X::Kind::Checkpoint,nullptr,receipts[0],bounds[0]->id,*payloads[0]);check(bool(cp2));
        check(feed(newRx,*cp2,next,15,1)==X::Result::Accepted);
        check(!newRx.abort(pin)&&newRx.ready(next).has_value()&&newRx.abort(next)&&!newRx.ready(next));
        // Real owner retention released on disconnect before activation.
        C::Capture cap2(id,{32*1024*1024,512*1024,3});
        check(cap2.capture(next.scope,bounds[0],receipts[0],account(0))==C::Result::Accepted);
        check(cap2.snapshot(next.scope,payloads[0])==C::Result::Accepted);
        X::Sender cancelled(next,id,cap2,now);
        check(cancelled.pumpContent(next,now)==X::Result::Accepted&&cap2.retainedMinTx()==1);
        check(!cancelled.abort(pin)&&cap2.open());
        check(cancelled.abort(next)&&!cap2.open()&&!cancelled.wireCapacity()&&!cancelled.ownerCommitted());
        // Actual host capture from the CURRENT published Tx2, not Tx1
        // or bytes from the departed client. Deadline starts at Login.
        const T::ProductJoinPin product{pin.connection,pin.scope.serial,pin.pawnGeneration,now+seconds(30)};
        const T::PeerPossession possession{pin.connection,1,2,3};
        const T::j2owner::Scope scope{pin.scope,possession,pin.player,12,product};
        auto ownerFence=std::make_shared<Q::RetentionFence>(id);
        check(!X::HostCapture::open(scope,pin,id,bounds[1],receipts[1],account(1),{},now));
        auto wrongReceipt=receipts[1];wrongReceipt.root[0]^=1;
        check(!X::HostCapture::open(scope,pin,id,bounds[1],wrongReceipt,account(1),ownerFence,now));
        auto badScope=scope;badScope.product->serial++;
        check(!X::HostCapture::open(badScope,pin,id,bounds[1],receipts[1],account(1),ownerFence,now));
        check(!X::HostCapture::open(scope,pin,id,bounds[1],receipts[1],account(1),ownerFence,now+seconds(30)));
        auto holdRotation=ownerFence->freeze();check(bool(holdRotation));
        check(!X::HostCapture::open(scope,pin,id,bounds[1],receipts[1],account(1),ownerFence,now));
        holdRotation.reset();
        auto hc=X::HostCapture::open(scope,pin,id,bounds[1],receipts[1],account(1),ownerFence,now+seconds(5));
        check(hc&&hc->active()&&hc->latest()==bounds[1]&&hc->capture().retainedMinTx()==2);
        check(hc->sender().expiresAt()==product.deadline&&!ownerFence->freeze());
        auto badProduct=product;badProduct.serial++;
        auto badPossession=possession;badPossession.pawn++;
        check(!hc->publication(badProduct,possession,bounds[2],receipts[2],now+seconds(5)));
        check(!hc->publication(product,badPossession,bounds[2],receipts[2],now+seconds(5)));
        check(hc->active()&&hc->capture().head()==receipts[1]);
        X::Receiver catchup(pin,id,receipts[1],now+seconds(5));
        auto sendCurrent=[&](){
            unsigned parts=0;
            while(auto part=hc->sender().peek(pin,now+seconds(5))){
                const auto h=part->header;Q::Bytes b(part->bytes.begin(),part->bytes.end());
                check(hc->sender().sent(pin,h,now+seconds(5)));
                check(catchup.part(pin,h,b,verifier,now+seconds(5))==
                   (h.index+1==h.count?X::Result::Accepted:X::Result::Pending));
                check(hc->sender().ack(pin,h.id.serial,h.index,now+seconds(5))==
                   (h.index+1==h.count?T::AckProgress::Complete:T::AckProgress::Progress));
                ++parts;
            }
            check(parts>0);
        };
        check(hc->pump(product,possession,now+seconds(5))==X::Result::Accepted);sendCurrent();
        auto head2=catchup.ready(pin);check(head2&&head2->head==receipts[1]);
        check(hc->sender().acceptReady(*head2,receipts[1],now+seconds(5))==X::Result::Accepted);
        auto cut2=hc->ready(*head2,bounds[1],receipts[1],now+seconds(5));check(bool(cut2));
        check(hc->publication(product,possession,bounds[2],receipts[2],now+seconds(5)));
        check(!hc->ready(*head2,bounds[1],receipts[1],now+seconds(5)));
        check(hc->publication(product,possession,bounds[2],receipts[2],now+seconds(5)));
        check(hc->publication(product,possession,bounds[3],receipts[3],now+seconds(5)));
        for(unsigned n=0;n<2;++n){
            check(hc->pump(product,possession,now+seconds(5))==X::Result::Accepted);sendCurrent();
        }
        auto head4=catchup.ready(pin);check(head4&&head4->head==receipts[3]);
        check(hc->sender().acceptReady(*head4,receipts[3],now+seconds(5))==X::Result::Accepted);
        check(bool(hc->ready(*head4,bounds[3],receipts[3],now+seconds(5))));
        check(!hc->cancel(badProduct,possession)&&!hc->cancel(product,badPossession));
        check(hc->pump(product,possession,now+seconds(30))==X::Result::Abort&&!hc->active()&&!hc->capture().open());
        check(bool(ownerFence->freeze()));
        // Skipping a published Tx or observing an equal receipt with a
        // substituted bound invalidates only this exact transfer.
        auto gapHost=X::HostCapture::open(scope,pin,id,bounds[1],receipts[1],account(1),ownerFence,now);
        check(gapHost&&!gapHost->publication(product,possession,bounds[3],receipts[3],now)&&!gapHost->active());
        auto sameHost=X::HostCapture::open(scope,pin,id,bounds[1],receipts[1],account(1),ownerFence,now);
        check(sameHost&&!sameHost->publication(product,possession,bounds[0],receipts[1],now)&&!sameHost->active());
        auto cancelHost=X::HostCapture::open(scope,pin,id,bounds[1],receipts[1],account(1),ownerFence,now);
        check(cancelHost&&cancelHost->cancel(product,possession)&&!cancelHost->active()&&bool(ownerFence->freeze()));
        std::cout<<"J2_ACTUAL_I1K_TRANSPORT_PASS "<<checks<<" checks; actual checkpoint Tx1 tail Tx2-4, exact root/receipt, simulated barrier/native verification only\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
