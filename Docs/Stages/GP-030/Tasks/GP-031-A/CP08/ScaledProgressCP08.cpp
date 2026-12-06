#include "WorldField/J3InitialPacing32.h"
#include "Physics2D/GP020Terrain/J3TransferWindow32.h"
#include <iostream>
#include <fstream>
#include <sstream>
namespace P=pwg::j3pace;namespace T=pwg::j3transport;namespace C=d32::terrain::j3;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<std::endl;return 1;}}while(false)
using Clock=P::ProgressWindow::Clock;
static auto ms(int64_t n){return Clock::time_point(std::chrono::milliseconds(n));}
static P::Key key(int tx=1,int serial=1,int total=12816,int part=0){
 P::Key k;k.world=17;k.epoch=1;k.recipient=257;k.generation=1;k.total=total;k.serial=serial;k.tx=tx;
 k.index=uint16_t(part);k.count=uint16_t((size_t(total)+T::Part-1)/T::Part);k.digest[0]=1;k.profile=T::Profile::Scaled;return k;
}
static C::PartHeader header(P::Key k){
 return {{uint64_t(k.world),uint64_t(k.epoch),uint64_t(k.epoch),uint64_t(k.recipient),uint64_t(k.generation),uint64_t(k.serial),uint64_t(k.tx)},uint32_t(k.total),k.index,k.count,k.digest,k.profile};
}
int main(){
 P::ProgressWindow progress;P::Assembly assembly;auto k=key();
 CHECK(!progress.allows(1,ms(0)));
 std::ifstream in("MP128-actual-fragments.csv");CHECK(bool(in));std::string line;std::getline(in,line);
 int offset=0,rows=0,last=0;
 while(std::getline(in,line)){
  std::replace(line.begin(),line.end(),',',' ');std::istringstream s(line);
  int t,o,n,bits,queued,buffered,packet;CHECK(bool(s>>t>>o>>n>>bits>>queued>>buffered>>packet));
  CHECK(o==offset&&t>=last&&-queued>=packet+P::MoverReserveBits);
  CHECK(progress.observe(k,13765,o,n,true,false,ms(t)));
  CHECK(progress.allows(1,ms(t)));
  CHECK(assembly.push(k,13765,o,std::vector<uint8_t>(size_t(n),42))==P::Status::Pending);
  offset+=n;last=t;++rows;
 }
 CHECK(rows==318&&last==29407&&offset==12800);
 CHECK(!progress.allows(2,ms(30000))&&progress.allows(1,ms(30000)));
 // Remaining bytes are a clearly synthetic continuation, not a received trace.
 while(offset<13765){
  last+=93;const int n=std::min(40,13765-offset);
  CHECK(progress.observe(k,13765,offset,n,true,false,ms(last)));
  auto st=assembly.push(k,13765,offset,std::vector<uint8_t>(size_t(n),42));offset+=n;
  CHECK(st==(offset==13765?P::Status::Complete:P::Status::Pending));
 }
 CHECK(last>30000&&assembly.take()->size()==13765&&progress.allows(1,ms(last+29999)));
 CHECK(!progress.allows(1,ms(last+30000)));
 CHECK(progress.finish(1)&&!progress.allows(1,ms(last)));
 CHECK(!progress.observe(k,13765,0,40,true,true,ms(last+1)));
 auto successor=key(2,2,12816);
 CHECK(!progress.observe(successor,13765,0,40,true,false,ms(last+1)));
 auto foreign=successor;foreign.generation=2;
 CHECK(!progress.observe(foreign,13765,0,40,true,true,ms(last+1)));
 foreign=successor;foreign.serial=3;
 CHECK(!progress.observe(foreign,13765,0,40,true,true,ms(last+1)));
 CHECK(progress.observe(successor,13765,0,40,true,true,ms(last+1)));
 CHECK(progress.allows(2,ms(last+1))&&!progress.allows(1,ms(last+1)));
 std::cout<<"actual host-send replay rows="<<rows<<" bytes=12800 last_ms=29407; synthetic finish_ms="<<last<<" legacy 30s fails, progress hold permits exact completion\n";
 // Real multi-part field assembly under the same slow fragment schedule.
 C::TransferId ch{17,1,1,257,1,0,0};
 std::vector<uint8_t> bytes(35000);for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(i%251);
 auto a=key(1,1,int(bytes.size()));a.digest=C::payloadHash(bytes);
 C::FieldAssembler field(ch,T::Profile::Scaled);
 C::TransferRecovery recovery;P::ProgressWindow multi;
 int64_t now=0;
 for(uint16_t i=0;i<a.count;++i){
  a.index=i;auto h=header(a);P::Assembly logical;
  const int payload=int(std::min(T::Part,bytes.size()-size_t(i)*T::Part));
  const int total=P::LogicalHeader+payload+(i==0?868:0);
  int pos=0;
  while(pos<total){
   const int n=std::min(40,total-pos);
   CHECK(multi.observe(a,total,pos,n,i==0,false,ms(now)));
   CHECK(logical.push(a,total,pos,std::vector<uint8_t>(size_t(n),17))==(pos+n==total?P::Status::Complete:P::Status::Pending));
   if(field.assembling())CHECK(field.fragmentProgress(h,ms(now)));
   CHECK(!field.expire(ms(now))&&multi.allows(1,ms(now)));
   pos+=n;now+=93;
  }
  CHECK(logical.take()->size()==size_t(total));
  if(i==0)CHECK(recovery.start(1));
  CHECK(field.accept(h,std::span<const uint8_t>(bytes).subspan(size_t(i)*T::Part,size_t(payload)),ms(now))==(i+1==a.count?C::PartStatus::Complete:C::PartStatus::Pending));
 }
 CHECK(now>60000&&field.take()==bytes);
 CHECK(multi.finish(1));recovery.installed();
 std::cout<<"multi-part exact field SHA accepted, simulated_ms="<<now<<" >10s per part and >30s total\n";
 // Strict idle, duplicate, reordered, wrong digest, wrong profile, retry and hard cap.
 P::ProgressWindow neg;auto x=key(1,1,32768);
 CHECK(!neg.observe(key(1,2),13765,0,40,true,false,ms(0)));
 auto legacy=x;legacy.profile=T::Profile::Legacy;CHECK(!neg.observe(legacy,16465,0,40,true,false,ms(0)));
 CHECK(!neg.observe(x,16465,40,40,true,false,ms(0)));
 CHECK(neg.observe(x,16465,0,40,true,false,ms(0)));
 CHECK(!neg.observe(x,16465,0,40,true,false,ms(9999)));
 auto wrong=x;wrong.digest[0]=2;
 CHECK(!neg.observe(wrong,16465,40,40,true,false,ms(9999)));
 CHECK(!neg.observe(x,16465,80,40,true,false,ms(9999)));
 CHECK(neg.allows(1,ms(9999))&&!neg.allows(1,ms(10000))&&neg.expired(ms(10000)));
 CHECK(!neg.observe(x,16465,40,40,true,false,ms(10000)));
 P::ProgressWindow retry;CHECK(retry.observe(x,16465,0,40,true,false,ms(0)));
 for(int t=1;t<=59;++t){
  // slow genuine progress just within idle bound; no new absolute budget.
  CHECK(retry.observe(x,16465,t*40,40,true,false,ms(t*9999)));
 }
 auto x2=x;x2.serial=2;
 CHECK(!retry.observe(x2,16465,0,40,false,false,ms(590000)));
 CHECK(retry.observe(x2,16465,0,40,true,false,ms(590000)));
 CHECK(retry.observe(x2,16465,40,40,true,false,ms(599999)));
 CHECK(!retry.allows(1,ms(600000))&&retry.expired(ms(600000)));
 auto x3=x2;x3.serial=3;
 CHECK(!retry.observe(x3,16465,0,40,true,false,ms(600000)));
 // Exact next serial while recovery waits; stale serial cannot refresh.
 C::TransferRecovery rec;CHECK(rec.start(1)&&rec.request(ms(0)));
 CHECK(!rec.replacementProgress(1,ms(9000))&&!rec.replacementProgress(3,ms(9000)));
 CHECK(rec.replacementProgress(2,ms(9000))&&!rec.expired(ms(15000)));
 CHECK(rec.replacementProgress(2,ms(18000))&&rec.start(2));
 CHECK(!rec.replacementProgress(2,ms(18001)));
 C::FieldAssembler idle(ch,T::Profile::Scaled);
 a.index=0;CHECK(idle.accept(header(a),std::span<const uint8_t>(bytes).first(T::Part),ms(0))==C::PartStatus::Pending);
 a.index=1;auto h=header(a);auto bad=h;bad.digest[0]^=1;
 CHECK(!idle.fragmentProgress(bad,ms(9000)));bad=h;bad.index=2;CHECK(!idle.fragmentProgress(bad,ms(9000)));
 CHECK(idle.expire(ms(10000)));
 // Absolute field cap remains even with valid progress; legacy behavior unchanged.
 C::FieldAssembler capped(ch,T::Profile::Scaled);
 a.index=0;CHECK(capped.accept(header(a),std::span<const uint8_t>(bytes).first(T::Part),ms(0))==C::PartStatus::Pending);
 a.index=1;h=header(a);
 for(int64_t t=9000;t<600000;t+=9000)CHECK(capped.fragmentProgress(h,ms(t)));
 CHECK(!capped.fragmentProgress(h,ms(600000))&&capped.expire(ms(600000)));
 C::FieldAssembler old(ch,T::Profile::Legacy);a.index=0;a.profile=T::Profile::Legacy;
 CHECK(old.accept(header(a),std::span<const uint8_t>(bytes).first(T::Part),ms(0))==C::PartStatus::Pending);
 a.index=1;CHECK(!old.fragmentProgress(header(a),ms(9000))&&old.expire(ms(10000)));
 std::cout<<"PASS "<<checks<<" scaled progress/idle/absolute/retry/field checks\n";
}
