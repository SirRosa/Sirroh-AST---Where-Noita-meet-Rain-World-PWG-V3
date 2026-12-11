// Apply M3-TransportIntegration.patch to the pinned source before compiling.
#include "Physics2D/GP020Terrain/J3TransferWindow32.h"
#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
#include "WorldField/J3InitialPacing32.h"
#include <iostream>
#include <cstdlib>
namespace T=d32::terrain::j3;namespace P=pwg::j3pace;
using namespace std::chrono;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
struct Part {T::PartHeader h;std::vector<uint8_t> data;};
static std::vector<Part> parts(T::TransferId id,const std::vector<uint8_t>& bytes,T::transport::Profile p){
 std::vector<Part> out;
 CHECK(T::emitField(id,bytes,[&](auto h,auto b){out.push_back({h,{b.begin(),b.end()}});return true;},p));
 return out;
}
static void profile(T::transport::Profile p){
 using S=T::PartStatus;using R=T::TransferRecovery;using A=R::Admit;
 const auto t=steady_clock::time_point{}+seconds(1000);
 T::TransferId chan{1,2,3,4,5,1,1};
 std::vector<uint8_t> data(T::PartMax*3+13);
 for(size_t n=0;n<data.size();++n)data[n]=uint8_t(n%251);
 auto a=parts(chan,data,p);
 T::FieldAssembler f(chan,p);
 CHECK(f.accept(a[0].h,a[0].data,t)==S::Pending);
 const size_t peak=f.bufferCapacity();CHECK(peak<=T::transport::field(p));
 CHECK(f.accept(a[0].h,a[0].data,t+seconds(1))==S::Duplicate);
 CHECK(f.accept(a[3].h,a[3].data,t+seconds(2))==S::Pending);
 CHECK(f.accept(a[1].h,a[1].data,t+seconds(3))==S::Pending);
 CHECK(f.accept(a[2].h,a[2].data,t+seconds(4))==S::Complete);
 CHECK(f.take()==data&&f.bufferCapacity()==0);
 // A dropped middle part leaves one bounded stage; duplicate cannot renew idle.
 chan.serial=2;chan.transaction=2;auto b=parts(chan,data,p);
 CHECK(f.accept(b[0].h,b[0].data,t+seconds(20))==S::Pending);
 CHECK(f.accept(b[0].h,b[0].data,t+seconds(29))==S::Duplicate);
 auto future=b[0];future.h.id.serial=4;future.h.id.transaction=4;
 CHECK(f.accept(future.h,future.data,t+seconds(31))==S::Busy&&f.assembling());
 CHECK(f.accept(a[0].h,a[0].data,t+seconds(31))==S::Stale&&f.assembling());
 auto other=b[0];other.h.id.pawnGeneration++;
 CHECK(f.accept(other.h,other.data,t+seconds(31))==S::Rejected&&f.assembling());
 CHECK(f.expire(t+seconds(31))&&!f.assembling()&&f.bufferCapacity()==0);
 chan.serial=3;auto c=parts(chan,data,p);
 CHECK(f.accept(c[0].h,c[0].data,t+seconds(32))==S::Pending);
 CHECK(f.accept(b[1].h,b[1].data,t+seconds(32))==S::Stale&&f.assembling());
 auto corrupt=c[0];corrupt.data[0]^=1;
 CHECK(f.accept(corrupt.h,corrupt.data,t+seconds(33))==S::Conflict&&!f.assembling());
 chan.serial=4;auto d=parts(chan,data,p);
 CHECK(f.accept(d[0].h,d[0].data,t+seconds(34))==S::Pending);
 auto bomb=d[0];bomb.h.total=uint32_t(T::transport::field(p)+1);
 CHECK(f.accept(bomb.h,bomb.data,t+seconds(34))==S::Rejected&&f.bufferCapacity()<=T::transport::field(p));
 CHECK(f.accept(d[2].h,d[2].data,t+seconds(35))==S::Pending);
 CHECK(f.accept(d[1].h,d[1].data,t+seconds(36))==S::Pending);
 CHECK(f.accept(d[3].h,d[3].data,t+seconds(37))==S::Complete&&f.take()==data);
 R r(p);
 CHECK(r.start(1,t)&&r.classify(3)==A::Rejected);
 r.installed();CHECK(r.classify(1)==A::Stale&&r.classify(2)==A::New);
 CHECK(r.requestAccepted(2,t+seconds(20))&&r.waiting());
 CHECK(r.classify(2)==A::Stale&&r.classify(3)==A::New);
 CHECK(!r.replacementProgress(2,t+seconds(21)));
 CHECK(r.replacementProgress(3,t+seconds(21)));
 CHECK(r.start(3,t+seconds(22)));
 CHECK(r.requestAccepted(3,t+seconds(23)));
 CHECK(r.start(4,t+seconds(24)));
 CHECK(!r.requestAccepted(4,t+seconds(25)));
 r.installed();CHECK(r.requestAccepted(5,t+seconds(26)));
 CHECK(r.expired(t+seconds(36))&&!r.start(6,t+seconds(36)));
 // Whole packet bounds and compression bomb guard.
 std::vector<uint8_t> raw(65536,7);std::copy(T::CanonicalMagic.begin(),T::CanonicalMagic.end(),raw.begin());
 auto packed=T::packRepairField(raw,true,p);
 CHECK(packed&&packed->size()<65536);
 auto decoded=T::unpackRepairField(*packed,true,p);
 CHECK(decoded&&decoded->size()==65536);
 auto bad=*packed;
 // Locate declared raw length immediately after magic.
 CHECK(bad.size()>=8);for(size_t n=4;n<8;++n)bad[n]=255;
 CHECK(!T::unpackRepairField(std::move(bad),true,p));
 T::TransferWindow w(p);CHECK(w.begin(1,8));
 for(uint16_t n=0;n<4;++n)CHECK(w.next()==n);
 CHECK(!w.next()&&w.outstanding()==4);
 CHECK(w.ack(1,0)==T::AckProgress::Progress&&w.next()==4);
 CHECK(w.ack(1,0)==T::AckProgress::Ignored&&w.outstanding()==4);
 CHECK(w.ack(1,2)==T::AckProgress::Invalid);
 std::cout<<"M3 transport profile="<<int(p)<<" peak_payload_capacity="<<peak<<" window=4 PASS\n";
}
static void scaled(){
 const auto t=steady_clock::time_point{}+seconds(1000);
 P::Key k{1,2,3,4,128,1,1,0,1,{},T::transport::Profile::Scaled};k.digest[0]=1;
 P::ProgressWindow w;
 CHECK(w.observe(k,209,0,209,true,false,t)&&w.finish(1));
 k.tx=4;k.serial=2;
 CHECK(!w.observe(k,209,0,209,true,true,t+seconds(1)));
 CHECK(w.observe(k,209,0,209,true,true,t+seconds(1),true)&&w.finish(4));
 k.tx=5;k.serial=3;k.total=1024;
 CHECK(w.observe(k,1024,0,512,true,true,t+seconds(2)));
 CHECK(!w.observe(k,1024,0,512,false,false,t+seconds(11)));
 CHECK(w.expired(t+seconds(13))&&!w.hardExpired(t+seconds(13)));
 auto retry=k;retry.serial=4;
 CHECK(!w.observe(retry,1024,0,512,true,false,t+seconds(13)));
 CHECK(w.observe(retry,1024,0,512,true,false,t+seconds(13),false,true));
 CHECK(w.observe(retry,1024,512,512,false,false,t+seconds(14))&&w.finish(5));
 auto next=retry;next.serial=5;next.tx=6;
 CHECK(w.observe(next,1024,0,512,true,true,t+seconds(15)));
 CHECK(w.hardExpired(t+seconds(615)));
 auto late=next;late.serial=6;
 CHECK(!w.observe(late,1024,0,512,true,false,t+seconds(615),false,true));
 P::Assembly assembler;std::vector<uint8_t> half(512,42);
 CHECK(assembler.push(k,1024,0,half)==P::Status::Pending);
 CHECK(assembler.push(k,1024,0,half)==P::Status::Duplicate);
 auto wrong=half;wrong[0]^=1;
 CHECK(assembler.push(k,1024,0,wrong)==P::Status::Reject);
 CHECK(assembler.push(k,1024,512,half)==P::Status::Complete);
 CHECK(assembler.take()->size()==1024);
 std::cout<<"M3 scaled gap/retry/duplicate fragments PASS\n";
}
int main(){profile(T::transport::Profile::Legacy);profile(T::transport::Profile::Scaled);scaled();std::cout<<"PASS checks="<<checks<<"\n";}
