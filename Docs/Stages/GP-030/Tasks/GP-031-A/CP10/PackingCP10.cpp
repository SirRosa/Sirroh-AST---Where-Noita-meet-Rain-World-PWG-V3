#include "WorldField/J3ReplicaOwnerA.h"
#include "Physics2D/GP020Terrain/JointRuntime32.h"
#include "Physics2D/GP020Terrain/J3ReplicaDomain32.h"
#include "PWGv3TerrainF6Fixture.h"
#include "Physics2D/GP020Terrain/J3FixedProfile32.h"
#include "Physics2D/GP020Terrain/J3NPCompact32.h"
#include "WorldField/ScaledFixtureA.h"
#include "WorldField/F6AccountingA.h"
#include "Physics2D/GP020Terrain/J3ExactReceipt32.h"
#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
#include "WorldField/J3InitialPacing32.h"
#include <iostream>
#include <thread>
#include <cstdlib>
using namespace pwg::field;
namespace A=pwg::field::a2;namespace P=A::j1prep;namespace J=pwg::j1;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
using R=A::J1RenderOwner;
struct Batch:R::Batch{};
struct Backend:R::Backend {
    int built=0,retired=0;bool pending=false;
    J::RenderEvidence evidence()const noexcept override{return J::RenderEvidence::PortableMock;}
    R::Build buildHidden(const J::ContentLease&)override{++built;return {J::Code::Ok,std::make_unique<Batch>()};}
    J::Code pollUpload(R::Batch&)override{return J::Code::Ok;}
    J::Code submitVisibility(R::Batch&,R::Batch*,uint64_t&)override{return J::Code::Invalid;}
    J::Code pollVisibility(R::Batch&)override{return J::Code::Invalid;}
    J::Code beginRetire(R::Batch&)override{++retired;return J::Code::Ok;}
    J::Code pollRetired(R::Batch&)override{return pending?J::Code::Pending:J::Code::Ok;}
};
// Portable oracle only. FieldStore commit here is NOT a native joint receipt.
static J::BoundLease collect(FieldStore& store,P::Result result,const A::ActiveSet& active,uint64_t request){
    CHECK(result.content);auto& c=*result.content;
    auto v=std::make_shared<J::ContentView>();auto root=c.prepared.preview();
    v->id.request={root->config().world,1,9,request};v->id.baseTx=c.base->transaction();
    v->id.nextTx=root->transaction();v->id.geometryRevision=root->transaction();v->id.job=request+1;
    v->id.origin=f6render::origin();v->base=c.base;v->unboundPreview=root;
    v->geometry=std::move(c.geometry);v->render=std::move(c.render);
    v->totalCells=c.cells;v->totalRuns=c.runs;v->chargedBytes=c.chargedBytes;
    for(auto key:active.owners()){auto d=root->derived(key);v->owners.push_back({key,d->owner,d->dependencies});}
    for(auto [id,n]:c.sink)v->sink.push_back({id,n});
    for(auto& f:c.invalidated)v->invalidated.push_back({1,f.owner.key,f.halo,f.descriptor.a,f.descriptor.direction,v->id.origin.revision});
    std::sort(v->invalidated.begin(),v->invalidated.end(),P::featureLess);
    v->id.digest=P::canonicalDigest(*v);
    CHECK(A::admitContent(v,active));CHECK(store.commit(c.prepared,root->tick())==PublishError::None);
    return std::make_shared<J::BoundView>(J::BoundView{{v->id,root->tick()-1,root->tick(),int64_t(root->tick())},v,store.read()});
}
int main(){
 for(uint16_t side:{uint16_t(128),uint16_t(256)}){
    f6render::Spec spec{side,side==128?10:5,f6render::Shape::Radial};
    auto cfg=f6render::config(side,spec.cm);auto reg=f6render::registry();auto keys=f6render::owners();
    auto selectedConfig=cfg;
    auto profile=A::scaledfixture::SelectFixture(selectedConfig,side);CHECK(profile);const auto active=*profile;
    CHECK(selectedConfig.side==cfg.side&&selectedConfig.cellCmNumerator==cfg.cellCmNumerator);
    CHECK(active.owners()==keys);
    const auto lim=A::scaledfixture::FixtureLimits(active);
    CHECK(lim.maxOwners==4&&lim.maxResidentChunks==16&&lim.maxRuns==512&&lim.maxCells==active.cells());
    CHECK(!A::scaledfixture::SelectFixture(selectedConfig,512));
    auto legacy=A::scaledfixture::SelectFixture(selectedConfig,0);CHECK(legacy&&legacy->isLegacy());
    CHECK(selectedConfig.side==128&&selectedConfig.cellCmNumerator==10&&A::scaledfixture::FixtureLimits(*legacy).maxCells==512*1024);
    CHECK(active.resident().size()==16&&active.cells()==16*size_t(side)*side);
    // Real fixture helper: preserve the same physical floor for both scaled profiles.
    const auto floorBottom=uint16_t(200/spec.cm),floorThickness=uint16_t(100/spec.cm);
    auto floor=P::fixture(cfg,*reg,1,floorBottom,floorThickness,7,42,active);
    CHECK(floor.size()==16);
    bool exactFloor=true;
    for(auto k:active.resident()){
        auto it=floor.find(k);CHECK(it!=floor.end());
        const auto& c=*it->second;
        for(uint16_t z=0;z<side;++z)for(uint16_t x=0;x<side;++x)
            exactFloor=exactFloor&&(c.at(x,z)==(k.z==0&&z>=floorBottom&&z<floorBottom+floorThickness?(k.x<0?7:42):0));
    }
    CHECK(exactFloor);
    CHECK(P::fixture(cfg,*reg,1,0,floorThickness,7,42,active).empty());
    auto wrongCfg=cfg;wrongCfg.cellCmNumerator++;
    CHECK(P::fixture(wrongCfg,*reg,1,floorBottom,floorThickness,7,42,active).empty());
    auto floorStore=FieldStore::create(cfg,reg,std::move(floor),active.fieldLimits());CHECK(floorStore);
    auto floorContent=P::prepareInitial(*floorStore,floorStore->read(),1,f6render::origin(),1,64*1024*1024,active);
    CHECK(floorContent.content);
    CHECK(floorContent.content->geometry.size()==4&&floorContent.content->render.size()==4);
    // Reconstruct the actual ordinary F9/F10 catch-pilot field shape,
    // including the retained lower platform row, from the native fixture.
    const uint16_t scale=uint16_t(10/spec.cm);
    auto flat=P::fixture(cfg,*reg,1,uint16_t(2*scale),scale,7,42,active);
    for(int x=-2;x<=1;++x){
        Key key{x,0};const auto& old=*flat.at(key);
        std::vector<MaterialId> cells(size_t(side)*side);
        for(uint16_t z=0;z<side;++z)for(uint16_t i=0;i<side;++i)
            cells[size_t(z)*side+i]=(z<scale?(x<0?7:42):old.at(i,z));
        auto next=Chunk::create(old.stamp(),side,std::move(cells),*reg);CHECK(next);
        flat[key]=std::move(next);
    }
    auto catchStore=FieldStore::create(cfg,reg,std::move(flat),active.fieldLimits());CHECK(catchStore);
    auto flatBound=collect(*catchStore,P::prepareInitial(*catchStore,catchStore->read(),1,f6render::origin(),1,64*1024*1024,active),active,0);
    CHECK(flatBound->source->totalRuns==8);
    namespace Pack=d32::terrain::j3;
    auto flatWire=A::J3FieldCodec::encode(flatBound,A::j3wire::Kind::Snapshot,active);CHECK(flatWire);
    auto flatPacked=Pack::packRepairField(*flatWire,true,pwg::j3transport::Profile::Scaled);CHECK(flatPacked);
    CHECK(Pack::unpackRepairField(*flatPacked,true,pwg::j3transport::Profile::Scaled)==flatWire);
    std::cout<<"CP10_FLAT side="<<side<<" raw="<<flatWire->size()<<" packed="<<flatPacked->size()<<" envelope="<<unsigned((*flatPacked)[3])<<std::endl;
    CHECK(flatPacked->size()<2048&&(*flatPacked)[3]==2);
    using TP=pwg::j3transport::Profile;
    A::j3wire::Identity flatIdentity{cfg,reg,1,9,f6render::origin(),active};
    auto flatDecoded=A::J3FieldCodec::decode(*Pack::unpackRepairField(*flatPacked,true,TP::Scaled),flatIdentity,{},true);
    CHECK(flatDecoded.status==A::j3wire::Status::Ok&&flatDecoded.value);
    auto flatRoot=catchStore->read();
    std::vector<P::Removal> seam;
    const uint16_t half=uint16_t(12*scale);
    for(int x:{-1,0}){
        Key key{x,0};const auto& c=*flatRoot->chunks().at(key);
        for(uint16_t z=uint16_t(2*scale);z<uint16_t(3*scale);++z)
            for(uint16_t i=x<0?uint16_t(side-half):0;i<(x<0?side:half);++i)
                seam.push_back({{key,i,z},c.stamp(),c.at(i,z)});
    }
    CHECK(seam.size()==size_t(24)*scale*scale);
    auto flat2=collect(*catchStore,P::prepareRemoval(*catchStore,flatRoot,1,1,seam,f6render::origin(),2,64*1024*1024,active),active,1);
    auto flatDelta=A::J3FieldCodec::encode(flat2,A::j3wire::Kind::Delta,active);CHECK(flatDelta);
    CHECK(Pack::fieldPackingAllowed(false,2,false,false,TP::Scaled));
    CHECK(!Pack::fieldPackingAllowed(false,1,false,false,TP::Scaled));
    CHECK(!Pack::fieldPackingAllowed(false,2,true,false,TP::Scaled));
    CHECK(!Pack::fieldPackingAllowed(false,2,false));
    auto packedDelta=Pack::packRepairField(*flatDelta,true,TP::Scaled);CHECK(packedDelta&&packedDelta->size()<=flatDelta->size());
    auto unpackedDelta=Pack::unpackRepairField(*packedDelta,true,TP::Scaled);CHECK(unpackedDelta&&*unpackedDelta==*flatDelta);
    auto receivedDelta=A::J3FieldCodec::decode(*unpackedDelta,flatIdentity,flatBound->finalRoot,false);
    CHECK(receivedDelta.status==A::j3wire::Status::Ok&&receivedDelta.value);
    std::cout<<"CP10_FLAT_DELTA side="<<side<<" raw="<<flatDelta->size()<<" packed="<<packedDelta->size()<<" envelope="<<unsigned((*packedDelta)[3])<<std::endl;


    if(side==128){
        auto oldFloor=P::fixture(cfg,*reg,1,floorBottom,floorThickness,7,42);
        CHECK(oldFloor.size()==12);
        bool unchanged=true;
        for(int z=-1;z<=1;++z)for(int x=-2;x<=1;++x){
            auto c=oldFloor.at({x,z});
            for(uint16_t j=0;j<128;++j)for(uint16_t i=0;i<128;++i)
                unchanged=unchanged&&(c->at(i,j)==(z==0&&j>=floorBottom&&j<floorBottom+floorThickness?(x<0?7:42):0));
        }
        CHECK(unchanged);
    }

    auto duplicate=keys;duplicate.push_back(keys.back());CHECK(!A::ActiveSet::create(cfg,duplicate,512));
    std::reverse(duplicate.begin(),duplicate.end());CHECK(!A::ActiveSet::create(cfg,duplicate,512));
    CHECK(!A::ActiveSet::create(cfg,{{INT64_MAX,0}},512));CHECK(!A::ActiveSet::create(cfg,keys,513));
    auto distant=A::ActiveSet::create(cfg,{{INT64_MIN+1,0}},512);CHECK(distant);
    CHECK(distant->accepts(a1::Origin{{INT64_MIN+1,0},1,2}));CHECK(!distant->accepts(f6render::origin()));
    auto chunks=f6render::chunks(spec,*reg);auto store=FieldStore::create(cfg,reg,chunks,active.fieldLimits());CHECK(store);
    auto initial=store->read();CHECK(P::validateRoot(*initial,1,active)==P::Error::None);
    CHECK(P::validateRoot(*initial,2,active)==P::Error::Stale);
    auto missing=chunks;missing.erase(missing.begin());
    auto partial=FieldStore::create(cfg,reg,missing,active.fieldLimits());CHECK(partial);
    CHECK(P::prepareInitial(*partial,partial->read(),1,f6render::origin(),1,64*1024*1024,active).error==P::Error::MissingHalo);
    CHECK(P::prepareInitial(*store,initial,1,f6render::origin(),1,1,active).error==P::Error::Bounds);
    auto b1=collect(*store,P::prepareInitial(*store,initial,1,f6render::origin(),1,64*1024*1024,active),active,0);
    auto root1=store->read();auto feature=root1->feature({-1,-1},0);CHECK(root1->resolve(feature));
    std::vector<P::Removal> removals;
    for(const auto& e:f6render::edits(root1,spec))for(auto c:e.cells)
        removals.push_back({{e.expected.key,c.x,c.z},e.expected,root1->chunks().at(e.expected.key)->at(c.x,c.z)});
    CHECK(!removals.empty());
    auto changed=collect(*store,P::prepareRemoval(*store,root1,1,1,removals,f6render::origin(),2,64*1024*1024,active),active,1);
    CHECK(root1->resolve(feature)&&!store->read()->resolve(feature));
    CHECK(changed->source->totalRuns>8&&changed->source->totalCells==active.cells());
    namespace D=d32;namespace N=D::terrain::j3;
    auto closure=N::GeometryClosure::deriveVerified(changed,active);CHECK(closure);
    CHECK(!N::GeometryClosure::deriveVerified(changed));
    auto firstClosure=N::GeometryClosure::deriveVerified(b1,active);CHECK(firstClosure);
    auto terrain=firstClosure->prepareTerrainOnly();CHECK(terrain);auto nativeProof=D::topology::AuthorityReceipt::captureTerrainOnly(*terrain,pwg::j3transport::Profile::Scaled);CHECK(nativeProof&&nativeProof->records==b1->source->totalRuns);
    D::topology::Seed seed;seed.epoch=9;seed.frame=2;seed.revision=242;seed.geometryRevision=2;
    seed.originId=1;seed.nativeOrigin=1;seed.ownPlayer=1;seed.transportProfile=pwg::j3transport::Profile::Scaled;
    uint64_t nativeId=0;
    auto cm=[](a1::Metres v){return D::cm({float(v.x),float(v.z)});};
    for(auto& packet:changed->source->geometry)for(auto& r:packet.runs)
        seed.segments.push_back({{9,++nativeId},cm(r.a),cm(r.b),true,cm(r.ghostBefore),cm(r.ghostAfter),.7f});
    for(uint64_t player=1;player<=2;++player){
        D::Key body{9,++nativeId};D::topology::Body descriptor;
        descriptor.key=body;descriptor.shape=D::topology::Shape::Capsule;descriptor.half={25,75};
        descriptor.mass=80;descriptor.friction=0;descriptor.lock=true;descriptor.pose.p={float(player*100),1000};
        seed.bodies.push_back(descriptor);
        seed.members.push_back({player,1,body,0,{body,0,0,false},0});
    }
    seed.high=nativeId;CHECK(D::topology::valid(seed));
    D::wire::Packet native{closure->stamp(),seed};CHECK(closure->matches(native));
    auto nativeWire=D::wire::encode(native,D::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled);CHECK(nativeWire);
    CHECK(!D::wire::decode(*nativeWire));
    auto decodedNative=D::wire::decode(*nativeWire,D::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled);
    CHECK(decodedNative&&closure->matches(*decodedNative));
    N::Roster roster{};
    for(size_t i=0;i<2;++i)roster[i]={seed.members[i].player,seed.members[i].generation,seed.members[i].capsule,25,75,80};
    N::TransferId channel{cfg.world,1,9,1,1,0,0};
    N::PartHeader header{{cfg.world,1,9,1,1,1,2},1,0,1,{},pwg::j3transport::Profile::Scaled};
    N::CutoverReceipt cutover(channel,{},D::wire::Profile::Legacy,D::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled);
    CHECK(cutover.part(header,*nativeWire,roster));
    N::FixedProfile legacyFixed(channel);
    CHECK(!legacyFixed.acceptsFirst(header,*nativeWire,roster));
    CHECK(!legacyFixed.decode(*nativeWire,roster));
    N::FixedProfile scaledFixed(channel,{},D::wire::Profile::Legacy,D::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled);
    CHECK(scaledFixed.acceptsFirst(header,*nativeWire,roster));
    CHECK(scaledFixed.decode(*nativeWire,roster));
    auto wrongHeader=header;
    wrongHeader.profile=pwg::j3transport::Profile::Legacy;
    CHECK(!scaledFixed.acceptsFirst(wrongHeader,*nativeWire,roster));
    wrongHeader=header; ++wrongHeader.id.transaction;
    CHECK(!scaledFixed.acceptsFirst(wrongHeader,*nativeWire,roster));
    auto wrongRoster=roster; ++wrongRoster[0].generation;
    CHECK(!scaledFixed.decode(*nativeWire,wrongRoster));
    const N::NPStamp np{int32_t(seed.epoch),int32_t(seed.frame),int32_t(seed.revision),int32_t(seed.geometryRevision),int32_t(seed.nativeOrigin),int32_t(seed.members[0].capsule.id),false};
    CHECK(!N::npSyntax(*decodedNative,np,D::wire::Profile::Legacy));
    CHECK(N::npSyntax(*decodedNative,np,D::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled));
    CHECK(N::npSyntax(*nativeWire,N::ScaledNP,np));
    CHECK(!N::npSyntax(*nativeWire,N::LegacyNP,np));
    CHECK(!N::npSyntax(*nativeWire,N::AttachedNP,np));
    CHECK(!N::npSyntax(*nativeWire,4,np));
    CHECK(scaledFixed.protocol()==N::ScaledNP&&legacyFixed.protocol()==N::LegacyNP);
    CHECK(scaledFixed.decodeNP(*nativeWire,N::ScaledNP,np,roster));
    CHECK(!legacyFixed.decodeNP(*nativeWire,N::ScaledNP,np,roster));
    auto wrongNP=np;++wrongNP.frame;CHECK(!scaledFixed.decodeNP(*nativeWire,N::ScaledNP,wrongNP,roster));
    wrongNP=np;++wrongNP.epoch;CHECK(!scaledFixed.decodeNP(*nativeWire,N::ScaledNP,wrongNP,roster));
    CHECK(!scaledFixed.decodeNP(*nativeWire,N::ScaledNP,np,wrongRoster));
    CHECK(N::npProtocol(D::wire::Profile::Attached,pwg::j3transport::Profile::Scaled)==0);
    namespace C=N::npcompact;
    auto packed=C::pack(*nativeWire,C::Mode::Scaled);CHECK(packed);
    auto unpacked=C::unpack(*packed,nativeWire->size(),C::Mode::Scaled);CHECK(unpacked&&*unpacked==*nativeWire);
    auto badPacked=*packed;badPacked.push_back(0);
    CHECK(!C::unpack(badPacked,nativeWire->size(),C::Mode::Scaled));
    CHECK(!C::unpack(*packed,C::rawCap(C::Mode::Scaled)+1,C::Mode::Scaled));
    CHECK(!C::pack(D::wire::Bytes(C::rawCap(C::Mode::Scaled)+1),C::Mode::Scaled));
    if(nativeWire->size()>C::rawCap())CHECK(!C::pack(*nativeWire));
    N::ExactReceiptInbox scaledInbox(D::wire::Profile::Legacy,D::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled);
    N::ExactReceiptInbox legacyInbox;
    CHECK(!legacyInbox.offer(seed.frame,*nativeWire,*nativeWire));
    CHECK(!scaledInbox.offer(seed.frame+1,*nativeWire,*nativeWire));
    CHECK(scaledInbox.offer(seed.frame,*nativeWire,*nativeWire));
    CHECK(!scaledInbox.offer(seed.frame,*nativeWire,*nativeWire));
    CHECK(!scaledInbox.takeThrough(seed.frame-1));
    auto exact=scaledInbox.takeThrough(seed.frame);CHECK(exact&&*exact==*nativeWire);
    CHECK(!scaledInbox.takeThrough(seed.frame));
    std::cout<<"NP6 exact raw="<<nativeWire->size()<<" packed="<<packed->size()<<" segments="<<seed.segments.size()<<"\n";
    auto nextSeed=seed; ++nextSeed.frame;
    CHECK(!scaledFixed.decodeNP(*nativeWire,N::LegacyNP,np,roster));
    auto predicted=scaledFixed.prediction(*decodedNative,nextSeed,roster);CHECK(predicted);
    auto nextNP=np;++nextNP.frame;
    CHECK(scaledFixed.decodeNP(*predicted,N::ScaledNP,nextNP,roster));
    CHECK(!legacyFixed.decodeNP(*predicted,N::LegacyNP,nextNP,roster));
    if(side==128){
        auto oldPacket=native;oldPacket.seed.transportProfile=pwg::j3transport::Profile::Legacy;
        auto oldBytes=D::wire::encode(oldPacket);CHECK(oldBytes);
        auto oldHeader=header;oldHeader.profile=pwg::j3transport::Profile::Legacy;
        CHECK(legacyFixed.acceptsFirst(oldHeader,*oldBytes,roster));
        CHECK(legacyFixed.decodeNP(*oldBytes,N::LegacyNP,np,roster));
        CHECK(!scaledFixed.decodeNP(*oldBytes,N::ScaledNP,np,roster));
        CHECK(!N::npSyntax(*oldBytes,N::ScaledNP,np));
        auto oldPacked=C::pack(*oldBytes);CHECK(oldPacked);
        CHECK(C::unpack(*oldPacked,oldBytes->size())==oldBytes);
        auto oldNext=oldPacket.seed;++oldNext.frame;
        CHECK(legacyFixed.prediction(oldPacket,oldNext,roster));
        CHECK(!scaledFixed.acceptsFirst(oldHeader,*oldBytes,roster));
    }
    std::cout<<"FIXED: explicit scaled receipt accepted, mismatch rejected side="<<side<<" bytes="<<nativeWire->size()<<"\n";

    D::wire::Gate gate(D::wire::Profile::Legacy,pwg::j3transport::Profile::Scaled);
    CHECK(gate.inspect(*nativeWire,native)==D::wire::Admission::RequiresReseed);
    auto frozen=D::topology::FrozenDomain::fromAuthority(seed);CHECK(frozen);
    CHECK(frozen->step(3,{seed.members[0].last,seed.members[1].last}));CHECK(frozen->receipt().frame==3);CHECK(frozen->restore(2));

    CHECK(!A::J3FieldCodec::encode(changed,A::j3wire::Kind::Snapshot)); // v1 must refuse, never truncate.
    A::j3wire::Identity identity{cfg,reg,1,9,f6render::origin(),active};
    auto snapshot=A::J3FieldCodec::encode(b1,A::j3wire::Kind::Snapshot,active);
    auto delta=A::J3FieldCodec::encode(changed,A::j3wire::Kind::Delta,active);
    auto resync=A::J3FieldCodec::encode(changed,A::j3wire::Kind::Snapshot,active);
    CHECK(snapshot&&delta&&resync);CHECK((*snapshot)[4]==2);
    namespace Pace=pwg::j3pace;
    using Clock=Pace::ProgressWindow::Clock;
    const auto tp=pwg::j3transport::Profile::Scaled;
    Pace::ProgressWindow progress;N::FieldAssembler field(channel,tp);
    int64_t timeline=0;
    // Use real encoded canonical field and actual bounded packing. This is
    // simulated delivery at the measured small-fragment rate, NOT UE RPC.
    auto transfer=[&](const std::vector<uint8_t>& raw,uint64_t tx,uint64_t serial,bool full,size_t cutoverBytes){
        auto packed=N::packRepairField(raw,N::fieldPackingAllowed(full,tx,false,true,tp),tp);CHECK(packed);
        auto begin=timeline;
        auto digest=N::payloadHash(*packed);
        const uint16_t count=uint16_t((packed->size()+N::PartMax-1)/N::PartMax);
        for(uint16_t i=0;i<count;++i){
            const auto part=std::span<const uint8_t>(*packed).subspan(size_t(i)*N::PartMax,std::min(N::PartMax,packed->size()-size_t(i)*N::PartMax));
            N::PartHeader h{{channel.world,channel.fieldEpoch,channel.domainEpoch,channel.player,channel.pawnGeneration,serial,tx},uint32_t(packed->size()),i,count,digest,tp};
            Pace::Key k{int32_t(channel.world),int32_t(channel.domainEpoch),int32_t(channel.player),int32_t(channel.pawnGeneration),int32_t(packed->size()),int64_t(serial),int64_t(tx),i,count,digest,tp};
            std::vector<uint8_t> envelope(size_t(Pace::LogicalHeader)+(i?0:cutoverBytes),0);
            envelope.insert(envelope.end(),part.begin(),part.end());
            Pace::Assembly fragments;
            int32_t offset=0,total=int32_t(envelope.size());
            while(offset<total){
                int32_t n=std::min(40,total-offset);
                auto now=Clock::time_point(std::chrono::milliseconds(timeline));
                CHECK(progress.observe(k,total,offset,n,i==0,tx>1,now));
                CHECK(fragments.push(k,total,offset,std::span<const uint8_t>(envelope).subspan(size_t(offset),size_t(n)))==(offset+n==total?Pace::Status::Complete:Pace::Status::Pending));
                if(field.assembling())CHECK(field.fragmentProgress(h,now));
                CHECK(progress.allows(tx,now)&&!field.expire(now));
                offset+=n;timeline+=93;
            }
            auto reconstructed=fragments.take();CHECK(reconstructed&&*reconstructed==envelope);
            auto received=std::span<const uint8_t>(*reconstructed).last(part.size());
            CHECK(field.accept(h,received,Clock::time_point(std::chrono::milliseconds(timeline)))==(i+1==count?N::PartStatus::Complete:N::PartStatus::Pending));
        }
        auto got=field.take();CHECK(got&&*got==*packed);
        auto unpacked=N::unpackRepairField(std::move(*got),N::fieldPackingAllowed(full,tx,false,true,tp),tp);CHECK(unpacked&&*unpacked==raw);
        CHECK(progress.finish(tx));
        std::cout<<"CP08 actual canonical bytes side="<<side<<" tx="<<tx<<" raw="<<raw.size()<<" packed="<<packed->size()<<" parts="<<count<<" modeled_ms="<<timeline-begin<<"\n";
    };
    transfer(*snapshot,1,1,true,nativeWire->size());
    transfer(*delta,2,2,false,nativeWire->size());

    auto installed=A::J3FieldCodec::decode(*snapshot,identity,{},true);
    CHECK(installed.status==A::j3wire::Status::Ok&&installed.value);
    CHECK(!A::J3ReplicaOwner::create(installed.value,true));
    auto replica=A::J3ReplicaOwner::create(installed.value,true,{},active);CHECK(replica);
    CHECK(replica->inspect(*snapshot)==J::Code::Ok);
    auto beforeMetrics=replica->accounting();CHECK(beforeMetrics&&beforeMetrics->rootCount==1&&beforeMetrics->pending==0);
    CHECK(replica->stage(installed.value)==J::Code::Ok&&!replica->committedRoot());
    auto afterMetrics=replica->accounting();CHECK(afterMetrics&&afterMetrics->rootCount==3&&afterMetrics->pending==1&&afterMetrics->contentCount==1);
    CHECK(afterMetrics->rootChargeBytes>beforeMetrics->rootChargeBytes&&afterMetrics->contentChargeBytes==installed.value->bound()->source->chargedBytes);
    const auto sizes=A::f6Bytes(installed.value->bound());CHECK(sizes);
    CHECK(sizes->owners==4&&sizes->resident==16&&sizes->rawCells==size_t(side)*side*16*sizeof(MaterialId));
    CHECK(sizes->rawChannels==size_t(side)*side*4*sizeof(uint16_t)&&sizes->bgraPerBatch==size_t(side)*side*4*4);
    CHECK(sizes->runs==installed.value->bound()->source->totalRuns&&sizes->chargedContent==installed.value->bound()->source->chargedBytes);
    CHECK(!A::f6Bytes({}));
    bool wrongThread=false;std::thread other([&]{wrongThread=!replica->accounting();});other.join();CHECK(wrongThread);
    std::cout<<"F6 side="<<side<<" raw_cells="<<sizes->rawCells<<" raw_channels="<<sizes->rawChannels<<" bgra_batch="<<sizes->bgraPerBatch<<" staged_root_charge="<<afterMetrics->rootChargeBytes<<" staged_content_charge="<<afterMetrics->contentChargeBytes<<"\n";
    auto rawReplica=std::make_unique<Backend>();R replicaRenderer(std::move(rawReplica),active);
    auto stagedReplica=replicaRenderer.stageReplica(installed.value,installed.value->bound()->source->base);
    CHECK(stagedReplica.code==J::Code::Ok);
    CHECK(replicaRenderer.pollReady(*stagedReplica.token)==J::Code::Ok);
    stagedReplica.token.reset();CHECK(replicaRenderer.pollRetirement()==J::Code::Ok);

    auto updated=A::J3FieldCodec::decode(*delta,identity,installed.value->bound()->finalRoot,false);
    CHECK(updated.status==A::j3wire::Status::Ok&&updated.value->bound()->id==changed->id);
    CHECK(A::admitContent(updated.value->bound()->source,active));
    auto recovered=A::J3FieldCodec::decode(*resync,identity,{},true);
    CHECK(recovered.status==A::j3wire::Status::Ok&&recovered.value->bound()->id==changed->id);
    auto corrupt=*delta;corrupt.back()^=1;CHECK(!A::J3FieldCodec::decode(corrupt,identity,installed.value->bound()->finalRoot,false).value);
    corrupt=*delta;corrupt.push_back(0);CHECK(!A::J3FieldCodec::decode(corrupt,identity,installed.value->bound()->finalRoot,false).value);
    corrupt=*snapshot;corrupt.pop_back();CHECK(!A::J3FieldCodec::decode(corrupt,identity,{},true).value);
    auto wrong=identity;++wrong.fieldEpoch;CHECK(!A::J3FieldCodec::decode(*snapshot,wrong,{},true).value);
    wrong=identity;wrong.active=A::ActiveSet::legacy();CHECK(!A::J3FieldCodec::decode(*snapshot,wrong,{},true).value);
    CHECK(A::J3FieldCodec::decode(*delta,identity,{},false).status==A::j3wire::Status::NeedSnapshot);
    CHECK(A::J3FieldCodec::decode(*delta,identity,updated.value->bound()->finalRoot,false).status==A::j3wire::Status::Stale);
    std::cout<<"v2 snapshot="<<snapshot->size()<<" delta="<<delta->size()<<" resync="<<resync->size()<<"\n";
    if(side==256){CHECK(snapshot->size()>A::j3wire::MaxMessage);CHECK(changed->source->totalRuns==240);auto low=A::ActiveSet::create(cfg,keys,128);CHECK(low);
        auto cap=store->captureForPreparation(store->read());CHECK(cap);
        auto tooMany=P::collect(store->prepare(store->read(),3,3,{}),store->read(),1,f6render::origin(),3,{},64*1024*1024,*low);
        CHECK(tooMany.error==P::Error::Bounds&&!tooMany.content);CHECK(store->read()==changed->finalRoot);
    }
    auto bad=std::make_shared<J::ContentView>(*changed->source);bad->geometry[0].runs[0].a.x+=1;
    CHECK(!A::admitContent(bad,active));
    bad=std::make_shared<J::ContentView>(*changed->source);bad->render[0].channels[0]=65535;CHECK(!A::admitContent(bad,active));
    bad=std::make_shared<J::ContentView>(*changed->source);++bad->id.job;CHECK(!A::admitContent(bad,active));
    bad=std::make_shared<J::ContentView>(*changed->source);++bad->id.origin.revision;CHECK(!A::admitContent(bad,active));
    bad=std::make_shared<J::ContentView>(*changed->source);std::swap(bad->owners[0],bad->owners[1]);CHECK(!A::admitContent(bad,active));
    // Real owner dispatch/cancellation/retained candidate accounting; no forged permit.
    std::thread task;A::Budget budget;budget.roots=3;
    auto owner=A::J1FieldOwner::create(cfg,reg,chunks,1,[&](std::function<void()> job){task=std::thread(std::move(job));return true;},true,budget,10000,active);CHECK(owner);
    J::FixtureLimits limits{4,16,512,active.cells(),1};J::RequestKey key{cfg.world,1,9,0};
    CHECK(owner->beginInitial(9,f6render::origin(),{}).code==J::Code::Invalid);
    CHECK(owner->beginInitial(9,f6render::origin(),limits).code==J::Code::Pending);task.join();
    auto candidate=owner->poll(key);CHECK(candidate.code==J::Code::Ok&&A::admitContent(candidate.lease,active));
    auto measured=owner->accounting();CHECK(measured&&measured->workerJob==candidate.lease->id.job&&measured->workerMicros>0);
    CHECK(measured->pending==1&&measured->rootCount>=2&&measured->contentCount==1&&measured->contentChargeBytes==candidate.lease->chargedBytes);
    std::cout<<"F6 worker_us="<<measured->workerMicros<<" root_charge="<<measured->rootChargeBytes<<" content_charge="<<measured->contentChargeBytes<<"\n";
    auto raw=std::make_unique<Backend>();auto backend=raw.get();R renderer(std::move(raw),active);
    auto stage=renderer.stage(candidate.lease);CHECK(stage.code==J::Code::Ok&&backend->built==1);
    CHECK(renderer.pollReady(*stage.token)==J::Code::Ok);
    backend->pending=true;renderer.discard(*stage.token);
    CHECK(renderer.stage(candidate.lease).code==J::Code::Busy);
    CHECK(renderer.pollRetirement()==J::Code::Pending&&backend->retired==1);
    backend->pending=false;CHECK(renderer.pollRetirement()==J::Code::Ok);
    auto again=renderer.stage(candidate.lease);CHECK(again.code==J::Code::Ok);
    again.token.reset();CHECK(renderer.pollRetirement()==J::Code::Ok);
    CHECK(owner->cancel(key)==J::Code::Cancelled);CHECK(owner->diagnosticRoot()->transaction()==0);
    CHECK(owner->beginInitial(9,f6render::origin(),limits).code==J::Code::Pending);task.join();
    auto next=owner->poll(key);CHECK(next.lease&&next.lease->id.job!=candidate.lease->id.job&&next.lease->id.digest==candidate.lease->id.digest);
    CHECK(owner->cancel(key)==J::Code::Cancelled);
    CHECK(owner->beginInitial(9,f6render::origin(),limits).code==J::Code::Backpressure);
    auto blocked=owner->accounting();CHECK(blocked&&blocked->rootCount==3&&blocked->contentCount==2&&blocked->pending==0);
    stage.token.reset();candidate.lease.reset();next.lease.reset();
    auto freed=owner->accounting();CHECK(freed&&freed->rootCount==1&&freed->contentCount==0&&freed->rootChargeBytes<blocked->rootChargeBytes);
    std::cout<<"F6 retained roots "<<blocked->rootCount<<" -> "<<freed->rootCount<<" content "<<blocked->contentCount<<" -> "<<freed->contentCount<<"\n";
    CHECK(owner->beginInitial(9,f6render::origin(),limits).code==J::Code::Pending);task.join();
    CHECK(owner->cancel(key)==J::Code::Cancelled);
    std::cout<<"profile side="<<side<<" resident="<<active.resident().size()<<" cells="<<active.cells()<<" radialRuns="<<changed->source->totalRuns<<"\n";
 }
 std::cout<<"PASS "<<checks<<" active-set checks (portable, no native activation claim)\n";
}

