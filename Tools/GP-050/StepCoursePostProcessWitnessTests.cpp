#include "Locomotion/PWGStepPostProcessWitness.h"
#include <iostream>
using namespace PWGStepPose;
FPostProcessSample Make(bool off=false){
 FPostProcessSample s{};s.Frame=100;s.BoneFrame=100;s.BoneRevision=10;s.Anim=1;s.Post=2;
 s.AnimUpdate=10;s.PostUpdate=20;s.Role=off?1:3;s.Trial=off;s.Disabled=off;s.Eligible=!off;s.OwnsDisable=off;return s;
}
FPostProcessSample Next(FPostProcessSample s){
 ++s.Frame;++s.BoneFrame;++s.BoneRevision;++s.AnimUpdate;if(!s.Disabled)++s.PostUpdate;return s;
}
int main(){
 int n=0;auto check=[&](bool ok){++n;if(!ok)throw n;};
 try{
  FPostProcessReadback w;auto a=Make();check(!w.Observe(a));check(w.Observe(Next(a)));
  w.Reset();a=Make(true);check(!w.Observe(a));check(w.Observe(Next(a)));
  auto bad=Next(a);bad.PostUpdate++;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.BoneFrame=a.BoneFrame;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.BoneRevision=a.BoneRevision;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.AnimUpdate=a.AnimUpdate;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.Eligible=true;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.OwnsDisable=false;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.Role=3;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.Post=3;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.Frame+=3;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.PostUpdate=-1;w.Reset();w.Observe(a);check(!w.Observe(bad));
  bad=Next(a);bad.BoneFrame=uint32_t(bad.Frame+1);w.Reset();w.Observe(a);check(!w.Observe(bad));
  a=Make();bad=Next(a);bad.PostUpdate=a.PostUpdate;w.Reset();w.Observe(a);check(!w.Observe(bad));
  a=Make();a.Role=2;w.Reset();w.Observe(a);check(w.Observe(Next(a)));
  a=Make(true);a.Post=0;w.Reset();w.Observe(a);check(!w.Observe(Next(a)));
  std::cout<<"POST_PROCESS_WITNESS_PASS "<<n<<"/18\n";return n==18?0:1;
 }catch(int fail){std::cerr<<"POST_PROCESS_WITNESS_FAIL "<<fail<<"\n";return 1;}
}
