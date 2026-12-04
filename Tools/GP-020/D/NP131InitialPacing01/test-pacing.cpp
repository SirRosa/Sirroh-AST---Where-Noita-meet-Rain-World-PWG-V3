#include "WorldField/J3InitialPacing32.h"
#include "J3TransferWindow32.h"
#include <cassert>
#include <cstdio>
using namespace pwg::j3pace;
using d32::terrain::j3::TransferWindow;
using d32::terrain::j3::AckProgress;
int n=0;
void check(bool v,const char* s){if(!v){std::printf("FAIL %s\n",s);std::exit(1);}++n;std::printf("PASS %s\n",s);}
int main(){
 check(scope(true,false,false,1,1),"initial attached TX1");
 check(!scope(false,false,false,1,1)&&!scope(true,true,false,1,1)&&!scope(true,false,true,1,1)&&!scope(true,false,false,2,1)&&!scope(true,false,false,1,2),"legacy prepared reset repair excluded");
 // Fixed representative prior credit, not a native measured packet cap.
 const int64_t p=1024,over=28,charge=(p+over)*8,need=charge+MoverReserveBits;
 check(budget(true,-need,0,4792,7600,p,over),"exact credit boundary");
 check(!budget(true,-need+1,0,4792,7600,p,over),"one bit shortage");
 check(!budget(false,-20000,0,4792,7600,p,over)&&!budget(true,0,0,4792,7600,p,over)&&!budget(true,65288,0,4792,7600,p,over),"not ready and debt refused");
 check(!budget(true,-20000,129,4792,7600,p,over),"buffer busy");
 check(budget(true,-need-128,128,4792,7600,p,over)&&!budget(true,-need-127,128,4792,7600,p,over),"buffer included");
 check(!budget(true,-20000,0,7100,7600,p,over),"RPC margin and bunch limit");
 check(!budget(true,-20000,0,0,7600,p,over)&&!budget(true,-20000,0,9000,7600,p,over)&&!budget(true,-20000,0,4792,7600,0,over)&&!budget(true,-20000,0,4792,7600,p,-1),"invalid measurements");
 check(!shape(MaxLogical+1,0,Slice)&&!shape(0,0,0)&&!shape(1024,-1,Slice)&&!shape(1024,1,Slice)&&!shape(1024,0,511)&&!shape(1024,1024,0),"invalid fragment shapes");
 Key k;k.world=1;k.epoch=1;k.recipient=257;k.generation=2;k.total=9539;k.serial=1;k.tx=1;k.index=0;k.count=1;k.digest[0]=1;
 const int total=LogicalHeader+9539+1286;
 std::vector<uint8_t> data(total);for(int i=0;i<total;++i)data[i]=uint8_t(i*17+3);
 Assembly a;check(!a.take()&&!a.active(),"empty assembly");
 check(a.push(k,total,Slice,{data.data()+Slice,Slice})==Status::Reject&&!a.active(),"missing first refused");
 check(a.push(k,total,0,{data.data(),Slice})==Status::Pending&&a.active()&&!a.take(),"first partial no publish");
 Key wrong=k;wrong.recipient++;
 check(a.push(wrong,total,Slice,{data.data()+Slice,Slice})==Status::Reject,"wrong owner refused");
 wrong=k;wrong.epoch++;check(a.push(wrong,total,Slice,{data.data()+Slice,Slice})==Status::Reject,"wrong epoch refused");
 wrong=k;wrong.digest[0]++;check(a.push(wrong,total,Slice,{data.data()+Slice,Slice})==Status::Reject,"digest mismatch refused");
 check(a.push(k,total,0,{data.data(),Slice})==Status::Reject&&a.push(k,total,2*Slice,{data.data()+2*Slice,Slice})==Status::Reject,"duplicate and skipped offset refused");
 check(a.push(k,total+1,Slice,{data.data()+Slice,Slice})==Status::Reject,"mixed total refused");
 for(int off=Slice;off<total;off+=Slice){
  int len=std::min(Slice,total-off);
  auto s=a.push(k,total,off,{data.data()+off,size_t(len)});
  check(s==(off+len==total?Status::Complete:Status::Pending),"ordered fragment");
 }
 auto whole=a.take();check(whole&&*whole==data&&!a.active()&&!a.take(),"exact full payload and cutover reconstruction");
 TransferWindow w;check(w.begin(1,1)&&w.peek()==0&&w.outstanding()==0,"peek does not consume window");
 check(w.ack(1,0)==AckProgress::Invalid&&w.peek()==0,"premature logical ACK refused");
 for(int i=0;i<30;++i){if(!budget(false,-need,0,4792,7600,p,over))check(w.peek()==0&&w.outstanding()==0,"defer no credit");}
 check(w.next()==0&&w.outstanding()==1&&!w.peek()&&!w.complete(),"consume only after whole final admitted");
 check(w.ack(1,0)==AckProgress::Complete&&w.complete(),"original logical ACK complete");
 std::printf("ALL %d PASS\n",n);
}
