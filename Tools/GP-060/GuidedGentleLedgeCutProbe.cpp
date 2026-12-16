#include "WorldField/Plan/G6GentleLedgeCut.h"
#include <iostream>
namespace G=pwg::gp060;
int main(){
 const auto ridge=[](int x,int y){return y<=((x>=15&&x<=16)?12:10);};
 const auto mirror=[&](int x,int y){return ridge(31-x,y);};
 const auto flat=[](int,int y){return y<=10;};
 const auto hollow=[&](int x,int y){return ridge(x,y)&&!((x>=15&&x<=16)&&y==11);};
 const auto tooHigh=[](int x,int y){return y<=((x>=15&&x<=16)?17:10);};
 const auto small=G::gentleLedgeCuts(32,32,12,10,1,ridge);
 const auto other=G::gentleLedgeCuts(32,32,20,10,-1,mirror);
 if(small.empty()||other.size()!=small.size())return 1;
 for(size_t n=0;n<small.size();++n){
  const auto a=small[n],b=other[n];
  if(a.first!=b.first||a.count!=b.count||a.row!=b.row)return 2;
  if(a.count<1||a.count>3||a.first<3||a.first+a.count>12||a.row!=12)return 3;
 }
 if(!G::gentleLedgeCuts(32,32,12,10,1,flat).empty()||
    !G::gentleLedgeCuts(32,32,12,10,1,hollow).empty()||
    !G::gentleLedgeCuts(32,32,12,10,1,tooHigh).empty()||
    !G::gentleLedgeCuts(32,32,0,10,-1,ridge).empty()||
    !G::gentleLedgeCuts(32,32,12,10,0,ridge).empty())return 4;
 std::cout<<"bounded exposed cut, mirrored cut, flat/hollow/tall/boundary/sidedness regressions PASS\n";
}