#include "WorldField/Traversal/NativeMovingTraversal32.h"
#include "WorldField/Traversal/NativeCatchGraph32.h"
#include "Traversal/MovingFeatureView.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "WorldField/J1FieldOwner.h"
#include "WorldField/J1RenderOwner.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/Visual/ShowcaseField.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <fstream>
#include <filesystem>
#include "WorldField/J3FieldWireA.h"
#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
namespace F=pwg::field;namespace A=F::a2;namespace J=pwg::j1;namespace D=d32;
using namespace pwg::traversal;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;std::exit(1);}}while(false)
struct Batch:A::J1RenderOwner::Batch{};
struct Backend:A::J1RenderOwner::Backend {
 using R=A::J1RenderOwner;
 uint64_t count=0;
 J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
 R::Build buildHidden(const J::ContentLease&)override{return {J::Code::Ok,std::make_unique<::Batch>()};}
 J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
 J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t& f)override{f=++count;return J::Code::Ok;}
 J::Code pollVisibility(R::Batch&)override{return J::Code::Ok;}
 J::Code beginRetire(R::Batch&)override{return J::Code::Ok;}
 J::Code pollRetired(R::Batch&)override{return J::Code::Ok;}
};
#include "Physics2D/GP020Terrain/J3NativeObjectSpawn32.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
#include "Physics2D/GP020Terrain/J3GripCutover32.h"
#include "Physics2D/GP020Terrain/J3ProjectedCutover32.h"
namespace C=D::terrain::j3;namespace W=D::wire;namespace N=F::traversal32;
int main(int argc,char** argv){
 // Historical raw fixture export is opt-in. The normal regression runs
 // on any host without touching a report directory or previous evidence.
 std::filesystem::path dumpDir;
 CHECK(argc==1||(argc==3&&std::string(argv[1])=="--dump-dir"));
 if(argc==3){dumpDir=argv[2];CHECK(std::filesystem::is_directory(dumpDir));}
 constexpr auto Mode=W::TraversalReceipt::Version2Owners;
 for(uint16_t side:{uint16_t(128),uint16_t(256)})for(bool dense:{false,true}){
    F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=F::visual::ShowcaseGeneratorHash;cfg.seed=847;
    auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
    auto reg=F::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,2500,20,3,0,true},{42,2,1,1000,10,1,0,true}});CHECK(reg);
    const auto factor=uint16_t(10/cfg.cellCmNumerator);
    auto chunks=F::visual::showcase::chunks(cfg,*reg,9,*active,uint16_t(2*factor),factor,uint16_t(12*factor));CHECK(chunks.size()==16);
    if(dense){
        auto k=F::Key{0,0};const auto it=chunks.find(k);CHECK(it!=chunks.end());
        std::vector<F::MaterialId> cells(size_t(side)*side);
        const int cm=int(cfg.cellCmNumerator);
        for(int z=0;z<side;++z)for(int x=0;x<side;++x){
            int xx=x*cm,zz=z*cm;
            const bool extra=xx>=200&&xx<1000&&zz>=800&&zz<1200&&xx%100<40&&zz%100<40;
            cells[size_t(z)*side+x]=extra?7:it->second->at(uint16_t(x),uint16_t(z));
        }
        auto ch=F::Chunk::create({k,9,1},side,std::move(cells),*reg);CHECK(ch);
        chunks[k]=std::move(ch);
        // Same physical clearance-relevant wall cell for both resolutions.
        // Old floor at z=25 was outside the 256/5 footprint while the
        // falling body still had 20cm clearance from its future floor.
        const auto near=A::addressFromLocalCm(cfg,{{0,0},1,2},-755.,125.);CHECK(near);
        const auto source=chunks.find(near->chunk);CHECK(source!=chunks.end());
        std::vector<F::MaterialId> local(size_t(side)*side);
        for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x)
            local[size_t(z)*side+x]=source->second->at(x,z);
        local[size_t(near->z)*side+near->x]=7;
        auto nearChunk=F::Chunk::create({near->chunk,9,1},side,std::move(local),*reg);CHECK(nearChunk);
        chunks[near->chunk]=std::move(nearChunk);
    }
    std::thread task;
    auto owner=A::J1FieldOwner::create(cfg,reg,std::move(chunks),9,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,{},10000,*active);
    CHECK(owner);auto initial=owner->diagnosticRoot();
    D::World world(9);D::Key p1{9,1},p2{9,2};
    const C::Roster roster{{{1,1,p1,30,86,80},{2,1,p2,30,86,80}}};
    CHECK(world.capsule(p1,{-595,190},30,86,80)&&world.capsule(p2,{240,126},30,86,80));
    CHECK(world.setPawn(p1)&&world.setPawn(p2));
    const auto admission=C::authoredNativeBodyAdmission32(17,9,roster);CHECK(admission);
    CHECK(admission->objects.size()==2);
    auto wrongRoster=roster;wrongRoster[1].capsule.id=5;
    CHECK(!C::authoredNativeBodyAdmission32(17,9,wrongRoster));
    for(const auto& spec:C::AuthoredNativeBoxes32)
        CHECK(world.box({9,spec.id},spec.center,spec.half,spec.mass,false,.25f));
    D::Session session(world,9,{p1,p2});D::Coordinator clock(session,9,1);
    auto renderer=std::make_unique<A::J1RenderOwner>(std::make_unique<Backend>(),*active);
    D::terrain::JointRuntime runtime(std::move(owner),std::move(renderer),initial,
        [&](const J::ContentView& c){return A::admitContent(std::make_shared<const J::ContentView>(c),*active);},
        A::scaledfixture::FixtureLimits(*active),*active);
    CHECK(runtime.begin(9,9,{{0,0},1,2}));task.join();CHECK(runtime.pump()==J::Code::Ok);
    CHECK(runtime.initialReady());CHECK(runtime.attach(clock));
    std::vector<D::Event> events;auto step=runtime.step(clock.nextNative(),events);
    CHECK(step.stepped&&step.committed&&runtime.healthy());CHECK(runtime.pump()==J::Code::Ok);CHECK(runtime.bundle());
    D::topology::Registry ledger;ledger.bodies={p1,p2};
    for(const auto& o:admission->objects){ledger.bodies.push_back(o.owner.key);ledger.objectOwners.push_back(o.owner);}
    ledger.terrain=*runtime.nativeCommittedKeys();
    for(const auto& u:clock.lastUsed()){
        const auto player=u.input.pawn==p1?uint64_t(1):uint64_t(2);
        ledger.members.push_back({player,1,u.input.pawn,0,u.input,u.missing?uint64_t(0):clock.tick()});
    }
    const auto p=runtime.capture(ledger,1,Mode);CHECK(p);
    namespace TW=C::traversalwire;
    const auto b=runtime.bundle()->bound;const FeatureCoverage coverage{{-1200,-1200},{1200,1200}};
    CapsuleProfile cap{6,30,86,.01};Scope scope{17,9,1,1};
    auto frame=N::hostField({b,N::stampOf(b),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
    CHECK(frame.field);
    const auto closure=C::GeometryClosure::deriveVerified(b,*active);CHECK(closure);
    const auto inventory=N::nativeObjectInventory(p->seed,ledger.objectOwners);CHECK(inventory&&inventory->size()==2);
    const auto moving=N::movingFrame(frame,p->seed,p1,coverage,*inventory,true,[&](D::Key k){return world.bindingValid(k);});CHECK(moving);
    C::TerrainActionDependency offer;offer.scope=scope;offer.sequence=1;offer.start=p->seed.frame+1;offer.expires=offer.start+300;
    offer.definition=189;offer.definitionRevision=10;offer.asset=94;offer.assetRevision=11;offer.profile=6;
    offer.initial=C::TerrainStartClip{1,0.,1.};
    C::NativeActionTarget32 t;t.activation=b->id;t.ref=inventory->front().ref;t.ref.parameter=1.;
    t.body=inventory->front().body;t.shapeRevision=1;t.capabilities=1;
    const auto local=moving->support(t.ref,moving->view);CHECK(local);t.localAnchor=local->second;offer.nativeFront=t;
    TW::Definition def;auto& a=def.action;
    a.id=offer.definition;a.revision=offer.definitionRevision;a.asset=offer.asset;a.assetRevision=offer.assetRevision;a.profile=offer.profile;
    a.length=1.;a.velocitySpace=RootVelocitySpace::World;
    a.modes={DriveMode::Supported,DriveMode::Grip,DriveMode::None,DriveMode::None};a.supportRoles.fill(Role::Front);
    a.gripOffsets[0]={60,-60};a.gripOffsets[1]={60,-60};
    a.limits[0]={600.,235440.,20.,12.};a.limits[1]=a.limits[0];
    const auto front=bit(Role::Front);def.required={front,front,0,0};def.grips={0,front,0,0};
    CHECK(N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,1)==std::optional<int>(0));
    CHECK(!N::nativeCatchStyle(frame,*moving,t,cap.halfHeightCm,-1));

    const auto binding=[&](D::Key k){return world.bindingValid(k);};
    const auto witness=TW::NativeFrontWitness::prove(offer,def,*closure,*admission,*p,roster,1,frame,coverage,binding);
    const auto bytes=TW::encode(offer,Mode);CHECK(witness&&bytes);
    TW::Dependencies index(Mode);CHECK(index.admit(*bytes,roster,*closure,def,&*witness)==TW::Admission::Accepted);
    const auto prepared=TW::NativeFrontStep::prepare(offer,def,*closure,*admission,*p,roster,1,p1,frame,coverage,nullptr,binding);CHECK(prepared);
    ClipSample clip{scope,offer.sequence,offer.asset,offer.assetRevision,1,0,offer.start,0.,1.,1.,0.,ClipPhase::Playing};
    const auto motor=prepared->accept(beginAction(prepared->plan(),prepared->definition(),clip,prepared->view(),*prepared));CHECK(motor);
    auto capture=[&](){
        for(auto& m:ledger.members){
            const auto used=std::find_if(clock.lastUsed().begin(),clock.lastUsed().end(),[&](const auto& u){return u.input.pawn==m.capsule;});
            if(used==clock.lastUsed().end())return std::optional<W::Packet>{};
            m.last=used->input;m.lastCommand=used->missing?0:clock.tick();
        }
        ledger.terrain=*runtime.nativeCommittedKeys();
        return runtime.capture(ledger,1,Mode);
    };
    auto submit=[&](const D::AcceptedTraversalFrame& m){
        CHECK(clock.submit(clock.nextNative(),{p1,0,0,false,m})==D::SubmitResult::Accepted);
        CHECK(clock.submit(clock.nextNative(),{p2,0,0,false})==D::SubmitResult::Accepted);
    };
    submit(*motor);CHECK(runtime.step(clock.nextNative(),events).stepped);
    auto continued=[&](const W::Packet& packet, const C::TerrainActionDependency& current,const C::GeometryClosure& geom,Phase phase){
        const auto old=world.traversalAction(p1);CHECK(old);
        const auto lease=geom.bound();
        const auto field=N::hostField({lease,N::stampOf(lease),world.tick()},runtime,p1,scope,cap,coverage,[](const F::Material& m){return uint64_t(m.traversal);});
        const auto f=TW::NativeFrontStep::prepare(current,def,geom,*admission,packet,roster,1,p1,field,coverage,&*old,binding);CHECK(f);
        auto next=old->clip;++next.simTick;next.position+=1./60.;
        const auto result=advanceAction(*old,f->view(),phase,false,next,*f,
            [](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;});
        const auto accepted=f->accept(result);CHECK(accepted);return *accepted;
    };
    const auto approach=capture();CHECK(approach);
    const auto attachedMotor=continued(*approach,offer,*closure,Phase::Attached);
    const auto c0=world.pose(p1).p;const auto& ac=attachedMotor.drive->command;
    const auto rel=nativeRelativeOffset(ac.anchor,ac.gripOffset);
    std::cout<<"FIXTURE_ATTACH profile="<<side<<" dense="<<dense<<" center="<<c0.x<<","<<c0.z<<" anchor="<<ac.anchor.x<<","<<ac.anchor.z<<" error="<<std::hypot(ac.anchor.x+rel.x-c0.x,ac.anchor.z+rel.z-c0.z)<<" limit="<<ac.limits.maxGripErrorCm<<std::endl;
    submit(attachedMotor);CHECK(runtime.step(clock.nextNative(),events).stepped);
    const auto completed=capture();CHECK(completed);
    const auto held=world.traversalAction(p1);CHECK(held&&held->ticket.active&&held->ticket.phase==Phase::Attached);
    const auto nextMotor=continued(*completed,offer,*closure,Phase::Attached);
    // Compare far and local mutations in separate independently initialized fixture runs.
    const auto address=A::addressFromLocalCm(b->finalRoot->config(),b->id.content.origin,dense?-755.:5.,dense?125.:25.);
    CHECK(address);const auto chunk=b->finalRoot->chunks().find(address->chunk);CHECK(chunk!=b->finalRoot->chunks().end());
    const auto material=chunk->second->at(address->x,address->z);
    CHECK(b->finalRoot->registry().find(material)&&b->finalRoot->registry().find(material)->solid);
    J::Request req;req.key=b->id.content.request;req.key.id=1;req.authorityPlayer=1;
    req.intentTick=clock.tick();req.baseTransaction=1;req.cells.push_back({*address,chunk->second->stamp(),material});
    CHECK(runtime.submit(req).code==J::Code::Pending);task.join();
    CHECK(runtime.pump()==J::Code::Ok&&runtime.readyForCommit());
    submit(nextMotor);
    bool called=false;
    D::terrain::NativeGripPolicy policy=[&](D::Key key,const ActionState& state,const J::BoundLease& prospective)->std::optional<D::terrain::NativeGripProof>{
        CHECK(key==p1&&D::sameAction(state,*held));called=true;
        const auto target=C::GeometryClosure::deriveVerified(prospective,*active);CHECK(target);
        auto forged=offer;forged.nativeFront->localAnchor.x+=1.;
        CHECK(!TW::NativeGripCutoverProof::prove(forged,def,*closure,*target,*admission,*completed,roster,1,key,binding));
        return TW::NativeGripCutoverProof::prove(offer,def,*closure,*target,*admission,*completed,roster,1,key,binding);
    };
    const auto changed=runtime.step(clock.nextNative(),events,nullptr,nullptr,false,{},policy);
    CHECK(called&&changed.stepped&&changed.committed&&runtime.healthy());
    CHECK(runtime.pump()==J::Code::Ok);
    const auto nextBound=runtime.bundle()->bound;const auto nextClosure=C::GeometryClosure::deriveVerified(nextBound,*active);CHECK(nextClosure);
    const auto cut=capture();CHECK(cut&&cut->seed.frame==nextBound->id.activationTick);
    const auto oldBytes=W::encode(*completed,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    const auto newBytes=W::encode(*cut,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(oldBytes&&newBytes);
    if(dense){
        CHECK(changed.nativeGrips.empty()&&!world.traversalAction(p1));
        std::cout<<"NEAR_ABORT profile="<<side<<" PASS\n";
        continue;
    }
    CHECK(changed.nativeGrips.size()==1);
    const auto action=world.traversalAction(p1);CHECK(action&&action->ticket.active&&action->ticket.plan.sequence==held->ticket.plan.sequence);
    const auto& proof=changed.nativeGrips.front();
    CHECK(proof.next().nativeFront->activation==nextBound->id&&D::sameRef(proof.next().nativeFront->ref,offer.nativeFront->ref));
    namespace GC=C::gripcutover;
    const auto envelope=GC::encodeNative({*oldBytes,*newBytes},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(envelope);
    CHECK(!GC::decodeNative(*envelope,W::Profile::Legacy,W::transport::Profile::Scaled,W::TraversalReceipt::Version1));
    const auto decoded=GC::decodeNative(*envelope,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);CHECK(decoded);

    namespace K=C::npcompact;
    constexpr auto tp=W::transport::Profile::Scaled;constexpr auto profile=W::Profile::Legacy;
    CHECK(K::transferScope(profile,tp,Mode,2));
    CHECK(!K::transferScope(profile,tp,Mode,1)&&!K::transferScope(profile,tp,W::TraversalReceipt::Version1,2));
    CHECK(!K::transferScope(profile,W::transport::Profile::Legacy,Mode,2)&&!K::transferScope(W::Profile::Attached,tp,Mode,2));
    const auto raw=A::J3FieldCodec::encode(nextBound,A::j3wire::Kind::Delta,*active);CHECK(raw);
    const auto oldPacked=C::packRepairField(*raw,true,tp);CHECK(oldPacked);
    const auto packed=K::packTransfer(*raw,K::FieldMagic,8,K::LocalCap);CHECK(packed&&packed->size()<oldPacked->size());
    const auto fieldBytes=K::unpackTransfer(*packed,K::FieldMagic,8,K::LocalCap);CHECK(fieldBytes&&*fieldBytes==*raw);
    auto malformed=*packed;malformed[7]=255;CHECK(!K::unpackTransfer(malformed,K::FieldMagic,8,K::LocalCap));
    malformed=*packed;malformed.pop_back();CHECK(!K::unpackTransfer(malformed,K::FieldMagic,8,K::LocalCap));
    CHECK(!K::unpackTransfer(*packed,K::CutoverMagic,8,K::LocalCap));
    // Actual canonical delta reconstruction uses the original authority
    // worker on the exact immutable prior root, not a copied new root.
    const auto projection=A::J3FieldCodec::projectDelta(*raw,*active);CHECK(projection);
    CHECK(projection->size()<raw->size());
    const auto projectedWire=K::packTransfer(*projection,K::ProjectedFieldMagic,8,K::LocalCap);CHECK(projectedWire);
    CHECK(projectedWire->size()<packed->size());
    const auto projectedBytes=K::unpackTransfer(*projectedWire,K::ProjectedFieldMagic,8,K::LocalCap);
    CHECK(projectedBytes&&*projectedBytes==*projection);
    const A::j3wire::Identity identity{cfg,reg,9,9,b->id.content.origin,*active};
    using S=A::j3wire::Status;
    auto full=A::J3FieldCodec::decode(*raw,identity,b->finalRoot,false);CHECK(full.status==S::Ok&&full.value);
    auto projected=A::J3FieldCodec::decode(*projectedBytes,identity,b->finalRoot,false,true);
    CHECK(projected.status==S::Ok&&projected.value);
    CHECK(projected.value->expectedLocal()==b->finalRoot);
    CHECK(projected.value->bound()->id==nextBound->id&&projected.value->packetHash()==full.value->packetHash());
    CHECK(A::J3FieldCodec::encode(projected.value->bound(),A::j3wire::Kind::Delta,*active)==raw);
    CHECK(A::J3FieldCodec::decode(*projection,identity,b->finalRoot,false).status!=S::Ok);
    CHECK(A::J3FieldCodec::decode(*raw,identity,b->finalRoot,false,true).status!=S::Ok);
    CHECK(A::J3FieldCodec::decode(*projection,identity,b->finalRoot,true,true).status!=S::Ok);
    CHECK(A::J3FieldCodec::decode(*projection,identity,{},false,true).status==S::NeedSnapshot);
    CHECK(A::J3FieldCodec::decode(*projection,identity,nextBound->finalRoot,false,true).status==S::Stale);
    auto corrupt=*projection;corrupt.back()^=1;
    CHECK(A::J3FieldCodec::decode(corrupt,identity,b->finalRoot,false,true).status!=S::Ok);
    corrupt=*projection;corrupt.pop_back();
    CHECK(A::J3FieldCodec::decode(corrupt,identity,b->finalRoot,false,true).status!=S::Ok);
    corrupt=*projection;corrupt.push_back(0);
    CHECK(A::J3FieldCodec::decode(corrupt,identity,b->finalRoot,false,true).status!=S::Ok);
    corrupt=*projection;corrupt[6]=uint8_t(A::j3wire::Kind::Snapshot);
    CHECK(A::J3FieldCodec::decode(corrupt,identity,b->finalRoot,true,true).status!=S::Ok);
    corrupt=*raw;corrupt.back()^=1;
    const auto badProjection=A::J3FieldCodec::projectDelta(corrupt,*active);CHECK(badProjection);
    CHECK(A::J3FieldCodec::decode(*badProjection,identity,b->finalRoot,false,true).status!=S::Ok);
    // Material ID is the last two bytes of the exact one-cell request.
    corrupt=*projection;corrupt[corrupt.size()-33]^=1;
    CHECK(A::J3FieldCodec::decode(corrupt,identity,b->finalRoot,false,true).status!=S::Ok);
    const auto projectedClosure=C::GeometryClosure::deriveVerified(projected.value->bound(),*active);CHECK(projectedClosure);
    CHECK(projectedClosure->stamp()==nextClosure->stamp());
    std::cout<<"PROJECTED_FIELD profile="<<side<<" canonical="<<raw->size()<<" projection="<<projection->size()
        <<" wire_v3="<<packed->size()<<" wire_v4="<<projectedWire->size()<<std::endl;
    const auto receipt=K::packTransfer(*envelope,K::CutoverMagic,W::HeaderBytes,W::transport::cutover(tp));CHECK(receipt);
    CHECK(K::unpackTransfer(*receipt,K::CutoverMagic,W::HeaderBytes,W::transport::cutover(tp))==envelope);
    const C::TransferId transfer{17,9,9,1,1,2,2};
    C::PartHeader header;header.id=transfer;header.profile=tp;header.count=1;header.index=0;
    header.total=uint32_t(packed->size());header.digest=C::payloadHash(*packed);
    C::CutoverReceipt receiver(transfer,{},profile,profile,tp,Mode,std::make_shared<const C::ObjectAdmission>(*admission));
    auto invalid=header;++invalid.id.player;CHECK(!receiver.part(invalid,*receipt,roster));
    auto broken=*receipt;broken.pop_back();CHECK(!receiver.part(header,broken,roster));
    CHECK(receiver.part(header,*receipt,roster));
    const auto admitted=receiver.forTransfer(transfer);
    CHECK(admitted.size()==envelope->size()&&std::equal(admitted.begin(),admitted.end(),envelope->begin()));
    CHECK(receiver.part(header,*receipt,roster));
    CHECK(receiver.part(header,*envelope,roster));
    C::CutoverReceipt legacy(transfer,{},profile,profile,tp,W::TraversalReceipt::Version1);
    CHECK(!legacy.part(header,*receipt,roster));
    const auto expanded=GC::decodeNative(admitted,profile,tp,Mode);CHECK(expanded&&expanded->completed==decoded->completed&&expanded->topology==decoded->topology);
    std::cout<<"TRANSFER_COMPACT profile="<<side<<" field_v2="<<oldPacked->size()<<" field_v3="<<packed->size()
        <<" cutover_raw="<<envelope->size()<<" cutover_v3="<<receipt->size()<<" total_v3="<<packed->size()+receipt->size()<<std::endl;
    namespace Q=C::projectedcutover;
    const auto q=Q::project(*envelope,nextBound,*active);CHECK(q);
    const auto restored=Q::expand(*q,projected.value->bound(),*active);CHECK(restored&&*restored==*envelope);
    const auto one=Q::project(*newBytes,nextBound,*active);CHECK(one);
    CHECK(Q::expand(*one,projected.value->bound(),*active)==newBytes);
    CHECK(!Q::expand(*q,b,*active)&&!Q::project(*envelope,b,*active));
    auto wrong=*q;wrong.back()^=1;CHECK(!Q::expand(wrong,projected.value->bound(),*active));
    wrong=*q;wrong.pop_back();CHECK(!Q::expand(wrong,projected.value->bound(),*active));
    wrong=*q;wrong.push_back(0);CHECK(!Q::expand(wrong,projected.value->bound(),*active));
    wrong=*q;wrong[0]=3;CHECK(!Q::expand(wrong,projected.value->bound(),*active));
    wrong=*q;wrong[1]=255;wrong[2]=255;wrong[3]=255;wrong[4]=255;CHECK(!Q::expand(wrong,projected.value->bound(),*active));
    // First map entry must be an in-range unique canonical ordinal.
    wrong=*q;wrong[5+W::HeaderBytes]=255;wrong[6+W::HeaderBytes]=255;
    CHECK(!Q::expand(wrong,projected.value->bound(),*active));
    wrong=*q;wrong[5+W::HeaderBytes+2]^=1;CHECK(!Q::expand(wrong,projected.value->bound(),*active));
    auto corrupted=*newBytes;corrupted[W::HeaderBytes+16]^=1;
    CHECK(!Q::project(corrupted,nextBound,*active));
    const auto reconstructed=GC::decodeNative(*restored,profile,tp,Mode);CHECK(reconstructed);
    const auto staged=GC::stageNative(*reconstructed,index,*closure,*projectedClosure,*completed,*admission,roster,1);CHECK(staged);
    std::cout<<"PROJECTED_CUTOVER profile="<<side<<" active_raw="<<envelope->size()<<" active_projection="<<q->size()
        <<" single_raw="<<newBytes->size()<<" single_projection="<<one->size()<<std::endl;
    if(!dumpDir.empty())for(const auto& [suffix,data]:std::vector<std::pair<std::string,W::Bytes>>{{"active",*q},{"single",*one}}){
        const auto path=dumpDir/(std::to_string(side)+(dense?"-dense-":"-sparse-")+suffix+".bin");
        CHECK(!std::filesystem::exists(path));
        std::ofstream out(path,std::ios::binary);
        out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));CHECK(out.good());
    }
    CHECK(!GC::stageNative(*decoded,index,*closure,*projectedClosure,*completed,*admission,roster,2));
    auto bad=*decoded;bad.completed.pop_back();
    CHECK(!GC::stageNative(bad,index,*closure,*projectedClosure,*completed,*admission,roster,1));
    CHECK(!index.resolve(projectedClosure->stamp(),cut->seed.members.front(),cut->seed.frame,W::actionStamp(*action)));
    auto resolver=[&](const auto& g,const auto& m,uint64_t tick,const auto& aStamp){return staged->resolve(g,m,tick,aStamp);};
    auto nextOffer=staged->canonicalTerrain(projectedClosure->stamp(),cut->seed.members.front(),cut->seed.frame,W::actionStamp(*action));
    CHECK(nextOffer&&nextOffer->nativeFront->activation==nextBound->id);
    const auto hydrated=W::decode(*newBytes,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,resolver);CHECK(hydrated);
    CHECK(hydrated->seed.members.front().action&&D::sameAction(*hydrated->seed.members.front().action,*action));
    auto frozen=D::topology::FrozenDomain::fromAuthority(hydrated->seed);CHECK(frozen);
    const auto nextInput=continued(*cut,*nextOffer,*nextClosure,Phase::Attached);
    const auto apBinding=[&](D::Key key){return frozen->binding(key);};
    const auto& apBound=projected.value->bound();
    CHECK(apBound!=nextBound&&apBound->finalRoot!=nextBound->finalRoot);
    const auto apField=N::seedField({apBound,N::stampOf(apBound),cut->seed.frame},apBound,frozen->receipt(),p1,scope,cap,coverage,
        [](const F::Material& m){return uint64_t(m.traversal);},apBinding);
    const auto apFrame=TW::NativeFrontStep::prepare(*nextOffer,def,*projectedClosure,*admission,*hydrated,roster,1,p1,apField,coverage,&*action,apBinding);CHECK(apFrame);
    auto apClip=action->clip;++apClip.simTick;apClip.position+=1./60.;
    const auto replay=apFrame->accept(advanceAction(*action,apFrame->view(),Phase::Attached,false,apClip,*apFrame,
        [](const ClipSample&,const ClipSample&,const Decision&,Vec2& velocity){velocity={0,0};return true;}));
    CHECK(replay&&*replay==nextInput);
    submit(nextInput);CHECK(runtime.step(clock.nextNative(),events).stepped);
    CHECK(frozen->step(cut->seed.frame+1,{{p1,0,0,false,*replay},{p2,0,0,false}}));
    const auto authority=capture();CHECK(authority);
    const auto aBytes=W::encode(*authority,W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    const auto fBytes=W::encode({authority->geometry,frozen->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(aBytes&&fBytes);
    const auto& as=authority->seed;const auto& fs=frozen->receipt();
    CHECK(as.frame==fs.frame&&as.geometryRevision==fs.geometryRevision&&as.objectOwners==fs.objectOwners);
    for(size_t i=0;i<as.bodies.size();++i){
        const auto& u=as.bodies[i];const auto& v=fs.bodies[i];
        CHECK(u.key==v.key);
        CHECK(std::hypot(u.pose.p.x-v.pose.p.x,u.pose.p.z-v.pose.p.z)<=.01&&
              std::hypot(u.pose.v.x-v.pose.v.x,u.pose.v.z-v.pose.v.z)<=.02&&
              std::abs(u.pose.angle-v.pose.angle)<=.0001&&std::abs(u.pose.omega-v.pose.omega)<=.0001);
        std::cout<<"BODY_DIFF "<<u.key.id<<" pos="<<std::hypot(u.pose.p.x-v.pose.p.x,u.pose.p.z-v.pose.p.z)
            <<" vel="<<std::hypot(u.pose.v.x-v.pose.v.x,u.pose.v.z-v.pose.v.z)<<" angle="<<std::abs(u.pose.angle-v.pose.angle)
            <<" omega="<<std::abs(u.pose.omega-v.pose.omega)<<std::endl;
    }
    for(size_t i=0;i<as.members.size();++i){
        const auto& u=as.members[i];const auto& v=fs.members[i];
        std::cout<<"MEMBER_DIFF "<<u.player<<" cmd="<<u.lastCommand<<","<<v.lastCommand<<" action="<<bool(u.action)<<","<<bool(v.action)
            <<" equal="<<(u.action&&v.action&&D::sameAction(*u.action,*v.action))<<std::endl;
    }
    std::cout<<"WIRE sizes "<<aBytes->size()<<","<<fBytes->size()<<" firstdiff="<<std::distance(aBytes->begin(),std::mismatch(aBytes->begin(),aBytes->end(),fBytes->begin(),fBytes->end()).first)<<std::endl;
    CHECK(as.members.front().action&&fs.members.front().action&&D::sameAction(*as.members.front().action,*fs.members.front().action));
    // Exact replay on independently reconstructed accepted new geometry.
    // Warm authority physics need not be bit-identical to a cold NP world.
    auto repeat=D::topology::FrozenDomain::fromAuthority(hydrated->seed);CHECK(repeat);
    CHECK(repeat->step(cut->seed.frame+1,{{p1,0,0,false,*replay},{p2,0,0,false}}));
    const auto repeated=W::encode({authority->geometry,repeat->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(repeated&&*repeated==*fBytes);
    // Compare the actual warm-authority state, do not erase or hide drift.
    // Final correction must exactly rehydrate the authoritative receipt.
    const auto corrected=W::decode(*aBytes,W::Profile::Legacy,W::transport::Profile::Scaled,Mode,resolver);CHECK(corrected);
    auto correction=D::topology::FrozenDomain::fromAuthority(corrected->seed);CHECK(correction);
    const auto correctedBytes=W::encode({authority->geometry,correction->receipt(),{}},W::Profile::Legacy,W::transport::Profile::Scaled,Mode);
    CHECK(correctedBytes&&*correctedBytes==*aBytes);
    std::cout<<"PROJECTED_AP_CONTINUATION_REPLAY profile="<<side<<" PASS\n";
 }
 std::cout<<"PASS "<<checks<<" focused native cutover checks\n";
}
