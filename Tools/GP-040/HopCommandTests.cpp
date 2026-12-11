#include "Traversal/NativeAstHopCommand.h"
#include <initializer_list>

int main() {
    using pwg::traversal::NativeAstHopCommandValid;
    using pwg::traversal::NativeAstGroundCommandValid;
    // Exhaust the small wire domains, including rejected malformed values.
    for(unsigned u=0;u<=2;++u)for(unsigned d=0;d<=2;++d)
    for(unsigned b=0;b<=3;++b)for(unsigned present=0;present<=1;++present)
    for(unsigned air=0;air<=1;++air)for(unsigned drop=0;drop<=1;++drop)
    for(unsigned ground=0;ground<=1;++ground) {
        const bool expected=present&&!air&&!drop&&!ground&&
            ((u==1&&d==0&&b==0)||(u==0&&d==1&&b==0)||(u==0&&d==0&&b==1));
        if(NativeAstHopCommandValid(u,d,b,present!=0,air,drop,ground)!=expected)return 1;
        for(bool confirm:{false,true}){
            const bool groundExpected=ground==1&&present==1&&
                air==0&&drop==0&&u==0&&d==0&&b==0&&!confirm;
            if(NativeAstGroundCommandValid(ground,present!=0,air,drop,u,d,b,confirm)!=groundExpected)return 2;
        }
    }
    using pwg::traversal::NativeAstReachConfirmValid;
    for(unsigned direction:{0u,1u,2u,3u})for(std::uint64_t confirm:{0ULL,1ULL,18446744073709551615ULL})
    for(bool present:{false,true})for(unsigned air:{0u,1u,2u})for(unsigned drop:{0u,1u,2u})
    for(unsigned ground:{0u,1u,2u})for(unsigned up:{0u,1u,2u})
    for(unsigned down:{0u,1u,2u})for(unsigned back:{0u,1u,2u,3u}){
        const bool expected=(direction==1||direction==2)&&confirm!=0&&present&&
            air==0&&drop==0&&ground==0&&up==0&&down==0&&back==0;
        if(NativeAstReachConfirmValid(direction,confirm,present,air,drop,ground,up,down,back)!=expected)return 6;
    }
    using pwg::traversal::NativeAstLowerDropCommandValid;
    for(bool present:{false,true})for(unsigned air:{0u,1u,2u})
    for(unsigned drop:{0u,1u,2u})for(unsigned ground:{0u,1u,2u})
    for(unsigned up:{0u,1u,2u})for(unsigned down:{0u,1u,2u})
    for(unsigned back:{0u,1u,2u,3u})for(unsigned reach:{0u,1u,2u,3u})
    for(std::uint64_t confirm:{0ULL,1ULL,18446744073709551615ULL}){
        const bool expected=present&&drop==1&&air==0&&ground==0&&up==0&&down==0&&back==0&&reach==0&&confirm==0;
        if(NativeAstLowerDropCommandValid(present,air,drop,ground,up,down,back,reach,confirm)!=expected)return 7;
    }
    // Raw malformed GroundCheck cannot be interpreted as a real edge.
    if(NativeAstGroundCommandValid(2,true,0,0,0,0,0,false))return 3;
    using pwg::traversal::NativeAstOutwardRelease;
    using pwg::traversal::NativeAstSuccessorAllowed;
    for(int side:{-1,1})for(bool hasDir:{false,true})for(bool back:{false,true})
    for(double outward:{-1.,-.25,0.,.25,.250001,1.}){
        const bool away=NativeAstOutwardRelease(hasDir,side*outward,side,back);
        if(away!=(hasDir&&!back&&outward>.25))return 4;
        for(bool due:{false,true})for(bool source:{false,true})for(bool drop:{false,true})
            if(NativeAstSuccessorAllowed(due,source,drop,away)!=(due&&source&&!drop&&!(hasDir&&!back&&outward>.25)))return 5;
    }
}
