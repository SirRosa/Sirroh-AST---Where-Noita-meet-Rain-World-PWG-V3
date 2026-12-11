// GP050 M3: test the exact portable subscription gate used by the proposed
// owner callsites, with existing real J3 assembly/recovery. No UE/MP claim.
#include "Physics2D/GP020Terrain/J3GP050Subscription32.h"
#include "Physics2D/GP020Terrain/J3TransferWindow32.h"
#include "WorldField/J3InitialPacing32.h"
#include "WorldField/ScaledFixtureA.h"
#include <iostream>
#include <cstdlib>
namespace F=pwg::field;namespace A=F::a2;
namespace T=d32::terrain::j3;namespace S=T::gp050;
using namespace std::chrono;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
struct Part{T::PartHeader h;std::vector<uint8_t> data;};
static std::vector<Part> parts(T::TransferId tag,const std::vector<uint8_t>& data){
 std::vector<Part> out;
 CHECK(T::emitField(tag,data,[&](auto h,auto b){out.push_back({h,{b.begin(),b.end()}});return true;},T::transport::Profile::Scaled));
 return out;
}
static S::TransferEnvelope envelope(const T::PartHeader& h){return {h.id.transaction,h.total,h.count,h.digest};}
static void profile(uint16_t side){
 using D=S::SubscriptionAdmission;using P=T::PartStatus;
 F::Config cfg;cfg.world=17;cfg.generatorVersion=1;cfg.generatorHash=42;cfg.seed=847;
 auto active=A::scaledfixture::SelectFixture(cfg,side);CHECK(active);
 const auto& owners=active->owners();const auto& halo=active->resident();
 S::SubscriptionFence host,client;
 static_assert(sizeof(S::SubscriptionFence)<=1024);
 auto missing=halo;missing.pop_back();
 auto order=owners;std::reverse(order.begin(),order.end());
 auto extra=halo;extra.push_back({999,999});
 CHECK(!host.BeginSubscription(1,1,*active,owners,missing));
 CHECK(!host.BeginSubscription(1,1,*active,order,halo));
 CHECK(!host.BeginSubscription(1,1,*active,owners,extra));
 CHECK(!host.BeginSubscription(2,1,*active,owners,halo));
 CHECK(!host.BeginSubscription(1,2,*active,owners,halo));
 CHECK(host.generation()==0&&!host.live());
 CHECK(host.BeginSubscription(1,1,*active,owners,halo));
 CHECK(client.BeginSubscription(1,1,*active,owners,halo));
 CHECK(host.needsSnapshot()&&client.needsSnapshot());
 CHECK(!host.leave(1,0)&&!host.BeginSubscription(2,1,*active,owners,halo));
 CHECK(client.classify(0,1)==D::Rejected&&client.classify(2,1)==D::Rejected);
 CHECK(client.classifyWire(2)==D::Rejected);
 const auto t=steady_clock::time_point{}+seconds(1000);
 T::TransferId channel{17,1,1,2,7,1,1}; // pawn generation deliberately 7
 const auto transport=T::transport::Profile::Scaled;
 T::FieldAssembler f(channel,transport);
 T::TransferRecovery recovery(transport);
 std::vector<uint8_t> data(T::PartMax*3+13);
 for(size_t n=0;n<data.size();++n)data[n]=uint8_t(n%251);
 auto initial=parts(channel,data);
 auto e=envelope(initial.front().h);
 CHECK(host.observeWire(1,e)&&client.observeWire(1,e)&&recovery.start(1,t));
 CHECK(client.inspectWire(1,e)==D::Current);
 auto changed=e;changed.digest[0]^=1;
 CHECK(client.inspectWire(1,changed)==D::Conflict&&!client.observeWire(1,changed));
 CHECK(client.inspectWire(2,e)==D::Rejected); // only one current transfer
 CHECK(!client.installedWire(1,false)&&client.needsSnapshot());
 for(size_t n=0;n<initial.size();++n)
   CHECK(f.accept(initial[n].h,initial[n].data,t)==(n+1==initial.size()?P::Complete:P::Pending));
 CHECK(f.take()==data);
 CHECK(client.installedWire(1,true)&&host.installedWire(1,true));recovery.installed();
 CHECK(!client.needsSnapshot()&&!client.installedWire(1,true));
 CHECK(client.inspectWire(1,changed)==D::Conflict); // changed completed envelope
 // Fail a successor before the first full logical part is received by
 // the real recovery object; the accepted partial serial is fenced.
 channel.serial=2;channel.transaction=2;auto lost=parts(channel,data);
 e=envelope(lost.front().h);
 CHECK(host.observeWire(2,e)&&client.observeWire(2,e));
 CHECK(f.accept(lost[0].h,lost[0].data,t+seconds(1))==P::Pending);
 CHECK(f.accept(lost[0].h,lost[0].data,t+seconds(9))==P::Duplicate);
 CHECK(!client.resubscribe(2,2,*active,owners,halo));
 CHECK(!client.resubscribe(1,2,*active,owners,missing));
 CHECK(!client.resubscribeWire(1,*active)&&client.generation()==1);
 auto other=A::ActiveSet::create(cfg,{{0,0}},512);CHECK(other);
 CHECK(!client.resubscribe(1,2,*other,other->owners(),other->resident()));
 CHECK(client.generation()==1&&client.highSerial()==2&&f.assembling());
 CHECK(recovery.requestAccepted(2,t+seconds(11)));
 CHECK(host.resubscribeWire(2,*active)&&client.resubscribeWire(2,*active));
 CHECK(host.generation()==2&&client.generation()==2&&host.firstSerial()==3&&client.firstSerial()==3);
 CHECK(!client.resubscribeWire(2,*active)); // no reuse of reserved serial
 CHECK(client.classify(1,2)==D::Stale&&client.classifyWire(2)==D::Stale);
 CHECK(client.classify(3,3)==D::Rejected&&client.classifyWire(4)==D::Rejected);
 CHECK(client.needsSnapshot()&&host.needsSnapshot());f.discard();
 // New subscription, same native channel, forward snapshot Tx4.
 channel.serial=3;channel.transaction=4;data[0]^=11;auto snapshot=parts(channel,data);
 e=envelope(snapshot.front().h);
 CHECK(host.observeWire(3,e)&&client.observeWire(3,e));
 CHECK(recovery.start(3,t+seconds(12)));
 CHECK(f.accept(snapshot[0].h,snapshot[0].data,t+seconds(12))==P::Pending);
 CHECK(client.inspectWire(2,envelope(lost[0].h))==D::Stale);
 CHECK(f.accept(lost[1].h,lost[1].data,t+seconds(12))==P::Stale&&f.assembling());
 auto foreign=snapshot[1];foreign.h.id.pawnGeneration++;
 CHECK(f.accept(foreign.h,foreign.data,t+seconds(12))==P::Rejected&&f.assembling());
 CHECK(client.classify(1,3)==D::Stale); // explicit old generation even with new serial
 CHECK(f.accept(snapshot[3].h,snapshot[3].data,t+seconds(13))==P::Pending);
 CHECK(f.accept(snapshot[3].h,snapshot[3].data,t+seconds(14))==P::Duplicate);
 CHECK(f.accept(snapshot[1].h,snapshot[1].data,t+seconds(15))==P::Pending);
 CHECK(f.accept(snapshot[2].h,snapshot[2].data,t+seconds(16))==P::Complete);
 CHECK(f.take()==data&&f.bufferCapacity()==0);
 CHECK(!client.installedWire(3,false)&&!host.installedWire(3,false));
 CHECK(client.installedWire(3,true)&&host.installedWire(3,true));recovery.installed();
 CHECK(!client.needsSnapshot()&&client.classifyWire(4)==D::Next);
 channel.serial=4;channel.transaction=5;auto next=parts(channel,data);
 e=envelope(next.front().h);
 CHECK(host.observeWire(4,e)&&client.observeWire(4,e)&&recovery.start(4,t+seconds(17)));
 CHECK(client.inspectWire(4,e)==D::Current);
 auto bad=e;bad.total++;CHECK(client.inspectWire(4,bad)==D::Conflict);
 CHECK(!client.leave(1,4)&&!client.leave(2,3));
 CHECK(client.installedWire(4,false)&&host.installedWire(4,false));
 CHECK(client.leave(2,4)&&host.leave(2,4));
 CHECK(client.classifyWire(4)==D::Stale&&!client.live());
 CHECK(!client.BeginSubscription(3,5,*other,other->owners(),other->resident()));
 CHECK(client.BeginSubscription(3,5,*active,owners,halo)&&host.BeginSubscription(3,5,*active,owners,halo));
 CHECK(client.classifyWire(4)==D::Stale&&client.needsSnapshot());
 client.close();CHECK(!client.BeginSubscription(4,5,*active,owners,halo)&&!client.live());
 std::cout<<"M3 subscription side="<<side<<" pawn_generation=7 subscription_generations=1,2,3 state_bytes="<<sizeof(S::SubscriptionFence)<<" PASS\n";
}
static void cap(){
 using P=T::PartStatus;namespace L=T::transport;namespace C=pwg::j3pace;
 const auto transport=L::Profile::Scaled;
 T::TransferId tag{17,1,1,2,7,1,1};
 std::vector<uint8_t> data(L::field(transport),42);
 T::PartHeader h{tag,uint32_t(data.size()),0,uint16_t(L::parts(transport)),T::payloadHash(data),transport};
 T::FieldAssembler f(tag,transport);
 const auto first=std::span<const uint8_t>(data).first(T::PartMax);
 auto bad=h;bad.total++;CHECK(f.accept(bad,first)==P::Rejected&&f.bufferCapacity()==0);
 CHECK(f.accept(h,first)==P::Pending);
 const size_t fieldPeak=f.bufferCapacity();CHECK(fieldPeak==L::field(transport));
 // Simultaneous one bounded logical-fragment allocation, no full second field.
 C::Assembly logical;
 C::Key key{17,1,2,7,int32_t(data.size()),1,1,0,h.count,h.digest,transport};
 const auto total=L::logical(transport);
 std::vector<uint8_t> fragment(size_t(C::Slice),7);
 CHECK(logical.push(key,total+1,0,fragment)==C::Status::Reject&&logical.bufferCapacity()==0);
 CHECK(logical.push(key,total,0,fragment)==C::Status::Pending);
 const size_t logicalPeak=logical.bufferCapacity();
 CHECK(logicalPeak<=size_t(total));
 CHECK(logical.push(key,total,0,fragment)==C::Status::Duplicate);
 for(int offset=C::Slice;offset<total;offset+=C::Slice){
     const auto n=std::min(C::Slice,total-offset);
     CHECK(logical.push(key,total,offset,std::span<const uint8_t>(fragment).first(size_t(n)))==
        (offset+n==total?C::Status::Complete:C::Status::Pending));
 }
 CHECK(logical.take()->size()==size_t(total));
 for(uint16_t i=1;i<h.count;++i){
    h.index=i;
    CHECK(f.accept(h,std::span<const uint8_t>(data).subspan(size_t(i)*T::PartMax,T::PartMax))==
          (i+1==h.count?P::Complete:P::Pending));
 }
 CHECK(f.take()==data&&f.bufferCapacity()==0);
 CHECK(fieldPeak+logicalPeak<=L::field(transport)+size_t(total));
 std::cout<<"M3 actual max assembly="<<fieldPeak<<" logical="<<logicalPeak<<" simultaneous="<<fieldPeak+logicalPeak<<" PASS\n";
}
int main(){profile(128);profile(256);cap();std::cout<<"PASS checks="<<checks<<"\n";}
