#include "WorldField/Visual/D1DecorationSupport.h"
#include <iostream>
using namespace pwg::field;
using namespace pwg::field::visual;
int main(){
 const showcase::Anchor g{showcase::Kind::Grass,{{-1,0},10,4},-1175.,40.,9.,42.,24};
 const showcase::Anchor r{showcase::Kind::Root,{{-1,-1},20,5},-1075.,-1230.,12.,62.,41};
 const showcase::Anchor f{showcase::Kind::Fungi,{{0,-1},12,60},125.,-670.,45.,42.,32};
 auto altered=r;++altered.salt;
 auto moved=f;moved.x+=5.;
 const auto initial=d1::DecorationBatches::partition({g,r,f});
 const auto reordered=d1::DecorationBatches::partition({f,g,r});
 const auto noGrass=d1::DecorationBatches::partition({r,f});
 const auto changedRoot=d1::DecorationBatches::partition({g,altered,f});
 const auto movedFungi=d1::DecorationBatches::partition({g,r,moved});
 const auto blank=d1::DecorationBatches::partition({});
 if(!initial||!reordered||!noGrass||!changedRoot||!movedFungi||!blank)return 2;
 const auto a=initial->dirtyAgainst(nullptr),b=reordered->dirtyAgainst(&*initial),
 c=noGrass->dirtyAgainst(&*initial),d=changedRoot->dirtyAgainst(&*initial),
 e=movedFungi->dirtyAgainst(&*initial),z=blank->dirtyAgainst(&*initial);
 std::cout<<"initial="<<int(a)<<" reordered_groups="<<int(b)<<" nine_grass_group="<<int(c)
 <<" root_same_count_changed="<<int(d)<<" fungi_same_count_shift="<<int(e)<<" empty="<<int(z)<<"\n";
 return a==31&&b==0&&c==1&&d==2&&e==8&&z==11?0:1;
}