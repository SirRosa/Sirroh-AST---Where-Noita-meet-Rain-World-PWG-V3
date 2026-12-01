#include "../J3Followthrough/fixture.h"
#include "J3CutoverReceipt32.h"
#include "J3TransferWindow32.h"
#include "J3RepairPacking32.h"
namespace FA=pwg::field::a2;
using Codec=FA::J3FieldCodec;using Kind=FA::j3wire::Kind;
static Codec::Decoded decode(const wire::Bytes& data,const FA::j3wire::Identity& id,j::Root local,bool full){
    Codec::Decoded result;
    std::thread worker([&]{result=Codec::decode(data,id,local,full);});worker.join();return result;
}
static void run(){
    Fixture server;
    check("actual authority ready on real common clock",server.init()&&server.step(60));
    const auto first=server.packet();const auto firstBytes=wire::encode(*first);
    auto bound=server.runtime->bundle()->bound;
    auto payload=Codec::encode(bound,Kind::Snapshot);
    check("real committed field and existing topology wire encode",firstBytes&&payload&&firstBytes->size()<=c::CutoverReceiptMax);
    const c::TransferId channel{17,1,9,257,1,0,0};
    c::TransferId id=channel;id.serial=1;id.transaction=1;
    c::CutoverReceipt cutover(channel);
    c::FieldAssembler assembler(channel);
    c::TransferRecovery recovery;
    c::PartHeader head{id,uint32_t(payload->size()),0,uint16_t((payload->size()+c::PartMax-1)/c::PartMax),c::payloadHash(*payload)};
    auto tail=head;tail.index=1;
    check("later fragment cannot bootstrap topology",!cutover.part(tail,{},roster));
    check("missing or oversized first receipt rejected before storage",!cutover.part(head,{},roster)&&!cutover.part(head,wire::Bytes(c::CutoverReceiptMax+1),roster));
    auto wrong=head;wrong.id.player=256;
    check("foreign owner channel rejected",!cutover.part(wrong,*firstBytes,roster));
    wrong=head;wrong.id.transaction=2;
    check("wrong transaction rejected",!cutover.part(wrong,*firstBytes,roster));
    auto foreign=server.packet(256);auto foreignBytes=wire::encode(*foreign);
    check("foreign recipient in valid topology rejected",foreignBytes&&!cutover.part(head,*foreignBytes,roster));
    auto changed=roster;++changed[1].generation;
    check("new generation cannot reuse old receipt",!cutover.part(head,*firstBytes,changed));
    check("initial serial stores exactly one bounded receipt",recovery.start(1)&&cutover.part(head,*firstBytes,roster)&&cutover.forTransfer(id).size()==firstBytes->size());
    check("identical duplicate first part idempotent",cutover.part(head,*firstBytes,roster));
    check("duplicate first part still checks live roster",!cutover.part(head,*firstBytes,changed));
    auto forged=*first;forged.seed.bodies.front().pose.p.x+=1;auto altered=wire::encode(forged);
    check("conflicting duplicate receipt rejected",altered&&!cutover.part(head,*altered,roster));
    check("subsequent part cannot carry second receipt",!cutover.part(tail,*firstBytes,roster)&&cutover.part(tail,{},roster));
    check("explicit recovery retires receipt and old serial",recovery.request()&&recovery.classify(1)==c::TransferRecovery::Admit::Stale);
    cutover.discard();assembler.discard();
    check("discarded receipt not available for retry",cutover.forTransfer(id).empty());
    id.serial=2;
    check("fresh serial admitted",recovery.start(2));
    check("real field framing with one exact paired receipt",c::emitField(id,*payload,[&](auto h,auto b){
        if(!cutover.part(h,h.index?std::span<const uint8_t>{}:std::span<const uint8_t>(*firstBytes),roster))return false;
        auto status=assembler.accept(h,b);return status==c::PartStatus::Pending||status==c::PartStatus::Complete;
    })&&assembler.take()==payload);
    FA::j3wire::Identity identity{bound->finalRoot->config(),f::Registry::create({{0,0,0,0,0,0,0,false},{7,1,1,1000,1,0,0,true},{42,2,1,2000,1,0,0,true}}),1,9,{{0,0},1,2}};
    c::ClientReplica replica(257,std::make_unique<R>(std::make_unique<Mock>()),true,true);
    auto v1=decode(*payload,identity,{},true);
    check("independent canonical field decode",v1.value&&v1.value->bound()->id==bound->id&&v1.value->bound()->finalRoot!=bound->finalRoot);
    auto mismatched=*first;mismatched.geometry.digest[0]^=1;
    auto badBytes=wire::encode(mismatched);
    c::ClientReplica rejected(257,std::make_unique<R>(std::make_unique<Mock>()),true,true);
    check("structural topology without exact canonical digest cannot prepare CAS",badBytes&&
        rejected.stage(v1.value,*badBytes,roster)==j::Code::Stale&&!rejected.committedRoot()&&!rejected.presentationReady());
    check("transfer-local receipt stages while no NP receipt exists",replica.stage(v1.value,cutover.forTransfer(id),roster)==j::Code::Pending&&!replica.presentationReady()&&!replica.gameplay(roster));
    check("CAS alone cannot resume simulation",replica.pump(roster)==j::Code::Pending&&replica.committedRoot()->transaction()==1&&!replica.presentationReady()&&!replica.advance({k(2),0,0,false},roster));
    check("displayed field install independent of NP",replica.pump(roster)==j::Code::Ok&&replica.presentationReady()&&!replica.interactive());
    recovery.installed();cutover.discard();
    check("matching transfer bytes alone do not open local history",!replica.alignExact(*firstBytes,roster)&&!replica.confirmExact(*firstBytes,roster)&&!replica.gameplay(roster)&&!replica.ground(k(2),roster).support.id);
    // Actual NP call site supplies a new authenticated frame and checks its
    // real Mover pose/clock before calling alignAuthority. Here test the exact
    // same portable method with another receipt captured by the real solver.
    check("server common clock continues before fresh NP arrives",server.step(12));
    auto fresh=server.packet();auto freshBytes=wire::encode(*fresh);
    check("actual newer NP frame opens one existing prediction domain",freshBytes&&replica.alignAuthority(*freshBytes,roster)&&replica.interactive()&&replica.gameplay(roster)->frame==fresh->seed.frame);
    check("new native prediction step only after NP resume",replica.advance({k(2),0,0,false},roster)&&replica.gameplay(roster)->frame==fresh->seed.frame+1);
    auto local1=replica.committedRoot();
    // Model MP04 refused delta and full successor retry with old NP still
    // held at the earlier transaction. Actual codec + native closure + CAS.
    check("actual committed removal advances field and geometry once",server.remove(1));
    auto successor=server.runtime->bundle()->bound;
    auto edit=server.packet();auto editBytes=wire::encode(*edit);
    auto delta=Codec::encode(successor,Kind::Delta);
    check("real delta transfer is successor",editBytes&&delta&&replica.inspectField(*delta)==j::Code::Ok);
    id.serial=3;id.transaction=2;
    auto send=[&](const wire::Bytes& bytes,const wire::Bytes& receipt){
        return c::emitField(id,bytes,[&](auto h,auto b){if(!cutover.part(h,h.index?std::span<const uint8_t>{}:std::span<const uint8_t>(receipt),roster))return false;auto state=assembler.accept(h,b);return state==c::PartStatus::Pending||state==c::PartStatus::Complete;});
    };
    replica.suspend();
    check("new transaction immediately closes old motion and support",!replica.interactive()&&!replica.advance({k(2),0,0,false},roster)&&!replica.ground(k(2),roster).support.id);
    check("refused delta retires third serial",recovery.start(3)&&send(*delta,*editBytes)&&recovery.request());
    cutover.discard();assembler.discard();auto retired=id;
    id.serial=4;
    check("fresh full successor cannot use retired paired receipt",recovery.classify(3)==c::TransferRecovery::Admit::Stale&&recovery.start(4)&&cutover.forTransfer(retired).empty());
    check("server continues real native time before retry",server.step(3));
    auto retry=server.packet();auto retryBytes=wire::encode(*retry);
    auto full=Codec::encode(successor,Kind::Snapshot);
    check("full successor and exact paired retry topology",retryBytes&&full);
    auto packed=c::packRepairField(*full,true);
    check("repair snapshot reduces actual canonical fixture to less than quarter wire size",packed&&packed->size()<full->size()/4);
    std::cout<<"J3_REPAIR_BYTES raw="<<full->size()<<" wire="<<packed->size()<<std::endl;
    check("initial and normal delta keep identical canonical wire bytes",c::packRepairField(*payload,false)==payload&&c::packRepairField(*delta,false)==delta);
    check("packed repair requires explicitly allowed context",!c::unpackRepairField(*packed,false));
    check("packed repair round trips exact canonical snapshot",c::unpackRepairField(*packed,true)==full);
    auto bad=*packed;bad[7]=255;
    check("declared output over cap rejected",!c::unpackRepairField(bad,true));
    bad=*packed;bad.pop_back();
    check("truncated packed repair rejected",!c::unpackRepairField(bad,true));
    bad=*packed;bad.push_back(0);
    check("trailing data rejected",!c::unpackRepairField(bad,true));
    wire::Bytes arbitrary{ 'P','W','F','3' };
    for(unsigned n=0;n<10000;++n)arbitrary.push_back(uint8_t(n%251));
    check("incompressible payload remains raw without growth",c::packRepairField(arbitrary,true)==arbitrary&&c::unpackRepairField(arbitrary,true)==arbitrary);
    check("packed retry passes exact bounded framing and paired receipt",send(*packed,*retryBytes));
    auto received=assembler.take();
    check("received wire hash and decoded canonical bytes",received&&*received==*packed);
    auto unpacked=c::unpackRepairField(std::move(*received),true);
    check("received repair reproduces canonical bytes",unpacked==full);
    auto v2=decode(*unpacked,identity,local1,true);
    check("decoded full successor uses real client base",v2.value&&v2.value->bound()->id==successor->id&&v2.value->expectedLocal()==local1);
    check("old NP frame cannot stage newer geometry",replica.stage(v2.value,*freshBytes,roster)==j::Code::Stale&&replica.committedRoot()==local1);
    check("paired retry can stage without successor NP",replica.stage(v2.value,cutover.forTransfer(id),roster)==j::Code::Pending&&replica.committedRoot()==local1);
    check("one successor CAS before display; no motion",replica.pump(roster)==j::Code::Pending&&replica.committedRoot()->transaction()==2&&!replica.gameplay(roster));
    check("exact successor render installs while NP is still old",replica.pump(roster)==j::Code::Ok&&replica.presentationReady()&&!replica.interactive());
    auto local2=replica.committedRoot();
    check("old revision cannot reopen successor or clear its presented identity",!replica.alignAuthority(*freshBytes,roster)&&replica.presentationReady()&&!replica.interactive()&&replica.committedRoot()==local2);
    check("same revision but older than paired preparation cannot rewind",!replica.alignAuthority(*editBytes,roster)&&replica.presentationReady()&&!replica.interactive());
    check("local history cannot self-authorize prepared successor",!replica.alignExact(*retryBytes,roster)&&!replica.confirmExact(*retryBytes,roster)&&!replica.restore(retry->seed.frame,retry->geometry,roster));
    check("actual newer successor receipt arrives",server.step(5));
    auto solved=server.packet();auto solvedBytes=wire::encode(*solved);
    check("fresh genuine NP correction resumes successor",solvedBytes&&replica.alignAuthority(*solvedBytes,roster)&&replica.interactive()&&replica.gameplay(roster)->geometryRevision==2&&replica.gameplay(roster)->frame==solved->seed.frame);
    check("actual native motion continues without second field publication",replica.advance({k(2),0,0,false},roster)&&replica.committedRoot()==local2&&replica.gameplay(roster)->frame==solved->seed.frame+1&&replica.inspectField(*full)==j::Code::DuplicateCommitted);
    check("next barrier revokes all prior authorization",!replica.restore(fresh->seed.frame,fresh->geometry,roster));
    replica.suspend();
    check("suspended old domain cannot advance or align local history",!replica.interactive()&&!replica.advance({k(2),0,0,false},roster)&&!replica.alignExact(*solvedBytes,roster));
}
int main(){try{run();std::cout<<"J3_CUTOVER_RESULT "<<total<<"/"<<total<<" PASS"<<std::endl;return 0;}catch(const std::exception& e){std::cerr<<"J3_CUTOVER_ABORT "<<e.what()<<std::endl;return 1;}}
