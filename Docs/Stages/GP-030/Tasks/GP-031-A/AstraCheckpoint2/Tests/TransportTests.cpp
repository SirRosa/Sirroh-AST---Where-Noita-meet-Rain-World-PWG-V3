#include "Physics2D/GP020Terrain/J3TransferWindow32.h"
#include "Physics2D/GP020Terrain/J3RepairPacking32.h"
#include "WorldField/J3InitialPacing32.h"
#include <iostream>
#include <cstdlib>
namespace T=pwg::j3transport;namespace C=d32::terrain::j3;namespace P=pwg::j3pace;
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL "<<__LINE__<<" "<<#x<<"\n";std::exit(1);}}while(false)
int main(){
 auto scaled=T::Profile::Scaled;C::TransferId id{1,1,1,2,3,7,9};
 std::vector<uint8_t> bytes(2*1024*1024+57);for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(i*17);
 std::copy(C::CanonicalMagic.begin(),C::CanonicalMagic.end(),bytes.begin());
 struct Part{C::PartHeader h;std::vector<uint8_t> b;};std::vector<Part> parts;
 CHECK(!C::emitField(id,bytes,[](auto&,auto){return true;}));
 CHECK(C::emitField(id,bytes,[&](auto& h,auto b){parts.push_back({h,{b.begin(),b.end()}});return true;},scaled));
 CHECK(parts.size()==129);C::FieldAssembler legacy(id),assembly(id,scaled);
 auto now=std::chrono::steady_clock::now();CHECK(legacy.accept(parts[0].h,parts[0].b,now)==C::PartStatus::Rejected);
 for(size_t n=0;n<parts.size();++n){
  auto k=parts.size()-1-n;now+=std::chrono::seconds(1);
  CHECK(assembly.accept(parts[k].h,parts[k].b,now)==(n+1==parts.size()?C::PartStatus::Complete:C::PartStatus::Pending));
  if(n==0)CHECK(assembly.accept(parts[k].h,parts[k].b,now)==C::PartStatus::Duplicate);
 }
 auto full=assembly.take();CHECK(full&&*full==bytes);
 CHECK(assembly.accept(parts[0].h,parts[0].b,now)==C::PartStatus::Stale);
 C::FieldAssembler timeout(id,scaled);CHECK(timeout.accept(parts[0].h,parts[0].b,now)==C::PartStatus::Pending);
 CHECK(timeout.accept(parts[0].h,parts[0].b,now+std::chrono::seconds(9))==C::PartStatus::Duplicate);
 CHECK(timeout.expire(now+std::chrono::seconds(10))); // duplicates cannot keep assembly alive
 auto bad=parts[0].h;bad.total=uint32_t(T::field(scaled)+1);CHECK(!C::partValid(bad,parts[0].b.size(),scaled));
 C::TransferWindow window(scaled),oldWindow;CHECK(!oldWindow.begin(1,256));CHECK(window.begin(1,256));
 for(uint16_t i=0;i<256;++i){auto next=window.next();CHECK(next&&*next==i);CHECK(window.ack(1,i)==(i==255?C::AckProgress::Complete:C::AckProgress::Progress));}
 CHECK(window.complete());CHECK(window.ack(2,0)==C::AckProgress::Invalid);
 auto packed=C::packRepairField(bytes,true,scaled);CHECK(packed);CHECK(!C::unpackRepairField(*packed,true));
 auto unpack=C::unpackRepairField(*packed,true,scaled);CHECK(unpack&&*unpack==bytes);
 std::vector<uint8_t> bomb{'J','3','R',1,1,0,64,0,128,0};CHECK(!C::unpackRepairField(bomb,true,scaled));
 P::Key key;key.world=key.epoch=key.recipient=key.generation=1;key.total=int32_t(bytes.size());key.count=129;key.serial=7;key.tx=9;key.digest[0]=1;key.profile=scaled;
 CHECK(key.valid());auto legacyKey=key;legacyKey.profile=T::Profile::Legacy;CHECK(!legacyKey.valid());
 const int logical=T::logical(scaled);std::vector<uint8_t> source(size_t(logical),17);P::Assembly fragments;
 for(int offset=0;offset<logical;){
  auto n=P::chooseSlice(logical,offset,true,-32000,0,65536,1200,28,800,scaled);CHECK(n>0&&n<=512);
  CHECK(fragments.push(key,logical,offset,std::span<const uint8_t>(source).subspan(size_t(offset),size_t(n)))==(offset+n==logical?P::Status::Complete:P::Status::Pending));offset+=n;
 }
 auto reconstructed=fragments.take();CHECK(reconstructed&&*reconstructed==source);
 CHECK(!P::shape(logical,0,512));CHECK(P::shape(logical,0,512,scaled));
 std::cout<<"PASS "<<checks<<" scaled transport checks\n";
}
