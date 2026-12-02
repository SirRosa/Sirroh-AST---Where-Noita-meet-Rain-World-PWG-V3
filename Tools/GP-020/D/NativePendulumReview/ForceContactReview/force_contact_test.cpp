#include "ForceContactSummary.h"
#include <iostream>
#include <limits>
using namespace gp020::force_contact;
int passed=0,failed=0;
void check(bool ok,const char* s){std::cout<<(ok?"PASS ":"FAIL ")<<s<<'\n';ok?++passed:++failed;}
Pair pair(Role a,Role b){return {a,b,true,true,true,false,2,2,{1,-2,3}};}
int main(){
    PostSolveSnapshot s;s.originalPinsVerified=true;s.frame=10;s.allocatorEpoch=3;
    s.ordinary.begin(4);s.ccd.begin(1);
    s.ordinary.add(pair(Role::Rod,Role::Foreign));s.ordinary.add(pair(Role::Foreign,Role::Payload));
    s.ordinary.add(pair(Role::Payload,Role::Rod));s.ordinary.add(pair(Role::Foreign,Role::Foreign));
    s.ccd.add(pair(Role::Rod,Role::Payload));
    check(s.completeViews()&&s.observedTargetCandidate(),"actual-view candidate classification fixture");
    check(s.ordinary.rodForeign==1&&s.ordinary.payloadForeign==1&&s.ordinary.rodPayload==1&&s.ordinary.other==1,"unordered body identities classified");
    check(s.ordinary.activeTargetPoints==6&&s.ordinary.maxTargetRawComponent==3&&s.ccd.rodPayload==1,"raw evidence separate ordinary and CCD");
    check(!PostSolveSnapshot::isolationProven,"positive contact cannot grant isolation");
    PostSolveSnapshot e;e.originalPinsVerified=true;e.frame=1;e.allocatorEpoch=0;e.ordinary.begin(0);e.ccd.begin(0);
    check(e.completeViews()&&!e.observedTargetCandidate()&&!PostSolveSnapshot::isolationProven,"empty postsolve views are not absence over full integration");
    e.ccd.begin(1);e.ccd.nullSlot();check(!e.completeViews(),"null slot denies complete view");
    ListSummary l;l.begin(1);auto p=pair(Role::Rod,Role::Foreign);p.shapesPresent=false;l.add(p);check(!l.completeView(),"missing actual shape");
    ListSummary a;a.begin(1);a.add(pair(Role::Rod,Role::Rod));check(!a.completeView(),"alias denied");
    ListSummary b;b.begin(1);b.add(pair(Role::Unknown,Role::Foreign));check(!b.completeView(),"unknown endpoint");
    ListSummary c;c.begin(1);auto q=pair(Role::Rod,Role::Payload);q.accumulatedRaw[0]=std::numeric_limits<double>::quiet_NaN();c.add(q);check(!c.completeView(),"nonfinite raw impulse");
    ListSummary d;d.begin(1);auto z=pair(Role::Foreign,Role::Rod);z.enabled=false;z.activePoints=0;d.add(z);check(d.completeView()&&d.targetEntries()==1&&d.enabledTargetEntries==0,"disabled candidate not confused with absence");
    ListSummary f;f.begin(4097);check(!f.completeView()&&f.overflow,"bounded view overflow");
    ListSummary g;g.begin(1);check(!g.completeView(),"unvisited slot");g.add(pair(Role::Rod,Role::Foreign));g.add(pair(Role::Rod,Role::Foreign));check(!g.completeView(),"extra slot");
    ListSummary h;h.begin(1);auto j=pair(Role::Rod,Role::Payload);j.points=65;h.add(j);check(!h.completeView(),"manifold cap");
    std::cout<<"FORCE_CONTACT_RESULT "<<passed<<"/"<<passed+failed<<" PASS\n";return failed?1:0;
}
