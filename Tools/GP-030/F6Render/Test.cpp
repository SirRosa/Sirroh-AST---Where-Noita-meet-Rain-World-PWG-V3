#include "PWGv3TerrainF6Fixture.h"
#include <iostream>
using namespace f6render;
int main(){
    for(uint16_t n:{uint16_t(128),uint16_t(256)})for(auto shape:{Shape::Thin,Shape::Radial}){
        Spec s{n,n==128?10:5,shape};InitTimes init;auto f=make(s,init);if(!f)return 1;
        auto before=f->read();Facts a,b,c;if(!facts(before,s,false,{},a))return 2;
        std::vector<Edit> e;EditTimes times;if(!cut(*f,s,before,e,times))return 3;
        auto after=f->read();if(!facts(after,s,true,before,b)||a.digest==b.digest)return 4;
        if(f->editOffline(e,after->tick()+1)==A2::Code::Ok||f->read()!=after)return 5;
        if(!facts(before,s,false,{},c)||c.digest!=a.digest)return 6;
        std::cout<<"R01 "<<n<<" "<<(shape==Shape::Thin?"thin":"radial")<<" "<<b.removed<<" "<<b.runs<<" "<<a.digest<<" "<<b.digest<<"\n";
    }
    std::cout<<"F6_RENDER_LIFECYCLE PASS 4/4\n";
}
