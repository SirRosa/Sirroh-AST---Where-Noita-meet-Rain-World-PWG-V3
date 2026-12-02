// Actual B010 hand/foot geometry, synthetic connected support fixture.
// Neither the crossbar nor its hinge layout is the original AST topology.
#include "RigBoundary32.h"
#include "MultiSupport32.h"
#include "LoadDrive32.h"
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
// Actual authored thigh->calf->foot geometry/anchors, two independently
// spaced fixture legs. Synthetic crossbar/hip spacing, hand attachments,
// inertia and mass distribution; no effective AST native calibration.
struct Leg {
    Key thigh{},calf{},foot{},hipJoint{},kneeJoint{},ankleJoint{};
    XZ hip{},knee{},ankle{},kneeLocal{},ankleLocal{};
    float thighAngle=0,calfAngle=0,footAngle=0;
    Pad sole;
};
static XZ plus(XZ a,XZ b){return {a.x+b.x,a.z+b.z};}
static XZ minus(XZ a,XZ b){return {a.x-b.x,a.z-b.z};}
static XZ measuredAnchor(size_t parent,size_t child){
    auto it=std::find_if(allEdges.begin(),allEdges.end(),[&](const auto& e){return e.parent==parent&&e.child==child;});
    if(it==allEdges.end()||it->childAnchor.x!=0||it->childAnchor.z!=0)throw std::runtime_error("exact measured edge absent");
    return it->parentAnchor;
}
struct Result {bool coherent=false,ready=false;double rise=0,finalRise=0,comRise=0,work=0,closure=0,reaction=0;unsigned steps=0,held=0,active=0;};
static void loadControls(){
    // 10kg at x=0, 2kg on each side at +/-50cm; 10m/s² chosen
    // solely for a hand-checkable algebraic oracle.
    const std::vector<StaticLoadBody> bodies{{k(1),10,0},{k(2),2,-50},{k(3),2,50}};
    const std::vector<StaticLoadEdge> edges{{k(4),k(1),k(2),-10},{k(5),k(1),k(3),10}};
    auto load=estimateVerticalStatics(bodies,edges,{k(2),-50},{k(3),50},10);
    check("vertical reaction balance and signed cut moments",load&&load->weightN==140&&
        load->leftN==70&&load->rightN==70&&std::abs(load->demands[0].torqueNm-20)<1e-10&&
        std::abs(load->demands[1].torqueNm+20)<1e-10&&load->totalAbsTorqueNm==40);
    auto outside=bodies;outside[0].xCm=100;
    check("outside observed contact centers cannot claim a vertical solution",
        !estimateVerticalStatics(outside,edges,{k(2),-50},{k(3),50},10));
    auto cycle=edges;cycle[1].child=k(2);
    check("non-tree and incorrect foot identity refused",
        !estimateVerticalStatics(bodies,cycle,{k(2),-50},{k(3),50},10)&&
        !estimateVerticalStatics(bodies,edges,{k(7),-50},{k(3),50},10));
    std::vector<TreeDriveBody> driveBodies{{k(1),1,0},{k(2),1,0},{k(3),1,0}};
    std::vector<TreeDriveJoint> driveEdges{{k(4),k(1),k(2),0,-1.1f,1.1f,{0,140,12,100,2},1},
        {k(5),k(1),k(3),0,-1.1f,1.1f,{0,140,12,100,2},1}};
    auto adj=load?loadAdjustedTargets(*load,driveBodies,driveEdges,true):std::nullopt;
    auto plan=adj?planPartialTreeDrive(driveBodies,adj->adjusted,{95,1.25}):std::nullopt;
    check("feed-forward sign and unchanged aggregate actuator envelope",
        adj&&adj->adjustedTargets==2&&adj->adjusted[0].target.angle>0&&adj->adjusted[1].target.angle<0&&
        plan&&plan->steps.size()==2&&plan->steps[0].impulse>0&&plan->steps[1].impulse<0&&plan->workUpperJ<=1.25);
    if(load){load->demands[0].torqueNm=1000;}
    auto clipped=load?loadAdjustedTargets(*load,driveBodies,driveEdges,false):std::nullopt;
    check("excess static request remains inside original angular target envelope",
        clipped&&clipped->clippedTargets==1&&clipped->adjusted[0].target.angle==activeTargetLimit);
}
static Result run(bool drive,bool physicalLimits,float floorFriction,bool weightByDemand){
    Result out;
    World w(9,4,32*1024*1024,121);
    if(!w.box(k(1),{0,-20},{1200,20},0,true,floorFriction)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.capsule(k(3),{700,80.3f},30,80,80)||!w.setPawn(k(2))||!w.setPawn(k(3))){
        check("fixture world",false);return out;}
    std::array<Leg,2> legs{};
    for(unsigned i=0;i<2;++i){
        auto& l=legs[i];const double side=i?1.:-1.;
        const size_t t=index(i?"thigh_r":"thigh_l"),c=index(i?"calf_r":"calf_l"),f=index(i?"foot_r":"foot_l");
        auto pad=place(samples[f].geom,float(side*58),0);
        if(!pad){check("actual sole",false);return out;}
        l.sole=*pad;l.ankle=pad->origin;l.footAngle=pad->angle;
        l.kneeLocal=measuredAnchor(t,c);l.ankleLocal=measuredAnchor(c,f);
        // Initial crouch: measured links inclined about their own axes,
        // opposite signed bends, with level feet and exact anchor closure.
        l.thighAngle=float(-side*.48);l.calfAngle=float(side*.48);
        l.knee=minus(l.ankle,rot(l.ankleLocal,l.calfAngle));
        l.hip=minus(l.knee,rot(l.kneeLocal,l.thighAngle));
        l.thigh=k(5+3*i);l.calf=k(6+3*i);l.foot=k(7+3*i);
        l.hipJoint=k(13+3*i);l.kneeJoint=k(14+3*i);l.ankleJoint=k(15+3*i);
    }
    const XZ root=plus({(legs[0].hip.x+legs[1].hip.x)*.5f,(legs[0].hip.z+legs[1].hip.z)*.5f},{0,8});
    // 5 kg root, 6/3/4 kg thigh/calf/foot use authored override values as
    // fixture values, NOT measured effective body masses. Inertia/COM
    // synthetic; crossbar purposely separates bilateral projected shapes.
    if(!w.box(k(4),root,{70,5},5,false,.35f)){check("fixture root",false);return out;}
    std::vector<SupportMember> roster{{k(4),SupportRole::Other}};
    std::vector<Key> joints;
    for(unsigned i=0;i<2;++i){
        auto& l=legs[i];const auto& t=samples[index(i?"thigh_r":"thigh_l")].geom;
        const auto& c=samples[index(i?"calf_r":"calf_l")].geom;
        const auto& f=samples[index(i?"foot_r":"foot_l")].geom;
        if(!RigBoundary::reviewColdProjected(w,l.thigh,t,1.,{6,center(t),.1},{l.hip,{0,0},l.thighAngle,0},nullptr)||
           !RigBoundary::reviewColdProjected(w,l.calf,c,1.,{3,center(c),.05},{l.knee,{0,0},l.calfAngle,0},nullptr)||
           !RigBoundary::reviewColdProjected(w,l.foot,f,1.,{4,l.sole.localCom,.1},{l.ankle,{0,0},l.footAngle,0},nullptr)){
            check("actual authored leg shapes",false);return out;}
        roster.push_back({l.thigh,SupportRole::Other});roster.push_back({l.calf,SupportRole::Other});
        roster.push_back({l.foot,static_cast<SupportRole>(i+1)});
    }
    // Two actual hand shapes high on root, remain passive. They are present
    // to prove no hand load is counted in this leg extension stage.
    for(unsigned i=0;i<2;++i){
        const auto& g=samples[index(i?"hand_r":"hand_l")].geom;
        XZ p=plus(root,{i?80.f:-80.f,15});
        if(!RigBoundary::reviewColdProjected(w,k(11+i),g,1.,{.5,center(g),.025},{p,{0,0},0,0},nullptr)){
            check("passive hands",false);return out;}
        roster.push_back({k(11+i),static_cast<SupportRole>(i+3)});
    }
    for(const auto& l:legs){
        if(!w.hinge(l.hipJoint,k(4),l.thigh,minus(l.hip,root),{0,0})||
           !w.hinge(l.kneeJoint,l.thigh,l.calf,l.kneeLocal,{0,0})||
           !w.hinge(l.ankleJoint,l.calf,l.foot,l.ankleLocal,{0,0})){
            check("leg joints",false);return out;}
        joints.insert(joints.end(),{l.hipJoint,l.kneeJoint,l.ankleJoint});
    }
    for(unsigned i=0;i<2;++i){
        if(!w.hinge(k(19+i),k(4),k(11+i),minus(w.pose(k(11+i)).p,root),{0,0})){
            check("hand joints",false);return out;}
        joints.push_back(k(19+i));
    }
    // Cold fixture only. The previous trial had no actual native limits;
    // impose exactly the existing CP73 reviewed +/-1.1 fixture interval,
    // never widen the command envelope or write a live body pose.
    if(physicalLimits){
        for(const auto& l:legs)for(auto key:{l.hipJoint,l.kneeJoint,l.ankleJoint}){
            const auto j=w.nativeJoint(key);
            b2RevoluteJoint_SetLimits(j,-1.1f,1.1f);
            b2RevoluteJoint_EnableLimit(j,true);
            if(!b2RevoluteJoint_IsLimitEnabled(j)||b2RevoluteJoint_GetLowerLimit(j)!=-1.1f||
               b2RevoluteJoint_GetUpperLimit(j)!=1.1f){check("actual cold fixture limits",false);return out;}
        }
    }
    const auto floor=w.nativeBody(k(1));b2ShapeId shape=b2_nullShapeId;
    if(b2Body_GetShapes(floor,&shape,1)!=1||!b2Shape_IsValid(shape)||
       b2Shape_GetFriction(shape)!=floorFriction){check("actual cold floor friction",false);return out;}
    double initialClosure=0;for(auto j:joints)initialClosure=std::max(initialClosure,double(w.jointErrorCm(j)));
    check("cold actual authored knee/ankle closures",initialClosure<.001);
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);
    MultiSupportPolicy policy{.001,.01,20,0,0,5};
    std::vector<Event> ev;
    auto step=[&](){
        const auto n=clock.nextNative();const auto t=w.tick();
        if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||
           clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev))return false;
        session.confirm(w.tick());return w.tick()==t+1&&session.confirmedTick()==w.tick();
    };
    auto observe=[&](){
        const Stamp s{9,w.tick(),w.rev(),1,1,1};
        return readMultiSupport(w,s,s,session.confirmedTick(),true,roster,joints,{k(1)},policy);
    };
    out.coherent=initialClosure<.001;
    // Just one actual common step to create contact; no artificial fixation.
    if(!step()){out.coherent=false;return out;}
    auto start=observe();
    if(!start){out.coherent=false;return out;}
    const double base=w.pose(k(4)).p.z,baseCom=start->mass.czCm;
    bool supported=false;unsigned consecutive=0,limitFrames=0,partialFrames=0,excludedTotal=0,loadSamples=0,adjustedTargets=0,clippedTargets=0,staticOverBudget=0;double maxRootAngle=0,maxJointAngle=0,maxFootSlip=0,maxStatic=0,maxDrivenStatic=0,maxPassiveStatic=0;
    const std::array<float,2> startFootX{w.pose(legs[0].foot).p.x,w.pose(legs[1].foot).p.x};
    for(unsigned i=0;i<120;++i){
        if(drive){
            std::vector<TreeDriveBody> bodies;
            for(auto key:{k(4),legs[0].thigh,legs[0].calf,legs[0].foot,legs[1].thigh,legs[1].calf,legs[1].foot}){
                const auto id=w.nativeBody(key);
                bodies.push_back({key,b2Body_GetRotationalInertia(id),b2Body_GetAngularVelocity(id)});
            }
            std::vector<TreeDriveJoint> edges;bool within=true;
            auto edge=[&](Key j,Key a,Key b,float target){
                const float q=std::remainder(w.pose(b).angle-w.pose(a).angle,6.283185307179586f);
                maxJointAngle=std::max(maxJointAngle,std::abs(double(q)));
                within&=std::abs(q)<=1.1f;
                edges.push_back({j,a,b,q,-1.1f,1.1f,{target,140,12,100,2},1.});
            };
            for(const auto& l:legs){
                edge(l.hipJoint,k(4),l.thigh,0);edge(l.kneeJoint,l.thigh,l.calf,0);
                edge(l.ankleJoint,l.calf,l.foot,l.footAngle);
            }
            if(!within)++limitFrames;
            const Stamp stamp{9,w.tick(),w.rev(),1,1,1};const auto hash=w.stateHash();
            const auto load=readVerticalStatics(w,stamp,session.confirmedTick(),true,roster,joints,{k(1)},policy);
            if(w.stateHash()!=hash||w.tick()!=stamp.tick||w.rev()!=stamp.revision){out.coherent=false;break;}
            if(load){
                auto adjusted=loadAdjustedTargets(*load,bodies,edges,weightByDemand);
                if(!adjusted){out.coherent=false;break;}
                ++loadSamples;adjustedTargets+=adjusted->adjustedTargets;clippedTargets+=adjusted->clippedTargets;
                maxStatic=std::max(maxStatic,adjusted->maxStaticNm);
                maxDrivenStatic=std::max(maxDrivenStatic,adjusted->drivenStaticNm);
                maxPassiveStatic=std::max(maxPassiveStatic,adjusted->passiveStaticNm);
                if(adjusted->drivenStaticNm>95)++staticOverBudget;
                edges=std::move(adjusted->adjusted);
            }
            // No claim of equilibrium when the reduced model refuses.
            // Fall back to the exact previous partial controller.
            {
                auto plan=planPartialTreeDrive(bodies,edges,{95,1.25});
                if(!plan){out.coherent=false;break;}
                excludedTotal+=unsigned(plan->excluded.size());
                if(!plan->excluded.empty()&&!plan->steps.empty())++partialFrames;
                double before=0;for(auto v:bodies)before+=v.inertia*b2Body_GetAngularVelocity(w.nativeBody(v.key));
                for(auto v:plan->steps){
                    b2Body_ApplyAngularImpulse(w.nativeBody(v.parent),-v.impulse,true);
                    b2Body_ApplyAngularImpulse(w.nativeBody(v.child),v.impulse,true);
                }
                double after=0;for(auto v:bodies)after+=v.inertia*b2Body_GetAngularVelocity(w.nativeBody(v.key));
                out.reaction=std::max(out.reaction,std::abs(after-before));out.work=std::max(out.work,plan->workUpperJ);if(!plan->steps.empty())++out.active;
            }
        }
        if(!step()){out.coherent=false;break;}++out.steps;
        auto o=observe();if(!o){out.coherent=false;break;}
        const double rise=w.pose(k(4)).p.z-base,com=o->mass.czCm-baseCom;
        out.rise=std::max(out.rise,rise);out.finalRise=rise;out.comRise=com;
        maxRootAngle=std::max(maxRootAngle,std::abs(double(w.pose(k(4)).angle)));
        for(unsigned j=0;j<2;++j)maxFootSlip=std::max(maxFootSlip,std::abs(double(w.pose(legs[j].foot).p.x)-startFootX[j]));
        for(auto j:joints)out.closure=std::max(out.closure,double(w.jointErrorCm(j)));
        supported|=o->feetOnlyReady&&!o->handAssisted;
        // Real increase of torso and aggregate COM; maintained both loaded
        // feet, no hand/other load, actual relative contact speed and COM margin.
        const bool ok=o->feetOnlyReady&&!o->handAssisted&&rise>3&&com>1&&
            std::abs(w.pose(k(4)).angle)<.15f;
        consecutive=ok?consecutive+1:0;out.held=std::max(out.held,consecutive);
        if(drive&&consecutive>=10){out.ready=true;break;}
    }
    std::cout<<"LOAD_DRIVE drive="<<drive<<" weighted="<<weightByDemand<<" load_samples="<<loadSamples<<" adjusted_targets="<<adjustedTargets<<" clipped_targets="<<clippedTargets<<" static_over_budget="<<staticOverBudget<<" max_static_joint_Nm="<<maxStatic<<" max_driven_static_Nm="<<maxDrivenStatic<<" max_passive_static_Nm="<<maxPassiveStatic<<" native_limits="<<physicalLimits<<" floor_friction="<<floorFriction<<" limit_frames="<<limitFrames<<" partial_frames="<<partialFrames<<" excluded_total="<<excludedTotal<<" max_joint_angle_rad="<<maxJointAngle<<" max_foot_slip_cm="<<maxFootSlip<<" ticks="<<w.tick()<<" active="<<out.active<<" held="<<out.held
        <<" initial_closure_cm="<<initialClosure<<" rise_cm="<<out.rise<<" final_rise_cm="<<out.finalRise
        <<" com_rise_cm="<<out.comRise<<" root_angle_max="<<maxRootAngle<<" joint_error_max_cm="<<out.closure
        <<" work_max_J="<<out.work<<" reaction_max="<<out.reaction<<" support_seen="<<supported<<" ready="<<out.ready<<"\n";
    check("same common clock and native leg closure",out.coherent&&out.steps>0&&out.closure<2);
    check("actual support-bound gravity estimate affects native target plan",loadSamples>0&&adjustedTargets>0&&maxStatic>0&&out.coherent);
    return out;
}
int main(){
    loadControls();
    // Exact previous combined cold fixture/limits/friction; only the
    // load-based target correction changes. The accepted CP06B passive
    // baseline peak rise=0 is retained, no duplicate passive campaign.
    for(bool weighted:{false,true}){
        const auto active=run(true,true,.35f,weighted);
        check("bounded reciprocal drive without additional world or budget",active.active>0&&active.work>0&&active.work<=1.25&&active.reaction<.001);
        check("actuation lifts torso and aggregate COM into sustained actual foot support",
              active.coherent&&active.ready&&active.held>=10&&active.finalRise>3&&active.comRise>1);
        check("physical lift exceeds exact previous matched passive control",active.rise>3);
    }
    std::cout<<"LOAD_DRIVE_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;
}
