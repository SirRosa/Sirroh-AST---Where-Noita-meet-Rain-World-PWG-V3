#include "Physics2D/GP020Terrain/J2OwnerBarrier32.h"
// The AP extension is a distinct compile target, blocked by the known
// CP35 JointRuntime C2039. The independent seal test needs no such include.
#if defined(PWG_GP050_PRODUCT_REPLICA_TEST)
#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#endif
#include "Physics2D/GP020Terrain/JointBoundary32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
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
struct TestBatch:F::a2::J1RenderOwner::Batch{};
struct TestBackend:F::a2::J1RenderOwner::Backend {
    using R=F::a2::J1RenderOwner;
    uint64_t frame=0;
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<TestBatch>()};}
    J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
    J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++frame;return J::Code::Ok;}
    J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
    J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
    J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
int main(int argc,char** argv){
    try{
        size_t checks=0;
        auto check=[&](bool v,const std::source_location where=std::source_location::current()){if(!v)throw std::runtime_error("check "+std::to_string(checks+1)+" line "+std::to_string(where.line()));++checks;};
        check(argc==2||(argc==3&&std::string_view(argv[2])=="--content-only"));Q::fs::path dir(argv[1]);
        auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});
        F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847; // actual host-ready.json effective seed, not launch override 0
        auto active=F::a2::scaledfixture::SelectFixture(cfg,128);check(bool(reg)&&bool(active));
        W::Identity id{cfg,reg,1,1,{{0,0},1,2},*active,true};check(id.valid());
        // Independently pinned actual J1B acknowledged record/root chain, not
        // merely hashes obtained from the input directory under test.
        const std::array<std::string_view,4> records{
            "99595806e0709635e86c6ef83b228703603c9c57587570b63dedf8b4cf83d71f",
            "f17bf41be5d4c7d87d9777a2d118fa307849560f1bcf9f6fa99eace5036cfe34",
            "1a49734238c61310ec0cacf2118cfe654fab9e3da6590b325e0c212862981fb7",
            "c186bf9a5dbe271a5779806378f31fa496ad8335631a41960bd43f9abe8c257a"};
        const std::array<std::string_view,4> roots{
            "c6e8b0ff47dc28ce0eac56aa5416765cc2adec1969c067b8d12552bd4fd429f0",
            "e01b632fa02fe959205f2a4f5b264c5b24b3d2f0081387ec3a39daac7f40528e",
            "4a0e8e552d6f0843564574a02c3788e62234586997092e3bbba38bd5007570f8",
            "be6ccc4e612cd7dbf425507a9edfa5c130d989f57e797bc1033f37295a64423a"};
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


        namespace T=d32::terrain::j3;namespace O=T::j2owner;namespace D=d32;
        const auto now=O::Clock::now(),deadline=now+std::chrono::seconds(30);
        const O::Scope scope{{pwg::gp050::ExactIdentity("J2-owner-portable"),1,1,7,9},
            {{1,{9,2},3},4,5,6},41,91};
        const C::Budget budget{32*1024*1024,512*1024,3};
        J::FieldAccounting accounting{};accounting.rootCount=3;accounting.contentCount=1;
        accounting.rootChargeBytes=active->cells()*sizeof(F::MaterialId)*3;
        accounting.contentChargeBytes=bounds[0]->source->chargedBytes;
        C::Capture capture(id,budget);
        check(capture.capture(scope.transfer,bounds[0],receipts[0],accounting)==C::Result::Accepted);
        check(!O::ContentPin::captured(scope,capture,receipts[0],bounds[0],receipts[0],id,deadline,now));
        check(capture.snapshot(scope.transfer,payloads[0])==C::Result::Accepted);
        auto first=O::ContentPin::captured(scope,capture,receipts[0],bounds[0],receipts[0],id,deadline,now);
        check(bool(first)&&first->matches(scope,bounds[0],receipts[0],now));
        for(size_t n=1;n<4;++n)check(capture.observe(scope.transfer,bounds[n],receipts[n],payloads[n])==C::Result::Accepted);
        C::Stage stage(id);check(stage.start(scope.transfer,capture.baseReceipt(),*capture.snapshotBytes()));
        for(const auto& row:capture.tail())check(stage.apply(scope.transfer,row)==C::Result::Accepted);
        check(stage.head()==receipts[3]);
        auto pin=O::ContentPin::captured(scope,capture,stage.head(),bounds[3],receipts[3],id,deadline,now);
        check(bool(pin)&&pin->matches(scope,bounds[3],receipts[3],now));
        check(!first->matches(scope,bounds[3],receipts[3],now));
        check(!O::ContentPin::captured(scope,capture,receipts[2],bounds[3],receipts[3],id,deadline,now));
        check(!O::ContentPin::captured(scope,capture,receipts[3],bounds[2],receipts[3],id,deadline,now));
        check(!O::ContentPin::captured(scope,capture,receipts[3],bounds[3],receipts[2],id,deadline,now));
        check(!O::ContentPin::captured(scope,capture,receipts[3],bounds[3],receipts[3],id,deadline,deadline));
        auto wrong=scope;wrong.transfer.generation++;
        check(!O::ContentPin::captured(wrong,capture,receipts[3],bounds[3],receipts[3],id,deadline,now));
        check(!pin->matches(wrong,bounds[3],receipts[3],now));
        wrong=scope;wrong.possession.connection.incarnation++;check(!pin->matches(wrong,bounds[3],receipts[3],now));
        wrong=scope;wrong.possession.pawn++;check(!pin->matches(wrong,bounds[3],receipts[3],now));
        wrong=scope;wrong.transfer.serial++;check(!pin->matches(wrong,bounds[3],receipts[3],now));
        wrong=scope;wrong.transfer.session=pwg::gp050::ExactIdentity("other");check(!pin->matches(wrong,bounds[3],receipts[3],now));
        check(!pin->matches(scope,bounds[3],receipts[3],deadline));
        check(pin->matchesIdentity(scope,bounds[3],receipts[3])); // actor cleanup may cross deadline
        auto copied=std::make_shared<J::BoundView>(*bounds[3]);check(!pin->matches(scope,copied,receipts[3],now));
        auto receipt=receipts[3];receipt.record[0]^=1;check(!pin->matches(scope,bounds[3],receipt,now));
        check(!O::ContentPin::legacy(scope,bounds[3],*active,deadline,now));
        check(capture.release(scope.transfer));
        check(!O::ContentPin::captured(scope,capture,stage.head(),bounds[3],receipts[3],id,deadline,now));
        std::cout<<"J2_OWNER_CONTENT_PASS "<<checks<<" checks; actual J1B Tx1-4; no native barrier acceptance\\n";
        if(argc==3)return 0;
        // A real authoritative field boundary creates shapes directly in
        // native metres. The cold staging constructor's cm->m round trip
        // was NOT equivalent to that path (CP39 failure retained).
        auto field=F::a2::J1FieldOwner::create(cfg,reg,bounds[0]->source->base->chunks(),1,
            [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,*active);
        check(bool(field));auto base=field->diagnosticRoot();
        check(W::rootHash(*base)==W::rootHash(*bounds[0]->source->base));
        auto world=std::make_unique<D::World>(1);
        D::Key h{1,1},r{1,2};
        check(world->capsule(h,{-650,126},30,86,80)&&world->capsule(r,{650,126},30,86,80));
        check(world->setPawn(h)&&world->setPawn(r));
        D::Session session(*world,1,{h,r});D::Coordinator clock(session,1,bounds[0]->id.nativeOutputFrame);
        F::a2::J1RenderOwner renderer(std::make_unique<TestBackend>(),*active);
        const auto limits=F::a2::scaledfixture::FixtureLimits(*active);
        D::terrain::JointBoundary boundary(clock,*field,renderer,base,limits,*active);
        check(field->beginInitial(1,id.origin,limits).code==J::Code::Pending);
        J::CandidateResult candidate;
        auto until=O::Clock::now()+std::chrono::seconds(10);
        do{
            check(O::Clock::now()<until);
            candidate=field->poll({17,1,1,0});
            if(candidate.code==J::Code::Pending)std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }while(candidate.code==J::Code::Pending);
        check(candidate.code==J::Code::Ok&&candidate.lease);
        auto render=renderer.stage(candidate.lease);check(render.code==J::Code::Ok&&render.token);
        std::vector<D::Event> events;
        auto step=boundary.step(clock.nextNative(),candidate.lease,render.token.get(),events);
        check(step.stepped&&step.committed&&boundary.healthy());
        auto bundle=boundary.committed();check(bool(bundle));
        auto actualBound=bundle->bound;
        check(actualBound->id==bounds[0]->id&&W::rootHash(*actualBound->finalRoot)==receipts[0].root);
        auto closure=T::GeometryClosure::deriveVerified(actualBound,*active);check(bool(closure));
        D::topology::Registry regNative;regNative.geometryRevision=actualBound->id.content.geometryRevision;
        regNative.originId=actualBound->id.content.origin.revision;regNative.transportProfile=closure->transportProfile();
        regNative.terrain=bundle->keys;
        regNative.bodies={h,r};regNative.members={{40,6,h,0,{h,0,0,false},0},{41,7,r,0,{r,0,0,false},0}};
        auto seed=D::topology::AuthorityReceipt::capture(clock,regNative,41);check(bool(seed));
        D::wire::Packet packet{closure->stamp(),*seed,{}};
        T::Roster roster{{{40,6,h,30,86,80},{41,7,r,30,86,80}}};
        auto actualScope=scope;actualScope.capsule=r.id;
        C::Capture oneCapture(id,budget);check(oneCapture.capture(actualScope.transfer,actualBound,receipts[0],accounting)==C::Result::Accepted);
        check(oneCapture.snapshot(actualScope.transfer,payloads[0])==C::Result::Accepted);
        auto cut=O::ContentPin::captured(actualScope,oneCapture,receipts[0],actualBound,receipts[0],id,deadline,now);
        check(bool(cut));
        auto seal=[&](const O::Scope& a,const J::BoundLease& b,const J::ActivationId& staged,const T::Roster& members,const D::wire::Packet& p,int64_t native){
            return cut->seal(a,b,receipts[0],staged,*active,clock,*world,native,members,p,D::wire::Profile::Legacy,D::wire::TraversalReceipt::Disabled,&oneCapture,O::Clock::now(),&regNative);
        };
        check(cut->matches(actualScope,actualBound,receipts[0]));
        check(T::matchesCapsuleMembers(packet.seed,roster,41));
        check(closure->matches(packet));
        check(bool(D::wire::encode(packet,D::wire::Profile::Legacy,closure->transportProfile())));
        auto sealed=seal(actualScope,actualBound,actualBound->id,roster,packet,clock.nextNative());
        check(bool(sealed));check(sealed->frame==clock.tick()&&sealed->nativeOutput==clock.nextNative()-1&&sealed->nextNative==clock.nextNative());
        check(sealed->authorityDigest==W::hash(sealed->authority)&&sealed->durable==receipts[0]);
        auto actualNative=O::ContentPin::captureNative(actualBound,*active,clock,regNative,41);
        check(bool(actualNative));
        auto nativeBytes=D::wire::encode(*actualNative,D::wire::Profile::Legacy,closure->transportProfile());
        check(nativeBytes&&*nativeBytes==sealed->authority);
        auto forgedPose=packet;
        forgedPose.seed.bodies.front().pose.p.x+=1;
        check(closure->matches(forgedPose));
        check(!seal(actualScope,actualBound,actualBound->id,roster,forgedPose,clock.nextNative()));
        auto badRegistry=regNative;badRegistry.bodies.pop_back();
        check(!O::ContentPin::captureNative(actualBound,*active,clock,badRegistry,41));
        badRegistry=regNative;badRegistry.members.front().last.targetX=1;
        check(!O::ContentPin::captureNative(actualBound,*active,clock,badRegistry,41));
        badRegistry=regNative;badRegistry.geometryRevision++;
        check(!O::ContentPin::captureNative(actualBound,*active,clock,badRegistry,41));
        check(!cut->seal(actualScope,actualBound,receipts[0],actualBound->id,*active,clock,*world,clock.nextNative(),
                         roster,packet,D::wire::Profile::Legacy,D::wire::TraversalReceipt::Disabled,&oneCapture));
        auto bad=packet;bad.seed.frame++;check(!seal(actualScope,actualBound,actualBound->id,roster,bad,clock.nextNative()));
        bad=packet;bad.seed.nativeOrigin++;check(!seal(actualScope,actualBound,actualBound->id,roster,bad,clock.nextNative()));
        bad=packet;bad.seed.epoch++;check(!seal(actualScope,actualBound,actualBound->id,roster,bad,clock.nextNative()));
        bad=packet;bad.seed.revision++;check(!seal(actualScope,actualBound,actualBound->id,roster,bad,clock.nextNative()));
        bad=packet;bad.geometry.digest[0]^=1;check(!seal(actualScope,actualBound,actualBound->id,roster,bad,clock.nextNative()));
        auto badRoster=roster;badRoster[1].generation++;check(!seal(actualScope,actualBound,actualBound->id,badRoster,packet,clock.nextNative()));
        check(!seal(actualScope,actualBound,actualBound->id,roster,packet,clock.nextNative()+1));
        check(!seal(actualScope,actualBound,bounds[1]->id,roster,packet,clock.nextNative()));
        check(!seal(actualScope,bounds[1],actualBound->id,roster,packet,clock.nextNative()));
        check(clock.tick()==1); // seal never advances or consumes membership
        C::Capture replacement(id,budget);
        check(replacement.capture(actualScope.transfer,actualBound,receipts[0],accounting)==C::Result::Accepted);
        check(replacement.snapshot(actualScope.transfer,payloads[0])==C::Result::Accepted);
        check(!cut->seal(actualScope,actualBound,receipts[0],actualBound->id,*active,clock,*world,clock.nextNative(),
                         roster,packet,D::wire::Profile::Legacy,D::wire::TraversalReceipt::Disabled,&replacement,O::Clock::now(),&regNative));
        check(replacement.release(actualScope.transfer));
        // Product READY is real B transport state, but this fixture's
        // existing remote is active, not a pending joining member.
        // Exact READY must not grant a second native admission.
        namespace P=T::gp050join;
        const P::Pin livePin{actualScope.transfer,actualScope.possession.connection,17,41,7,10};
        P::Sender liveSender(livePin,id,oneCapture,now);
        check(liveSender.pumpContent(livePin,now)==P::Result::Accepted);
        while(auto part=liveSender.peek(livePin,now)){
            const auto h0=part->header;
            check(liveSender.sent(livePin,h0,now));
            const auto a0=liveSender.ack(livePin,h0.id.serial,h0.index,now);
            check(a0==T::AckProgress::Progress||a0==T::AckProgress::Complete);
        }
        P::Ready readyPin{livePin,receipts[0],actualBound->id,10};
        check(liveSender.acceptReady(readyPin,receipts[0],now)==P::Result::Accepted);
        auto productScope=actualScope;
        productScope.product=T::ProductJoinPin{actualScope.possession.connection,42,7,deadline};
        auto product=O::ContentPin::ready(productScope,oneCapture,liveSender,readyPin,actualBound,receipts[0],id,now);
        check(bool(product)&&product->productReady(productScope,actualBound,receipts[0],oneCapture,liveSender,now));
        check(!product->sealProduct(productScope,actualBound,receipts[0],oneCapture,liveSender,*active,
                                     clock,*world,clock.nextNative(),roster,regNative));
        check(!product->seal(productScope,actualBound,receipts[0],actualBound->id,*active,clock,*world,
                            clock.nextNative(),roster,packet,D::wire::Profile::Legacy,D::wire::TraversalReceipt::Disabled,&oneCapture,O::Clock::now(),&regNative));
        auto changedScope=productScope;changedScope.product->serial++;
        check(!product->productReady(changedScope,actualBound,receipts[0],oneCapture,liveSender,now));
        check(!product->productReady(productScope,actualBound,receipts[0],oneCapture,liveSender,deadline));
        // Release is tested only after the independent AP fixture below.
#if !defined(PWG_GP050_PRODUCT_REPLICA_TEST)
        // B can pre-encode valid bytes even for a fixture that is not
        // actually Joining. Exact prepared bytes alone MUST NOT publish.
        P::Barrier fakeBarrier{readyPin,sealed->frame,sealed->revision,sealed->nativeOutput,sealed->authorityDigest};
        O::ContentPin::ProductSeal fakeSeal{*sealed,fakeBarrier};
        check(liveSender.prepareBarrier(fakeBarrier,sealed->authority,receipts[0],now));
        check(liveSender.barrierPrepared(livePin,fakeBarrier,receipts[0],now));
        check(!liveSender.peek(livePin,now)&&!liveSender.ownerCommitted());
        check(!product->preparedProduct(productScope,actualBound,receipts[0],oneCapture,liveSender,
              livePin,fakeSeal,*active,clock,*world,clock.nextNative(),roster,regNative,D::wire::TraversalReceipt::Disabled,now));
        check(!product->preparedProduct(changedScope,actualBound,receipts[0],oneCapture,liveSender,
              livePin,fakeSeal,*active,clock,*world,clock.nextNative(),roster,regNative,D::wire::TraversalReceipt::Disabled,now));
        check(!liveSender.ownerCommitted()&&clock.tick()==1);
        check(liveSender.abort(livePin));
        check(!product->productReady(productScope,actualBound,receipts[0],oneCapture,liveSender,now));
#endif
#if defined(PWG_GP050_PRODUCT_REPLICA_TEST)
        // Actual native packet from the existing authority boundary. The
        // portable sender's committed marker and NP call below are fixture
        // observations, NOT real UE Login, Mover or membership acceptance.
        namespace X=T::gp050join;
        const X::Pin transfer{actualScope.transfer,actualScope.possession.connection,17,41,7,10};
        X::Sender sender(transfer,id,oneCapture,now);
        X::Receiver receiver(transfer,id,receipts[0],now);
        auto verifier=[&](const X::Barrier& b,const J::Root& root,std::span<const uint8_t> native){
            return W::rootHash(*root)==b.ready.head.root&&Q::equal(native,sealed->authority);
        };
        auto deliver=[&](){
            unsigned parts=0;
            while(auto part=sender.peek(transfer,O::Clock::now())){
                auto header=part->header;
                Q::Bytes bytes(part->bytes.begin(),part->bytes.end());
                check(sender.sent(transfer,header));
                check(receiver.part(transfer,header,bytes,verifier)==(header.index+1==header.count?X::Result::Accepted:X::Result::Pending));
                check(sender.ack(transfer,header.id.serial,header.index)==(header.index+1==header.count?T::AckProgress::Complete:T::AckProgress::Progress));
                ++parts;
            }
            check(parts>0);
        };
        check(sender.pumpContent(transfer)==X::Result::Accepted);
        deliver();
        auto ready=receiver.ready(transfer);check(bool(ready));
        check(sender.acceptReady(*ready,receipts[0])==X::Result::Accepted);
        X::Barrier grant{*ready,sealed->frame,sealed->revision,sealed->nativeOutput,T::payloadHash(sealed->authority)};
        T::ClientReplica replica(41,std::make_unique<F::a2::J1RenderOwner>(std::make_unique<TestBackend>(),*active),
            true,true,{},D::wire::Profile::Legacy,D::wire::Profile::Legacy,*active,
            D::wire::TraversalReceipt::Disabled,D::wire::TraversalReceipt::Disabled,{}, {}, {}, {}, true);
        check(replica.stageProductJoin(receiver,transfer,grant,roster,deadline)!=J::Code::Pending);
        check(!replica.interactive()&&!replica.committedRoot());
        check(sender.prepareBarrier(grant,sealed->authority,receipts[0]));
        check(sender.barrierPrepared(transfer,grant,receipts[0]));
        check(receiver.expectBarrier(grant)&&sender.ownerPublished(transfer,&grant,receipts[0])==X::Result::Accepted);
        deliver();
        auto wrongGrant=grant;wrongGrant.rosterRevision++;
        check(replica.stageProductJoin(receiver,transfer,wrongGrant,roster,deadline)!=J::Code::Pending);
        check(replica.stageProductJoin(receiver,transfer,grant,roster,deadline)==J::Code::Pending);
        check(!replica.npAuthorized()&&!replica.interactive()&&!replica.committedRoot());
        for(unsigned n=0;n<12&&!replica.presentationReady();++n){
            auto code=replica.pump(roster);
            check(code==J::Code::Ok||code==J::Code::Pending||code==J::Code::NotReady);
        }
        check(replica.presentationReady()&&replica.committedRoot()&&!replica.npAuthorized()&&!replica.interactive());
        check(!replica.gameplay(roster)&&!replica.finishProductJoin(receiver,transfer,grant));
        check(replica.alignAuthority(sealed->authority,roster)); // portable simulated NP callsite
        check(!replica.interactive()&&!replica.gameplay(roster));
        check(!replica.finishProductJoin(receiver,transfer,wrongGrant));
        check(replica.finishProductJoin(receiver,transfer,grant)&&replica.interactive()&&replica.gameplay(roster));
        check(!replica.finishProductJoin(receiver,transfer,grant)&&sender.finish(grant));
        std::cout<<"CP40_PRODUCT_REPLICA_PASS actual portable authority packet, existing replica CAS/render mock, simulated NP callback, no UE admission\n";
#endif
        std::cout<<"J2_OWNER_BARRIER_PASS "<<checks<<" checks; actual J1B Tx1-4 content, real portable JointBoundary Tx1 native frame; NO UE admission\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
