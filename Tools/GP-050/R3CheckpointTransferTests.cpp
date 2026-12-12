#include "WorldField/GP050/CatchupCheckpoint.h"
#include "WorldField/GP050/FreshCheckpointMap.h"
#include "WorldField/GP050/CheckpointActivationEnvelope.h"
#include "WorldField/GP050/DomainBoundaryRecord.h"
#include "WorldField/GP050/R3StartupSpec.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/SceneMode.h"
#include "WorldField/Persistence/F5AsyncCommitGate.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#include "Physics2D/GP020Terrain/R3CheckpointTransfer32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include <iostream>
#include <source_location>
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
namespace D=d32;namespace A=F::a2;namespace R=pwg::gp050::fresh;
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using Render=A::J1RenderOwner;
 uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 Render::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(Render::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(Render::Batch&,Render::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(Render::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(Render::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(Render::Batch&)override{return J::Code::Ok;}
};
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
        // Old scope from the independently pinned and verified archived
        // Tx4 metadata, never from a fresh client's packet.
        auto tail=Q::decode(read(dir/"4.record"),id,bounds[2]->finalRoot,receipts[2].record);
        check(tail&&tail->metadata);
        const R::Domain archived{tail->metadata->key.scope.sessionEpoch,id.domainEpoch};
        const R::Domain live{pwg::gp050::ExactIdentity("R3-CP25-fresh"),2};
        auto newId=id;newId.domainEpoch=live.epoch;
        const auto head=receipts[3];const auto oldTick=bounds[3]->finalRoot->tick();
        const auto base=oldTick+1;constexpr int64_t native=19;
        auto plan=R::VerifiedDomainBoundary::createExpected(head,id,newId,archived,live,oldTick,base,native,bounds[3]->id.content.request.id);
        check(bool(plan));check(Q::fs::create_directory(scratch));



        namespace T=D::terrain::j3;
        auto map=R::FrameMap::create(archived,live,oldTick,base,native);check(bool(map));
        auto snapshot=C::Codec::encode(bounds[3],W::Kind::Snapshot,*active,true);check(bool(snapshot));
        auto envelope=R::ActivationEnvelope::encode(bounds[3],head,id,archived,live,base,native);check(bool(envelope));
        const C::TransferScope scope{live.session,live.epoch,1,7,9};
        namespace X=T::r3transfer;
        const X::Pin transfer{{17,1,2,41,7,9,4},scope};
        auto nowTransfer=std::chrono::steady_clock::now();auto expiry=nowTransfer+std::chrono::seconds(25);
        auto sender=X::Sender::start(transfer,*snapshot,*envelope,expiry,nowTransfer);check(bool(sender));
        X::Receiver receiver(transfer,id,head,archived,*map,expiry);
        check(!receiver.take(transfer,nowTransfer));
        check(sender->ack(9,0,nowTransfer)==T::AckProgress::Invalid);
        struct Part{T::PartHeader h;Q::Bytes bytes;};
        std::vector<Part> parts;size_t cursor=0;
        while(!sender->complete()){
            check(sender->pump([&](const auto& h,auto b){parts.push_back({h,{b.begin(),b.end()}});return true;},nowTransfer));
            check(sender->outstanding()<=T::FieldWindow);
            check(cursor<parts.size());
            while(cursor<parts.size()){
                const auto& p=parts[cursor++];
                auto wrong=transfer;wrong.id.pawnGeneration++;wrong.scope.generation++;
                check(receiver.accept(wrong,p.h,p.bytes,nowTransfer)==T::PartStatus::Rejected);
                auto forged=p.h;forged.id.serial++;check(receiver.accept(transfer,forged,p.bytes,nowTransfer)==T::PartStatus::Rejected);
                auto state=receiver.accept(transfer,p.h,p.bytes,nowTransfer);
                check(state==T::PartStatus::Pending||state==T::PartStatus::Complete);
                if(state==T::PartStatus::Pending)check(receiver.accept(transfer,p.h,p.bytes,nowTransfer)==T::PartStatus::Duplicate);
                auto ack=sender->ack(9,p.h.index,nowTransfer);
                check(ack==T::AckProgress::Progress||ack==T::AckProgress::Complete);
            }
        }
        check(!parts.empty());
        auto job=receiver.take(transfer,nowTransfer);check(bool(job));
        auto result=std::move(*job).run();
        X::Receiver unrelated(transfer,id,head,archived,*map,expiry);
        check(!unrelated.finish(transfer,std::move(result),nowTransfer));
        auto decoded=receiver.finish(transfer,std::move(result),nowTransfer);
        check(!receiver.take(transfer,nowTransfer));
        check(receiver.accept(transfer,parts[0].h,parts[0].bytes,nowTransfer)==T::PartStatus::Rejected);
        // Exact existing owner cursor: actual R3 serial1/Tx4 -> Tx5/serial2.
        auto first=transfer;first.id.serial=1;first.scope.serial=1;
        auto s1=X::Sender::start(first,*snapshot,*envelope,expiry,nowTransfer);check(bool(s1)&&!s1->completed());
        X::Receiver r1(first,id,head,archived,*map,expiry);check(!r1.completed());
        while(!s1->complete()){
            std::vector<uint16_t> accepted;
            check(s1->pump([&](const auto& h,auto b){
                auto status=r1.accept(first,h,b,nowTransfer);
                if(status!=T::PartStatus::Pending&&status!=T::PartStatus::Complete)return false;
                accepted.push_back(h.index);return true;
            },nowTransfer));
            check(!accepted.empty());
            for(auto i:accepted){
                auto ack=s1->ack(1,i,nowTransfer);
                check(ack==T::AckProgress::Progress||ack==T::AckProgress::Complete);
            }
        }
        check(s1->completed()&&!r1.completed());
        auto r1job=r1.take(first,nowTransfer);check(bool(r1job));
        auto r1result=std::move(*r1job).run();
        auto r1decoded=r1.finish(first,std::move(r1result),nowTransfer);
        check(bool(r1decoded)&&r1.completed());
        const auto hc=s1->completed(),ac=r1.completed();
        check(hc->terminal()==ac->terminal());
        T::gp050::SubscriptionFence hostFence,clientFence;
        for(auto* f:{&hostFence,&clientFence})check(f->BeginSubscription(1,1,*active,active->owners(),active->resident()));
        T::TransferRecovery recovery(T::transport::Profile::Scaled);pwg::j3pace::ProgressWindow progress;
        check(!sender->completed()->adoptHost(transfer,hostFence));
        check(!hc->adoptHost(transfer,hostFence)&&!hostFence.highSerial());
        check(hc->adoptHost(first,hostFence)&&!hostFence.needsSnapshot()&&hostFence.highSerial()==1);
        check(!hc->adoptHost(first,hostFence));
        check(!ac->adoptClient(transfer,clientFence,recovery,progress,nowTransfer));
        check(!clientFence.highSerial()&&!recovery.current()&&!progress.transaction());
        check(ac->adoptClient(first,clientFence,recovery,progress,nowTransfer));
        check(!ac->adoptClient(first,clientFence,recovery,progress,nowTransfer));
        check(clientFence.highSerial()==1&&!clientFence.needsSnapshot()&&recovery.current()==1&&
              recovery.classify(1)==T::TransferRecovery::Admit::Stale&&recovery.classify(2)==T::TransferRecovery::Admit::New&&
              progress.transaction()==4&&progress.serial()==1&&!progress.pending());
        const auto h=ac->terminal();
        pwg::j3pace::Key k{17,2,41,7,int32_t(h.total),2,5,0,h.count,h.digest,X::Profile};
        const auto logical=pwg::j3pace::LogicalHeader+int32_t(std::min<size_t>(T::PartMax,h.total));
        auto skipped=k;skipped.serial=3;check(!progress.observe(skipped,logical,0,512,true,true,nowTransfer));
        check(progress.observe(k,logical,0,512,true,true,nowTransfer));
        check(progress.transaction()==5&&progress.serial()==2&&progress.pending());
        std::cout<<"R3_TRANSFER_CURSOR_HANDOFF_PASS serial1_tx4_to_serial2_tx5; no gameplay grant\n";
        X::Receiver corrupt(transfer,id,head,archived,*map,expiry);
        auto bad=parts[0];bad.bytes[0]^=1;
        auto st=corrupt.accept(transfer,bad.h,bad.bytes,nowTransfer);
        if(parts.size()==1)check(st==T::PartStatus::Conflict);
        else{check(st==T::PartStatus::Pending);check(corrupt.accept(transfer,parts[0].h,parts[0].bytes,nowTransfer)==T::PartStatus::Conflict);}
        check(!corrupt.take(transfer,nowTransfer));
        auto bytes=X::pack(*snapshot,*envelope);check(bool(bytes));
        auto badVersion=*bytes;badVersion[4]=2;check(!X::decode(std::move(badVersion),transfer,id,head,archived,*map));
        auto trailing=*bytes;trailing.push_back(0);check(!X::decode(std::move(trailing),transfer,id,head,archived,*map));
        X::Receiver expired(transfer,id,head,archived,*map,expiry);
        check(expired.accept(transfer,parts[0].h,parts[0].bytes,expiry)==T::PartStatus::Expired);
        check(bool(decoded));check(decoded->pin().archivedActivation==bounds[3]->id);
        check(W::rootHash(*decoded->pin().archivedRoot)==head.root);
        auto wrong=scope;wrong.domain=1;
        check(!T::R3ClientCheckpoint::decode(*snapshot,*envelope,id,head,archived,*map,wrong,41));
        wrong=scope;wrong.session=archived.session;
        check(!T::R3ClientCheckpoint::decode(*snapshot,*envelope,id,head,archived,*map,wrong,41));
        check(!T::R3ClientCheckpoint::decode(*snapshot,*envelope,id,head,archived,*map,scope,0));
        check(!T::R3ClientCheckpoint::decode(*snapshot,*envelope,newId,head,archived,*map,scope,41));
        check(!T::R3ClientCheckpoint::decode(*snapshot,*envelope,id,receipts[2],archived,*map,scope,41));
        auto forged=*envelope;forged[20]^=1;check(!T::R3ClientCheckpoint::decode(*snapshot,forged,id,head,archived,*map,scope,41));
        auto shifted=R::FrameMap::create(archived,live,oldTick,base,native+1);check(bool(shifted));
        check(!T::R3ClientCheckpoint::decode(*snapshot,*envelope,id,head,archived,*shifted,scope,41));
        const auto& lease=decoded->field();auto closure=T::GeometryClosure::deriveVerified(lease->bound(),*active);
        check(bool(closure)&&!closure->prepareTerrainOnly());
        auto terrain=closure->prepareCheckpointTerrain(decoded->pin());check(bool(terrain)&&terrain->tick()==0);
        auto untrusted=decoded->pin();untrusted.archivedRoot=bounds[2]->finalRoot;check(!closure->prepareCheckpointTerrain(untrusted));
        auto make=[&](uint64_t player){
            auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
            return std::make_unique<T::ClientReplica>(player,std::move(renderer),true,true,nullptr,
                D::wire::Profile::Legacy,D::wire::Profile::Legacy,*active,D::wire::TraversalReceipt::Disabled,
                D::wire::TraversalReceipt::Disabled,D::wire::ActionResolver{},nullptr,T::gripcutover::ProfileLookup{},nullptr,true);
        };
        auto replica=make(41);auto now=std::chrono::steady_clock::now();auto deadline=now+std::chrono::seconds(25);
        check(replica->prepareCheckpoint(decoded,wrong,deadline)==J::Code::Invalid);
        check(replica->prepareCheckpoint(decoded,scope,now)==J::Code::Invalid);
        check(make(42)->prepareCheckpoint(decoded,scope,deadline)==J::Code::Invalid);
        check(replica->prepareCheckpoint(decoded,scope,deadline)==J::Code::Pending);
        check(replica->busy()&&!replica->committedRoot()&&!replica->npAuthorized()&&!replica->interactive());
        check(!replica->preparedFieldReady(bounds[3]->id)&&!replica->checkpointPresented(decoded,scope));
        T::Roster roster{}; // actual native roster deliberately absent: no gameplay
        check(replica->pump(roster)==J::Code::Pending);
        check(replica->committedRoot()==lease->bound()->finalRoot&&replica->committedRoot()->tick()==oldTick);
        check(replica->pump(roster)==J::Code::Pending);
        check(replica->checkpointPresented(decoded,scope)&&!replica->npAuthorized()&&!replica->interactive());
        check(!replica->preparedFieldPresented(bounds[3]->id)&&!replica->checkpointPresented(decoded,wrong));
        check(replica->committedBound()==lease->bound()&&replica->committedBound()->id==bounds[3]->id);
        check(!replica->gameplay(roster)&&!replica->advance({},roster)&&!replica->traversalClosure());
        check(replica->stage(lease,{},roster)==J::Code::NotReady);
        check(!replica->stagePreparedPair(lease,{},roster)&&!replica->commitPreparedPair({},roster));
        // A genuine portable host checkpoint owner (separate root pointers
        // and native solver); no receipt is fabricated by the AP test.
        auto dest=scratch/"host-pair";check(Q::fs::create_directory(dest));
        for(int n=1;n<=4;++n)for(auto suffix:{".record",".commit",".manifest"}){
            auto name=std::to_string(n)+suffix;check(Q::fs::copy_file(dir/name,dest/name));
        }
        auto field=A::J1FieldOwner::create(cfg,reg,bounds[0]->source->base->chunks(),id.fieldEpoch,
            [](std::function<void()> job){std::thread(std::move(job)).detach();return true;},true,{},10000,*active);
        check(bool(field));auto anchor=field->diagnosticRoot();
        auto physical=[](const Q::fs::path& p){return p.is_absolute()&&!Q::fs::is_symlink(p);};
        Q::AsyncCommitGate durable(dest,physical,id,anchor,90,{},plan);
        auto access=Q::P::Access::ServerInternal;
        check(durable.queueCheckpoint(access,head));
        auto wait=[&](auto poll){
            auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            for(;;){auto r=poll();if(r)return r;if(std::chrono::steady_clock::now()>=limit)throw std::runtime_error("host worker deadline");std::this_thread::sleep_for(std::chrono::milliseconds(2));}
        };
        auto recovered=wait([&]{return durable.pollCheckpoint();});
        check(recovered->status==Q::Status::Ok&&recovered->boundaryPrior);
        auto hostBound=recovered->boundaryPrior;check(hostBound!=lease->bound()&&hostBound->id==lease->bound()->id);
        D::World world(live.epoch);D::Key p1{live.epoch,1},p2{live.epoch,2};
        check(world.capsule(p1,{-650,126},30,86,80)&&world.capsule(p2,{650,126},30,86,80));
        check(world.setPawn(p1)&&world.setPawn(p2));
        D::Session session(world,live.epoch,{p1,p2});D::Coordinator clock(session,live.epoch,native);
        auto hostRenderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
        D::terrain::JointRuntime host(std::move(field),std::move(hostRenderer),anchor,
            [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
            A::scaledfixture::FixtureLimits(*active),*active,&durable);
        check(host.stageCheckpoint(hostBound,head,id,archived,live,base,native)==J::Code::Pending);
        check(host.installCheckpoint(clock)==J::Code::Ok&&host.pump()==J::Code::Ok);
        check(!host.releaseCheckpointNeutral(live,hostBound,native)); // F5 not confirmed
        check(durable.queueCheckpointInstall(access,head,host.checkpointDisplayedRoot()));
        check(wait([&]{return durable.pollCheckpointInstall();})==Q::Status::Ok);
        check(!host.releaseCheckpointNeutral(archived,hostBound,native));
        check(!host.releaseCheckpointNeutral(live,lease->bound(),native));
        check(!host.releaseCheckpointNeutral(live,hostBound,native+1));
        check(host.releaseCheckpointNeutral(live,hostBound,native));
        check(host.checkpointPairPending()&&!host.interactive()&&host.bundle()->bound==hostBound);
        check(!host.releaseCheckpointNeutral(live,hostBound,native)); // one-shot
        std::vector<D::Event> events;
        check(host.step(native,events).stepped&&clock.tick()==1&&!host.interactive());
        check(clock.lastUsed().size()==2&&std::all_of(clock.lastUsed().begin(),clock.lastUsed().end(),[](const auto& u){return u.missing&&!u.input.active&&!u.input.targetX&&!u.input.jump;}));
        D::topology::Registry registry;registry.bodies={p1,p2};registry.members={{40,7,p1},{41,7,p2}};
        for(auto& member:registry.members){
            auto u=std::find_if(clock.lastUsed().begin(),clock.lastUsed().end(),[&](const auto& used){return used.input.pawn==member.capsule;});
            check(u!=clock.lastUsed().end()&&u->missing);
            member.last=u->input;member.lastCommand=0;
        }
        roster={T::Participant{40,7,p1,30,86,80},T::Participant{41,7,p2,30,86,80}};
        auto packet=host.capture(registry,41);
        check(packet&&packet->seed.frame==1&&packet->seed.nativeOrigin==native&&packet->geometry.activationTick==1&&packet->geometry.transaction==4);
        auto encoded=D::wire::encode(*packet,D::wire::Profile::Legacy,host.transportProfile());check(bool(encoded));
        auto wrongRoster=roster;wrongRoster[1].generation++;
        check(!replica->stageCheckpointPair(decoded,wrong,*encoded,roster));
        check(!replica->stageCheckpointPair(decoded,scope,*encoded,wrongRoster));
        auto wrongPacket=*packet;wrongPacket.seed.nativeOrigin++;
        auto wrongWire=D::wire::encode(wrongPacket,D::wire::Profile::Legacy,host.transportProfile());check(bool(wrongWire));
        check(!replica->stageCheckpointPair(decoded,scope,*wrongWire,roster));
        check(replica->stageCheckpointPair(decoded,scope,*encoded,roster));
        check(!replica->stageCheckpointPair(decoded,scope,*encoded,roster)&&!replica->interactive()&&!replica->npAuthorized());
        check(!host.completeCheckpointPair(live,hostBound,*packet,wrongRoster));
        check(!host.completeCheckpointPair(live,hostBound,wrongPacket,roster));
        auto unissued=*packet;unissued.seed.bodies.front().pose.p.x+=1;
        check(!host.completeCheckpointPair(live,hostBound,unissued,roster));
        check(host.completeCheckpointPair(live,hostBound,*packet,roster)&&host.interactive());
        check(!replica->commitCheckpointPair(decoded,scope,*encoded,wrongRoster));
        check(replica->commitCheckpointPair(decoded,scope,*encoded,roster)&&replica->interactive()&&replica->npAuthorized());
        check(replica->gameplay(roster)&&replica->committedBound()==lease->bound());
        check(!replica->commitCheckpointPair(decoded,scope,*encoded,roster));
        check(host.step(native+1,events).stepped&&clock.tick()==2);
        check(hostBound->id==bounds[3]->id&&W::rootHash(*hostBound->finalRoot)==head.root);
        check(!Q::fs::exists(dest/"5.record"));
        for(int n=1;n<=4;++n)for(auto suffix:{".record",".commit",".manifest"}){
            auto name=std::to_string(n)+suffix;check(read(dir/name)==read(dest/name));
        }
        std::cout<<"R3_PORTABLE_PAIR_NEUTRAL_AND_ALIGNMENT_PASS checks="<<checks<<" native=19 local=1 tx=4 gameplay_after_explicit_commit=1; not UE/NP evidence\n";
        replica->closeMembership();check(!replica->healthy()&&!replica->checkpointPresented(decoded,scope));
        std::cout<<"R3_AP_TRANSFER_PORTABLE_PASS "<<checks<<" checks; actual archived snapshot, same replica CAS + real fresh Box2D static shapes, PortableMock only; no AP gameplay or NP ACK\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
}
