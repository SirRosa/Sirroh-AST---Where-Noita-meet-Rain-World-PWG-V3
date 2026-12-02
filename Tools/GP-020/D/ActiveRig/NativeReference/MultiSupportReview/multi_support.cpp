// Actual B010 hand/foot geometry, synthetic connected support fixture.
// Neither the crossbar nor its hinge layout is the original AST topology.
#include "RigBoundary32.h"
#include "MultiSupport32.h"
#include <iostream>
#include <string_view>
using namespace d32;using namespace d32::p3;
struct Sample{const char* bone;ProjectedGeometry geom;XZ bind;};
struct MeasuredEdge{size_t parent,child;XZ parentAnchor,childAnchor;};
#include "measured_shapes.inc"
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
struct Pad { XZ origin{},localCom{};float angle=0; };
// Cold synthetic stance: level a real polygon edge nearest its authored
// orientation. Shape bytes unchanged; mass COM chosen above sole midpoint
// solely to isolate support-role classification from unknown native masses.
static std::optional<Pad> place(const ProjectedGeometry& geom,float x,float height){
    auto shape=prepareProjected(geom,1.);
    if(!shape||shape->kind!=ProjectedKind::Convex)return {};
    const auto& poly=shape->polygon;
    double best=1e9,theta=0,bottom=0,mid=0;
    for(int i=0;i<poly.count;++i){
        auto a=poly.vertices[i],b=poly.vertices[(i+1)%poly.count];
        const double t=std::remainder(-std::atan2(double(b.y)-a.y,double(b.x)-a.x),6.283185307179586);
        const double c=std::cos(t),s=std::sin(t);
        const double z=s*a.x+c*a.y;
        bool low=true;for(int j=0;j<poly.count;++j)low&=s*poly.vertices[j].x+c*poly.vertices[j].y>=z-1e-7;
        if(low&&std::abs(t)<best){
            best=std::abs(t);theta=t;bottom=z-poly.radius;
            mid=.5*(c*(a.x+b.x)-s*(a.y+b.y));
        }
    }
    if(best==1e9)return {};
    const double c=std::cos(theta),s=std::sin(theta),comZ=bottom+.035;
    return Pad{{float(x-100*mid),float(height-100*bottom+.25)},
               {float(100*(c*mid+s*comZ)),float(100*(-s*mid+c*comZ))},float(theta)};
}
static void run(bool handsDown,bool feetDown){
    World w(9,4,32*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1200,20},0)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.capsule(k(3),{700,80.3f},30,80,80)||!w.setPawn(k(2))||!w.setPawn(k(3))||
       !w.box(k(4),{0,80},{70,8},40,false,.35f)){check("fixture construction",false);return;}
    std::vector<SupportMember> roster{{k(4),SupportRole::Other}};
    std::vector<Key> joints;
    const std::array<const char*,4> names{"foot_l","foot_r","hand_l","hand_r"};
    const std::array<float,4> xs{-40,40,-100,100};
    for(unsigned i=0;i<4;++i){
        auto it=std::find_if(samples.begin(),samples.end(),[&](const auto& s){return std::string_view(s.bone)==names[i];});
        if(it==samples.end()){check("exact authored shape",false);return;}
        const float h=(i<2?feetDown:handsDown)?0:35;
        auto pad=place(it->geom,xs[i],h);
        if(!pad||!RigBoundary::reviewColdProjected(w,k(5+i),it->geom,1.,{5,pad->localCom,.1},
            {pad->origin,{0,0},pad->angle,0},nullptr)){check("measured pad create",false);return;}
        roster.push_back({k(5+i),static_cast<SupportRole>(i+1)});
    }
    for(unsigned i=0;i<4;++i){
        const auto id=w.nativeBody(k(5+i));
        const auto anchor=b2Body_GetWorldCenter(id);
        const auto a=cm(b2Body_GetLocalPoint(w.nativeBody(k(4)),anchor));
        const auto b=cm(b2Body_GetLocalPoint(id,anchor));
        if(!w.hinge(k(9+i),k(4),k(5+i),a,b)||w.jointErrorCm(k(9+i))>.001f){
            check("connected support fixture",false);return;}
        joints.push_back(k(9+i));
    }
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    std::vector<Event> ev;
    MultiSupportPolicy p{.001,.01,20,0,0,5};
    bool coherent=true,observed=false;unsigned samples=0;double maxHand=0,minFootMargin=1e9;
    for(unsigned i=0;i<45;++i){
        const auto n=clock.nextNative();
        if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||
           clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev)){coherent=false;break;}
        session.confirm(w.tick());
        const Stamp s{9,w.tick(),w.rev(),1,1,1};const auto hash=w.stateHash();
        auto a=readMultiSupport(w,s,s,session.confirmedTick(),true,roster,joints,{k(1)},p);
        if(!a||w.stateHash()!=hash||w.tick()!=s.tick||w.rev()!=s.revision){coherent=false;break;}
        if(a->totalImpulseNs>p.minTotalImpulseNs){
            ++samples;maxHand=std::max(maxHand,a->handLoadFraction);
            if(feetDown&&!handsDown&&a->feetOnlyReady&&!a->handAssisted){observed=true;minFootMargin=std::min(minFootMargin,a->footMarginCm);}
            if(handsDown&&!feetDown&&a->handAssisted&&!a->feetOnlyReady&&a->handLoadFraction>.99)observed=true;
            if(handsDown&&feetDown&&a->handAssisted&&!a->feetOnlyReady)observed=true;
        }
    }
    std::cout<<"MULTI_SUPPORT hands="<<handsDown<<" feet="<<feetDown<<" ticks="<<w.tick()
        <<" loaded_samples="<<samples<<" max_hand_fraction="<<maxHand<<" min_foot_margin_cm="<<minFootMargin
        <<" observed="<<observed<<"\n";
    check("actual same-domain connected geometry and read-only witness",coherent&&w.tick()==45&&samples>0);
    check(feetDown&&!handsDown?"actual two loaded feet and unloaded hands permit support review":
          !feetDown?"actual hand-only load never authorizes feet recovery":
          "actual mixed hand-assisted load never masquerades as feet-only",observed);
    const Stamp s{9,w.tick(),w.rev(),1,1,1};const auto hash=w.stateHash();
    auto stale=s;--stale.tick;auto wrong=roster;wrong[4].role=SupportRole::LeftFoot;
    auto incomplete=joints;incomplete.pop_back();
    auto cycle=joints;cycle[3]=cycle[0];
    check("stale, duplicate roles, nonauthority and false/incomplete tree refused",
        !readMultiSupport(w,s,stale,s.tick,true,roster,joints,{k(1)},p)&&
        !readMultiSupport(w,s,s,s.tick,false,roster,joints,{k(1)},p)&&
        !readMultiSupport(w,s,s,s.tick,true,wrong,joints,{k(1)},p)&&
        !readMultiSupport(w,s,s,s.tick,true,roster,incomplete,{k(1)},p)&&
        !readMultiSupport(w,s,s,s.tick,true,roster,cycle,{k(1)},p)&&w.stateHash()==hash);
    check("foreign dynamic support and rig-internal floor refused",
        !readMultiSupport(w,s,s,s.tick,true,roster,joints,{k(2)},p)&&
        !readMultiSupport(w,s,s,s.tick,true,roster,joints,{k(4)},p));
}
int main(){run(false,true);run(true,false);run(true,true);std::cout<<"MULTI_SUPPORT_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
