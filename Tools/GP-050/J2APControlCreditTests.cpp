#include "Physics2D/GP020Terrain/J2APControlCredit32.h"
#include <iostream>
using d32::terrain::j3::gp050join::apControlCredit;
int main(){
 int n=0,f=0;
 auto check=[&](const char* name,bool ok){++n;if(!ok){++f;std::cout<<"FAIL "<<name<<'\n';}};
 auto budget=[](int64_t q,int64_t b,int64_t m){return apControlCredit(true,q,b,m,7604,1024,28);};
 check("actual CP56 sample1",budget(-15083,2111,2008));
 check("actual CP56 sample2",budget(-15056,2352,2008));
 check("old initial budget rejects sample1",!pwg::j3pace::budget(true,-15083,2111,2008,7604,1024,28));
 check("old initial budget rejects sample2",!pwg::j3pace::budget(true,-15056,2352,2008,7604,1024,28));
 const int64_t exact=((2352+2008+512+7)/8+28)*8+3072;
 check("exact minimum credit",budget(-exact,2352,2008));
 check("one bit short",!budget(-exact+1,2352,2008));
 check("zero debt",!budget(0,0,2008));
 check("positive debt",!budget(1,0,2008));
 check("buffer negative",!budget(-16000,-1,2008));
 check("buffer bound",budget(-16000,4096,2008));
 check("buffer over bound",!budget(-16000,4097,2008));
 check("zero envelope",!budget(-16000,0,0));
 check("envelope bound",budget(-16000,100,4096));
 check("envelope over bound",!budget(-16000,100,4097));
 check("combined bunch bound",!budget(-16000,4096,4096));
 check("not ready",!apControlCredit(false,-15083,2111,2008,7604,1024,28));
 check("actual packet too small",!apControlCredit(true,-15083,2111,2008,7604,512,28));
 check("actual bunch too small",!apControlCredit(true,-15083,2111,2008,4096,1024,28));
 check("negative overhead",!apControlCredit(true,-15083,2111,2008,7604,1024,-1));
 check("overhead charged",!apControlCredit(true,-exact,2352,2008,7604,1024,29));
 check("queued underflow",!budget(INT64_MIN,0,2008));
 std::cout<<"CP57_AP_CONTROL_CREDIT "<<(n-f)<<"/"<<n<<(f?" FAIL":" PASS")<<'\n';return f?1:0;
}
