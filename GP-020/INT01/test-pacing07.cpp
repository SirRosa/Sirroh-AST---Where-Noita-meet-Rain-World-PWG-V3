#include "WorldField/J3InitialPacing32.h"
#include <cstdio>
#include <cstdlib>
using namespace pwg::j3pace;
void check(bool v,const char* s){if(!v){std::printf("FAIL %s\n",s);std::exit(1);}}
int main(){
 check(scope(true,false,false,1,1)&&!scope(true,true,false,1,1)&&!scope(true,false,true,1,1)&&!scope(false,false,false,1,1)&&!scope(true,false,false,2,1),"scope");
 check(!shape(MaxLogical+1,0,32)&&!shape(10906,1,32)&&!shape(10906,0,31)&&!shape(10906,0,513)&&!shape(10906,0,33),"bounds");
 int cases=0;
 for(int64_t headerBits:{376,408,440,696}){
 for(int total:{10906,81,1024,MaxLogical})for(int off:{0,8,64,512,1024,10904})if(off<total)
 for(int buf:{0,8,128,129})for(int q=-14000;q<=0;q+=29){
   int n=chooseSlice(total,off,true,q,buf,7600,1024,28,headerBits);
   int expected=0;
   for(int a=std::min(Slice,total-off);a>0;--a)if(shape(total,off,a)&&budget(true,q,buf,headerBits+int64_t(a)*8,7600,1024,28)){expected=a;break;}
   if(n!=expected){std::printf("FAIL maximum total=%d off=%d q=%d buf=%d n=%d expected=%d\n",total,off,q,buf,n,expected);return 1;}
   check(!chooseSlice(total,off,false,q,buf,7600,1024,28,headerBits),"not ready");
   ++cases;
 }
 }
 const int64_t headerBits=400;
 Key k;k.world=17;k.epoch=1;k.recipient=257;k.generation=2;k.total=9539;k.serial=1;k.tx=1;k.index=0;k.count=1;k.digest[0]=1;
 std::vector<uint8_t> data(10906);for(int i=0;i<int(data.size());++i)data[i]=uint8_t(i*17+3);
 Assembly a;check(!a.take()&&!a.active(),"empty assembly");
 int off=0,steps=0;
 while(off<int(data.size())){
   int q=-4600-((steps*127)%5400);
   int n=chooseSlice(int(data.size()),off,true,q,0,7600,1024,28,headerBits);
   ++steps;check(steps<2000,"progress");if(!n)continue;
   if(off){auto wrong=k;wrong.recipient++;check(a.push(wrong,int(data.size()),off,{data.data()+off,size_t(n)})==Status::Reject,"wrong owner");}
   auto s=a.push(k,int(data.size()),off,{data.data()+off,size_t(n)});
   check(s==(off+n==int(data.size())?Status::Complete:Status::Pending),"valid variable fragment");
   if(off+n<int(data.size())){check(!a.take(),"no early publish");check(a.push(k,int(data.size()),off,{data.data()+off,size_t(n)})==Status::Reject,"duplicate");}
   off+=n;
 }
 auto all=a.take();check(all&&*all==data&&!a.active(),"exact assembled bytes");
 std::printf("PASS %d exhaustive credit/buffer/shape cases + variable reassembly %d steps\n",cases,steps);
}
