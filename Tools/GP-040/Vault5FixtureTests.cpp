#include "WorldField/Vault5FixtureA.h"
#include <iostream>
namespace V=pwg::field::vault5fixture;
static bool check(bool condition,const char* label,int cell,bool ap){
    if(!condition)std::cerr<<"FAIL "<<label<<" cell="<<cell<<" ap="<<ap<<"\n";
    return condition;
}
int main(){
    unsigned passed=0;
    for(int cell:{10,5})for(bool ap:{true,false}){
        const auto l=V::select(ap);
        const int side=1280/cell,half=120/cell,bottom=20/cell,thickness=10/cell;
        bool ok=check(V::contour(l,cell),"contour",cell,ap);
        // Compare every cell of the local contour to the CP666 geometry.
        // This is an authored fixture test, not a second chooser/owner run.
        for(int s=-120;s<V::Layout::pitEnd;s+=cell)for(int z=-150;z<180;z+=cell){
            const int h=s<0?30:s<50?120:-80;
            const bool recess=s>=0&&s<20&&z>=30&&z<50;
            ok &= (V::sample(l,s,z,cell)!=0)==(z<h&&!recess);
        }
        // Keep J2's exact two-owner 15 landmarks valid, including both
        // physical 5cm rows at the original 10cm slab.
        for(unsigned i=1;i<=3;++i){
            const int li=(side-half)*i/4,ri=half+(side-half)*i/4;
            const int a=side-half+half*i/4,c=half*i/4;
            for(int z=bottom;z<bottom+thickness;++z){
                ok &= l.material((li-side)*cell,z*cell,cell)==7;
                ok &= l.material(ri*cell,z*cell,cell)==42;
                ok &= l.material((a-side)*cell,z*cell,cell)==7;
                ok &= l.material(c*cell,z*cell,cell)==42;
            }
            const int airZ=(bottom+thickness+(side-1-bottom-thickness)/2)*cell;
            ok &= l.material((i==3?ri:li-side)*cell,airZ,cell)==0;
        }
        // The standard -42/158 reset stays on the approach floor, and
        // the AP has an actual 52cm reach at rest in the AP layout.
        for(int x=-80;x<190;x+=cell){
            ok &= l.material(x,30-cell,cell)!=0;
            ok &= l.material(x,30,cell)==0;
        }
        ok &= l.rear()==l.front+l.inward*50;
        // Pit includes the authored rear floor sphere trace at +55cm
        // and its 35cm radius, plus room for deliberate release.
        for(int s=50+20;s<50+90;s+=cell)
            ok &= V::sample(l,s,-80,cell)==0&&V::sample(l,s,-80-cell,cell)==7;
        if(!check(ok,"fixture/J2/spawn/rear clearance",cell,ap))return 1;
        std::cout<<"PASS cell="<<cell<<" ap="<<ap<<" front="<<l.front<<" rear="<<l.rear()
            <<" wall=90 width=50 rear_drop=200 pit_width=140\n";
        ++passed;
    }
    std::cout<<"Vault5 fixture "<<passed<<"/4 layout checks (no gameplay claim)\n";
    return passed==4?0:1;
}
