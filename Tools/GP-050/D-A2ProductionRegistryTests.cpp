// No Developer test macro and simulate UE Shipping: no Developer reserve API.
#define UE_BUILD_DEVELOPMENT 0
#define UE_BUILD_SHIPPING 1
#include "D-A2-Generated/J3NativeRegistry32.h"
#include <iostream>
namespace J=d32::terrain::j3;
struct H{unsigned id=0;bool valid()const noexcept{return id!=0;}bool operator==(const H&)const=default;};
template<class T> concept HasDevHost=requires{&T::reserveDeveloperHost;};
template<class T> concept HasDevReserve=requires{&T::reserveDeveloper;};
static_assert(!HasDevHost<J::NativePeerRegistry<H>>&&!HasDevReserve<J::NativePeerRegistry<H>>);
int main(){
    J::NativePeerRegistry<H> r(1,8);
    auto a=r.reserve({1,{1,2},1,{1}});if(!a)return 1;
    if(r.source(*a,{1})!=J::NativeConnectionSource::VerifiedProvider)return 2;
    if(r.reserve({1,{1,2},2,{2}}))return 3;
    if(!r.close(*a,{1}))return 4;
    if(r.reserve({1,{1,2},2,{2}}))return 5; // rejected proof consumed, no replay
    if(!r.reserve({1,{1,2},3,{2}}))return 6;
    std::cout<<"A2 Shipping-simulated production policy PASS; Developer API absent\n";
}
