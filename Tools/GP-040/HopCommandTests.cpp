#include "Traversal/NativeAstHopCommand.h"

int main() {
    using pwg::traversal::NativeAstHopCommandValid;
    // Exhaust the small wire domains, including rejected malformed values.
    for(unsigned u=0;u<=2;++u)for(unsigned d=0;d<=2;++d)
    for(unsigned b=0;b<=3;++b)for(unsigned present=0;present<=1;++present)
    for(unsigned air=0;air<=1;++air)for(unsigned drop=0;drop<=1;++drop)
    for(unsigned ground=0;ground<=1;++ground) {
        const bool expected=present&&!air&&!drop&&!ground&&
            ((u==1&&d==0&&b==0)||(u==0&&d==1&&b==0)||(u==0&&d==0&&b==1));
        if(NativeAstHopCommandValid(u,d,b,present!=0,air,drop,ground)!=expected)return 1;
    }
}
