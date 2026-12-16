#include "WorldField/Plan/G6GuidedNaturalLanding.h"
#include <cassert>
#include <iostream>
#include <numeric>
using namespace pwg::gp060;
using P=std::array<int,8>;
auto candidate(P p,int side,auto accept){
  const int face=side>0?9:17;
  return chooseNaturalLandingCaps(28,32,face,p[0],side,[&](int x,int y){
      int i=side>0?x-face:face-1-x;
      return i>=0&&i<8&&y<=p[i]&&y>=3;
  },accept);
}
int main(){
  const auto anything=[](const auto&){return true;};
  const auto onlyFlattened=[](const auto& a){return !a.empty();};
  for(int side:{1,-1}){
    auto mild=candidate({10,11,11,12,12,13,13,13},side,anything);
    assert(mild&&mild->empty());
    auto peak=candidate({10,10,12,11,10,10,10,10},side,anything);
    assert(peak&&peak->size()==1&&(*peak)[0].first==2&&(*peak)[0].row==12);
    auto plateau=candidate({10,10,12,12,10,10,10,10},side,onlyFlattened);
    assert(plateau&&plateau->size()==2&&(*plateau)[0].first==2&&(*plateau)[1].first==3);
    assert(!candidate({10,10,13,13,10,10,10,10},side,anything));
    assert(!candidate({10,10,9,10,10,10,10,10},side,onlyFlattened));
    assert(!candidate({10,10,12,11,10,10,10,10},side,[](const auto&){return false;}));
  }
  GuidedWindow128 input;
  using W=GuidedWindow128;
  input.voxels.resize(W::w*W::h);
  const int face=10-W::left*W::side,row=200;
  for(int x=face;x<W::w;++x)
      for(int z=0;z<=row+(x==face+2?2:x==face+3?1:0);++z)input.voxels[z*W::w+x]=1;
  input.fingerprint=14695981039346656037ULL;
  for(auto v:input.voxels)input.fingerprint=(input.fingerprint^v)*1099511628211ULL;
  const auto original=input;
  const pwg::traversal::Vec2 lip{100.,double((W::bottom*W::side+row+1)*10)};
  int tried=0;
  auto declined=chooseGuidedNaturalLanding(input,lip,1,0,[&](const auto&,const auto& cut){++tried;return cut.empty();});
  assert(!declined&&tried>0);
  auto accepted=chooseGuidedNaturalLanding(input,lip,1,0,[&](const auto& a,const auto& cut){
      return cut.size()==1&&a.fingerprint!=input.fingerprint;
  });
  assert(accepted&&input.voxels==original.voxels&&input.fingerprint==original.fingerprint);
  assert(accepted->voxels[(row+2)*W::w+face+2]==0);
  assert(std::inner_product(accepted->voxels.begin(),accepted->voxels.end(),input.voxels.begin(),0,
    std::plus<int>{},[](int a,int b){return a!=b;})==1);
  std::cout<<"gentle landing: 12 strip cases plus full candidate rejection/immutability verified\n";

}
