// Actual B010 hand/foot geometry, synthetic connected support fixture.
// Neither the crossbar nor its hinge layout is the original AST topology.
#include "RigBoundary32.h"
#include "MultiSupport32.h"
#include "TreeActuation32.h"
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
// The root crossbar and foot/elbow attachment are synthetic. The two
// actual authored lowerarm->hand shape/anchor pairs are preserved. No
// inferred effective native mass/limit/profile, no original AST admission.
// Match the pinned solver's float rotation, not an independently rounded
// trigonometric basis, when constructing the exact native joint closure.
static XZ rot(XZ x,double a){return cm(b2RotateVector(b2MakeRot(float(a)),meters(x)));}
static size_t index(const char* bone){
    for(size_t i=0;i<samples.size();++i)if(std::string_view(samples[i].bone)==bone)return i;
    throw std::runtime_error("measured bone absent");
}
static XZ center(const ProjectedGeometry& g){
    XZ p{};for(auto v:g.pointsCm){p.x+=v.x;p.z+=v.z;}
    p.x/=float(g.pointsCm.size());p.z/=float(g.pointsCm.size());return p;
}
static void run(){
    World w(9,4,32*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1200,20},0)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.capsule(k(3),{700,80.3f},30,80,80)||!w.setPawn(k(2))||!w.setPawn(k(3))||
       !w.box(k(4),{0,80},{70,8},40,false,.35f)){check("fixture construction",false);return;}
    std::vector<SupportMember> roster{{k(4),SupportRole::Other}};
    std::vector<Key> joints;
    for(unsigned i=0;i<2;++i){
        auto& geom=samples[index(i?"foot_r":"foot_l")].geom;
        auto pad=place(geom,i?40.f:-40.f,0);
        if(!pad||!RigBoundary::reviewColdProjected(w,k(5+i),geom,1.,{5,pad->localCom,.1},
            {pad->origin,{0,0},pad->angle,0},nullptr)){check("feet geometry",false);return;}
        roster.push_back({k(5+i),static_cast<SupportRole>(i+1)});
    }
    std::array<double,2> rest{};
    std::array<XZ,2> handAnchors{};
    for(unsigned i=0;i<2;++i){
        const auto h=index(i?"hand_r":"hand_l"),a=index(i?"lowerarm_r":"lowerarm_l");
        auto it=std::find_if(allEdges.begin(),allEdges.end(),[&](const auto& e){return e.parent==a&&e.child==h;});
        if(it==allEdges.end()){check("authored hand anchors",false);return;}
        handAnchors[i]=it->parentAnchor;
        const double side=i?1.:-1.;
        // Cold initial elbow is deliberately inclined outward. A further
        // .8 rad outward flex has a finite vertical lever. No mid-run pose
        // or velocity writes, and no contact or position override.
        rest[i]=-1.5707963267948966-std::atan2(double(it->parentAnchor.z),it->parentAnchor.x)+side*.35;
        auto pad=place(samples[h].geom,i?100.f:-100.f,0);
        if(!pad){check("authored hand sole",false);return;}
        const auto handLocal=rot(it->childAnchor,pad->angle),armLocal=rot(it->parentAnchor,rest[i]);
        XZ elbow{pad->origin.x+handLocal.x-armLocal.x,pad->origin.z+handLocal.z-armLocal.z};
        if(!RigBoundary::reviewColdProjected(w,k(7+2*i),samples[a].geom,1.,{2,center(samples[a].geom),.04},
                 {elbow,{0,0},float(rest[i]),0},nullptr)||
           !RigBoundary::reviewColdProjected(w,k(8+2*i),samples[h].geom,1.,{1,pad->localCom,.025},
                 {pad->origin,{0,0},pad->angle,0},nullptr)){
            check("measured forearm and hand creation",false);return;}
        roster.push_back({k(7+2*i),SupportRole::Other});
        roster.push_back({k(8+2*i),static_cast<SupportRole>(i+3)});
    }
    auto attach=[&](Key joint,Key parent,Key child){
        auto c=w.nativeBody(child);
        auto pivot=b2Body_GetPosition(c);
        auto a=cm(b2Body_GetLocalPoint(w.nativeBody(parent),pivot));
        auto b=cm(b2Body_GetLocalPoint(c,pivot));
        if(!w.hinge(joint,parent,child,a,b)||w.jointErrorCm(joint)>.001f)return false;
        joints.push_back(joint);return true;
    };
    if(!attach(k(11),k(4),k(5))||!attach(k(12),k(4),k(6))||
       !attach(k(13),k(4),k(7))||!w.hinge(k(14),k(7),k(8),handAnchors[0],{0,0})||
       !attach(k(15),k(4),k(9))||!w.hinge(k(16),k(9),k(10),handAnchors[1],{0,0})){
        check("seven connected fixture bodies",false);return;}
    joints.push_back(k(14));joints.push_back(k(16));
    const double closureL=w.jointErrorCm(k(14)),closureR=w.jointErrorCm(k(16));
    std::cout<<"HAND_RELEASE_INITIAL_CLOSURE left_cm="<<closureL<<" right_cm="<<closureR<<"\n";
    check("actual authored forearm-hand hinge anchors close at start",closureL<.001&&closureR<.001);
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    MultiSupportPolicy policy{.001,.01,20,0,0,5};
    std::vector<Event> ev;
    auto step=[&](){
        const auto n=clock.nextNative();
        if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||
           clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev))return false;
        session.confirm(w.tick());return true;
    };
    auto observe=[&](){
        const Stamp s{9,w.tick(),w.rev(),1,1,1};
        return readMultiSupport(w,s,s,session.confirmedTick(),true,roster,joints,{k(1)},policy);
    };
    bool coherent=true,started=false,ready=false;unsigned active=0,held=0,peakHold=0,initialTicks=0;
    double initialFraction=0,maxWork=0,maxReaction=0,maxClosure=0,minFraction=1,maxHandRise=0;
    std::array<double,2> startZ{};
    // First settle actual mixed support, then keep the same bodies and
    // same contacts/solver. No spawn, teleport or support removal.
    for(unsigned i=0;i<30;++i){
        if(!step()){coherent=false;break;}++initialTicks;
        auto o=observe();if(!o){coherent=false;break;}
        if(o->handAssisted&&!o->feetOnlyReady&&o->roles[1].impulseNs>=policy.minRoleImpulseNs&&
           o->roles[2].impulseNs>=policy.minRoleImpulseNs){started=true;initialFraction=o->handLoadFraction;}
    }
    // Require hand dependency at the EXACT last completed frame, not
    // merely an earlier mixed contact in the settling interval.
    const auto initial=observe();
    started=coherent&&initial&&initial->handAssisted&&!initial->feetOnlyReady&&
        initial->roles[1].impulseNs>=policy.minRoleImpulseNs&&initial->roles[2].impulseNs>=policy.minRoleImpulseNs;
    initialFraction=initial?initial->handLoadFraction:0;
    for(unsigned i=0;i<2;++i)startZ[i]=w.pose(k(8+2*i)).p.z;
    check("actual mixed load established before active transfer",coherent&&started&&initialFraction>0);
    // Existing budgeted tree impulse math, three bodies (root, forearms).
    // Only the two elbow pairs are driven; the other actual hinge joints
    // remain passive. Relative angle offset is the fixture's initial
    // measured joint frame, not an inferred AST limit. Software envelope
    // +/-1.1; no new native joint settings or gain search.
    if(started&&coherent)for(unsigned frame=0;frame<120;++frame){
        std::vector<TreeDriveBody> bodies;
        for(auto key:{k(4),k(7),k(9)}){
            const auto id=w.nativeBody(key);
            bodies.push_back({key,b2Body_GetRotationalInertia(id),b2Body_GetAngularVelocity(id)});
        }
        std::vector<TreeDriveJoint> edges;
        bool within=true;
        for(unsigned i=0;i<2;++i){
            const auto a=w.pose(k(4)),b=w.pose(k(7+2*i));
            const float rel=float(std::remainder(double(b.angle)-a.angle-rest[i],6.283185307179586));
            within&=std::abs(rel)<=1.1f;
            edges.push_back({k(13+2*i),k(4),k(7+2*i),rel,-1.1f,1.1f,
                             {i?.8f:-.8f,140,12,100,2},1.});
        }
        if(within){
            const auto plan=planTreeDrive(bodies,edges,{95,1.25});
            if(!plan){coherent=false;break;}
            double before=0;
            for(const auto& body:bodies)before+=body.inertia*b2Body_GetAngularVelocity(w.nativeBody(body.key));
            for(const auto& impulse:plan->steps){
                b2Body_ApplyAngularImpulse(w.nativeBody(impulse.parent),-impulse.impulse,true);
                b2Body_ApplyAngularImpulse(w.nativeBody(impulse.child),impulse.impulse,true);
            }
            double after=0;
            for(const auto& body:bodies)after+=body.inertia*b2Body_GetAngularVelocity(w.nativeBody(body.key));
            maxReaction=std::max(maxReaction,std::abs(after-before));maxWork=std::max(maxWork,plan->workUpperJ);++active;
        }
        const auto tick=w.tick();
        if(!step()||w.tick()!=tick+1){coherent=false;break;}
        auto o=observe();if(!o){coherent=false;break;}
        minFraction=std::min(minFraction,o->handLoadFraction);
        for(unsigned i=0;i<2;++i)maxHandRise=std::max(maxHandRise,double(w.pose(k(8+2*i)).p.z)-startZ[i]);
        for(auto joint:joints)maxClosure=std::max(maxClosure,double(w.jointErrorCm(joint)));
        // Demand ten consecutive completed real frames with both loaded
        // feet, no hand/other external load, and point-velocity/COM gate.
        held=o->feetOnlyReady&&!o->handAssisted?held+1:0;peakHold=std::max(held,peakHold);
        if(held==10){ready=true;break;}
    }
    const double finalRise=std::min(double(w.pose(k(8)).p.z)-startZ[0],double(w.pose(k(10)).p.z)-startZ[1]);
    std::cout<<"HAND_RELEASE initial_ticks="<<initialTicks<<" initial_hand_fraction="<<initialFraction
        <<" active_ticks="<<active<<" ticks="<<w.tick()<<" min_hand_fraction="<<minFraction
        <<" held="<<peakHold<<" max_hand_rise_cm="<<maxHandRise<<" min_final_hand_rise_cm="<<finalRise<<" max_joint_error_cm="<<maxClosure
        <<" work_max_J="<<maxWork<<" reaction_max="<<maxReaction<<" ready="<<ready<<"\n";
    check("bounded reciprocal drive on actual bodies within one common clock",
          coherent&&active>0&&maxWork>0&&maxWork<=1.25&&maxReaction<.001&&maxClosure<2.);
    check("physical unloading of hands then sustained loaded feet without relocation",
          coherent&&started&&ready&&peakHold==10&&maxHandRise>1&&finalRise>1&&minFraction==0);
}
int main(){run();std::cout<<"HAND_RELEASE_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;}
