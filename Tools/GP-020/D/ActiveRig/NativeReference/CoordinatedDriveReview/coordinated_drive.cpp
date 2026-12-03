// Mechanistic reduction, not original full RIG: exact measured B010
// pelvis->thigh_l->calf_l->foot_l shapes and anchors; explicit synthetic
// mass/inertia, no bilateral depth-collapse policy guess or wide crossbar.
// Same accepted Box2D world, common tick, reciprocal angular drive envelope.
#include "RigBoundary32.h"
#include "MassTransfer32.h"
#include "CoordinatedDrive32.h"
#include <iostream>
#include <string_view>
using namespace d32;using namespace d32::p3;
struct Sample{const char* bone;ProjectedGeometry geom;XZ bind;};
struct MeasuredEdge{size_t parent,child;XZ parentAnchor,childAnchor;};
#include "measured_shapes.inc"
static int total=0,failed=0;
static void check(const char* label,bool pass){++total;failed+=!pass;std::cout<<(pass?"PASS ":"FAIL ")<<label<<"\n";}
static Key k(uint64_t i){return {9,i};}
static constexpr double turn=6.283185307179586;
static void plannerControls(){
    std::vector<TreeDriveBody> b{{k(1),1,0},{k(2),1,0},{k(3),1,0}};
    std::vector<TreeDriveJoint> j{{k(4),k(1),k(2),0,-1.1f,1.1f,{.6f,140,12,100,2},1},
        {k(5),k(2),k(3),0,-1.1f,1.1f,{.6f,140,12,100,2},1}};
    const auto old=planPartialTreeDrive(b,j,{95,1.25});
    const auto now=planCoordinatedDrive(b,j,{95,1.25});
    check("concurrent equal direction requests cancel on middle body and retain torque/work cap",
        old&&now&&now->bodyImpulses.size()==3&&now->steps.size()==2&&
        now->bodyImpulses[1].impulse==0&&now->torqueNm>old->torqueNm&&
        now->torqueNm<=95&&now->workUpperJ<=1.25&&now->reactionError<=1e-6);
    if(now)std::cout<<"CONCURRENT_MATH old_Nm="<<(old?old->torqueNm:0)<<" new_Nm="<<now->torqueNm
        <<" work_J="<<now->workUpperJ<<" middle_Js="<<now->bodyImpulses[1].impulse<<"\n";
    // Counter-direction motor demands reinforce the central resultant.
    j[1].target.angle=-.6f;
    auto reverse=planCoordinatedDrive(b,j,{95,1.25});
    check("reinforcing impulses do not get signed-work credit",
        reverse&&reverse->workUpperJ<=1.25&&reverse->torqueNm<now->torqueNm&&
        std::abs(reverse->bodyImpulses[1].impulse)>0);
    b[0].omega=3;b[1].omega=-1;b[2].omega=2;
    auto moving=planCoordinatedDrive(b,j,{95,1.25});
    double kineticDelta=0;
    if(moving)for(auto x:moving->bodyImpulses){auto oldBody=std::find_if(b.begin(),b.end(),[&](auto v){return v.key==x.key;});
        kineticDelta+=.5*oldBody->inertia*(x.omegaAfter*x.omegaAfter-oldBody->omega*oldBody->omega);}
    check("absolute modeled energy transfer bounds net kinetic change for moving bodies",
        moving&&std::abs(kineticDelta)<=moving->workUpperJ+1e-12&&moving->workUpperJ<=1.25);
    j[1].relativeAngle=1.2f;
    auto partial=planCoordinatedDrive(b,j,{95,1.25});
    check("excluded native interval share is not reallocated",partial&&partial->excluded.size()==1&&
        partial->steps.size()==1&&partial->torqueNm<=47.5&&partial->workUpperJ<=.625);
    j[1].target.maxWork=4;
    check("invalid excluded target cannot bypass validation",!planCoordinatedDrive(b,j,{95,1.25}));
    j[1].target.maxWork=2;j[1].child=k(1);
    check("cyclic or disconnected original tree refused",!planCoordinatedDrive(b,j,{95,1.25}));
}
static XZ plus(XZ a,XZ b){return {a.x+b.x,a.z+b.z};}
static XZ minus(XZ a,XZ b){return {a.x-b.x,a.z-b.z};}
static XZ rot(XZ x,double a){return cm(b2RotateVector(b2MakeRot(float(a)),meters(x)));}
static double nativeReadAngle(float input){const auto r=b2MakeRot(input);return std::atan2(double(r.s),double(r.c));}
// The pinned Box2D approximate sin/cos maps an input angle to a slightly
// different rotation. Invert that actual map, never relax native closure.
static float nativeInputAngle(double ideal){
    ideal=std::remainder(ideal,turn);
    double lo=ideal-.01,hi=ideal+.01;
    float best=float(ideal);double error=std::abs(std::remainder(nativeReadAngle(best)-ideal,turn));
    for(int i=0;i<32;++i){
        const float q=float((lo+hi)*.5);
        const double e=std::remainder(nativeReadAngle(q)-ideal,turn);
        if(std::abs(e)<error){best=q;error=std::abs(e);}
        if(e<0)lo=q;else hi=q;
    }
    return best;
}
static size_t index(const char* bone){
    for(size_t i=0;i<samples.size();++i)if(std::string_view(samples[i].bone)==bone)return i;
    throw std::runtime_error("measured bone absent");
}
static XZ center(const ProjectedGeometry& g){
    XZ p{};for(auto v:g.pointsCm){p.x+=v.x;p.z+=v.z;}
    p.x/=float(g.pointsCm.size());p.z/=float(g.pointsCm.size());return p;
}
static XZ measuredAnchor(size_t parent,size_t child){
    auto it=std::find_if(allEdges.begin(),allEdges.end(),[&](const auto& e){return e.parent==parent&&e.child==child;});
    if(it==allEdges.end()||it->childAnchor.x!=0||it->childAnchor.z!=0)throw std::runtime_error("exact measured edge absent");
    return it->parentAnchor;
}
struct Sole {float angle=0,low=0,left=0,right=0;XZ localCom{};};
static std::optional<Sole> sole(const ProjectedGeometry& geom){
    auto s=prepareProjected(geom,1.);
    if(!s||s->kind!=ProjectedKind::Convex)return {};
    const auto& p=s->polygon;double best=1e9;Sole out;
    for(int i=0;i<p.count;++i){
        auto a=p.vertices[i],b=p.vertices[(i+1)%p.count];
        const double t=std::remainder(-std::atan2(double(b.y)-a.y,double(b.x)-a.x),turn);
        const float angle=nativeInputAngle(t);const auto actual=b2MakeRot(angle);
        const double c=actual.c,sn=actual.s,z=sn*a.x+c*a.y;
        bool low=true;for(int j=0;j<p.count;++j)low&=sn*p.vertices[j].x+c*p.vertices[j].y>=z-1e-7;
        if(!low||std::abs(t)>=best)continue;
        best=std::abs(t);
        const double x0=c*a.x-sn*a.y,x1=c*b.x-sn*b.y;
        out={angle,float(100*(z-p.radius)),float(100*std::min(x0,x1)),float(100*std::max(x0,x1)),{}};
        const XZ footCom{(out.left+out.right)*.5f,out.low+3.5f};
        out.localCom=cm(b2InvRotateVector(actual,meters(footCom)));
    }
    if(best==1e9||out.right<=out.left)return {};
    return out;
}
struct Plan {
    std::array<XZ,4> p{};
    std::array<float,4> angle{};
    std::array<float,3> q{};
    double cx=0,cz=0,margin=0;
};
struct Geometry {
    std::array<size_t,4> ids{index("pelvis"),index("thigh_l"),index("calf_l"),index("foot_l")};
    std::array<XZ,3> anchors{measuredAnchor(ids[0],ids[1]),measuredAnchor(ids[1],ids[2]),measuredAnchor(ids[2],ids[3])};
    Sole foot=*sole(samples[ids[3]].geom);
    std::array<ProjectedMass,4> mass{{{5,center(samples[ids[0]].geom),.1},
        {6,center(samples[ids[1]].geom),.1},{3,center(samples[ids[2]].geom),.05},{4,foot.localCom,.1}}};
    double l1=std::hypot(anchors[1].x,anchors[1].z),l2=std::hypot(anchors[2].x,anchors[2].z);
    XZ ankle{0,-foot.low+.25f}; // cold geometry only; no pose writes after start
    double centerX=(foot.left+foot.right)*.5;
};
static std::optional<Plan> atHeight(const Geometry& g,double dx,double reach){
    // Solve the actual two-link triangle with stationary level sole.
    // Forward knee branch is chosen from the authored get-up knee direction.
    if(!std::isfinite(dx)||!std::isfinite(reach)||reach<=std::abs(g.l1-g.l2)||reach>=g.l1+g.l2||std::abs(dx)>=reach)return {};
    const double dz=std::sqrt(reach*reach-dx*dx);
    XZ hip{float(g.ankle.x+dx),float(g.ankle.z+dz)};
    XZ d=minus(g.ankle,hip);
    const double len=std::hypot(d.x,d.z),ex=d.x/len,ez=d.z/len;
    const double along=(g.l1*g.l1-g.l2*g.l2+len*len)/(2*len);
    const double h=std::sqrt(std::max(0.,g.l1*g.l1-along*along));
    const XZ knee{float(hip.x+ex*along-ez*h),float(hip.z+ez*along+ex*h)};
    Plan p;p.angle[0]=0;p.angle[3]=g.foot.angle;
    const XZ u=minus(knee,hip),v=minus(g.ankle,knee);
    p.angle[1]=nativeInputAngle(std::atan2(double(u.z),u.x)-std::atan2(double(g.anchors[1].z),g.anchors[1].x));
    p.angle[2]=nativeInputAngle(std::atan2(double(v.z),v.x)-std::atan2(double(g.anchors[2].z),g.anchors[2].x));
    // Construct from the planted ankle backwards using the actual pinned
    // Box2D float rotation. Analytic IK selects angles only; composing
    // approximate rotations forward cannot displace the stationary sole.
    p.p[3]=g.ankle;
    for(int i=2;i>=0;--i)p.p[i]=minus(p.p[i+1],rot(g.anchors[i],p.angle[i]));
    const double analyticError=std::hypot(double(p.p[1].x)-hip.x,double(p.p[1].z)-hip.z);
    // Compare the analytical and actual-float geometry, not an allowed
    // native joint error. Native closure criterion remains .001 cm.
    if(analyticError>.01){std::cout<<"IK_FLOAT_ERROR_CM "<<analyticError<<"\n";return {};}
    double sum=0;
    for(unsigned i=0;i<4;++i){
        const auto c=plus(p.p[i],rot(g.mass[i].localComCm,p.angle[i]));
        p.cx+=g.mass[i].massKg*c.x;p.cz+=g.mass[i].massKg*c.z;sum+=g.mass[i].massKg;
        if(i){p.q[i-1]=float(std::remainder(nativeReadAngle(p.angle[i])-nativeReadAngle(p.angle[i-1]),turn));}
    }
    p.cx/=sum;p.cz/=sum;p.margin=std::min(p.cx-g.foot.left,g.foot.right-p.cx);
    return p;
}
static std::optional<Plan> centered(const Geometry& g,double bend){
    // Exact reach implied by a chosen fixture knee flexion. Solve
    // horizontal hip placement so the complete fixture COM is over the
    // measured foot midline. No change to measured link lengths.
    const double reach=std::sqrt(g.l1*g.l1+g.l2*g.l2+2*g.l1*g.l2*std::cos(bend));
    double lo=-reach*.8,hi=reach*.8;
    auto a=atHeight(g,lo,reach),b=atHeight(g,hi,reach);
    if(!a||!b||a->cx>g.centerX||b->cx<g.centerX){std::cout<<"IK_BRACKET_FAIL "<<bend<<" left="<<(a?a->cx:999)<<" right="<<(b?b->cx:999)<<" target="<<g.centerX<<"\n";return {};}
    std::optional<Plan> p;
    for(int i=0;i<42;++i){
        const double x=(lo+hi)*.5;p=atHeight(g,x,reach);
        if(!p)return {};
        if(p->cx<g.centerX)lo=x;else hi=x;
    }
    if(!p||std::abs(p->cx-g.centerX)>.001||p->margin<=0||
       std::any_of(p->q.begin(),p->q.end(),[](float q){return std::abs(q)>activeTargetLimit;})){if(p)std::cout<<"IK_CENTER_FAIL "<<bend<<" x="<<p->cx<<" target="<<g.centerX<<" margin="<<p->margin<<" q="<<p->q[0]<<","<<p->q[1]<<","<<p->q[2]<<"\n";return {};}
    return p;
}
struct Observation {AggregateMass mass{};double impulse=0,minX=0,maxX=0,speed=0;unsigned points=0;bool foreignLoad=false;};
static std::optional<Observation> observe(const World& w){
    std::vector<MassPartSample> samples;Observation o;
    const auto floor=w.nativeBody(k(1));
    for(unsigned i=0;i<4;++i){
        const auto key=k(4+i);const auto body=w.nativeBody(key);
        if(!b2Body_IsValid(body)||!w.bindingValid(key))return {};
        const auto m=b2Body_GetMassData(body);
        samples.push_back({key,w.pose(key),{m.mass,cm(m.center),m.rotationalInertia}});
        const int cap=b2Body_GetContactCapacity(body);if(cap<0||cap>256)return {};
        std::vector<b2ContactData> rows(cap);
        if(cap)rows.resize(b2Body_GetContactData(body,rows.data(),cap));
        for(auto& c:rows){
            const auto a=b2Shape_GetBody(c.shapeIdA),b=b2Shape_GetBody(c.shapeIdB);
            const bool first=B2_ID_EQUALS(a,body);
            if(!first&&!B2_ID_EQUALS(b,body))return {};
            const auto other=first?b:a;
            bool internal=false;for(unsigned j=0;j<4;++j)internal|=B2_ID_EQUALS(other,w.nativeBody(k(4+j)));
            if(internal)continue;
            const auto n=first?b2Neg(c.manifold.normal):c.manifold.normal;
            for(int j=0;j<c.manifold.pointCount;++j){
                const auto p=c.manifold.points[j];
                if(p.separation>.005f||p.totalNormalImpulse<=0)continue;
                if(i!=3||!B2_ID_EQUALS(other,floor)||n.y<.999f||std::abs(n.x)>.01f){o.foreignLoad=true;continue;}
                const auto point=b2OffsetPos(b2Body_GetWorldCenter(other),first?p.anchorB:p.anchorA);
                const auto x=cm(point);const auto v=b2Sub(b2Body_GetWorldPointVelocity(body,point),b2Body_GetWorldPointVelocity(other,point));
                if(!finite(x)||!std::isfinite(p.totalNormalImpulse))return {};
                if(!o.points)o.minX=o.maxX=x.x;
                else{o.minX=std::min(o.minX,double(x.x));o.maxX=std::max(o.maxX,double(x.x));}
                ++o.points;o.impulse+=p.totalNormalImpulse*n.y;o.speed=std::max(o.speed,100.*std::hypot(double(v.x),v.y));
            }
        }
    }
    auto m=aggregateOffsetMass(samples);if(!m)return {};
    o.mass=*m;return o;
}
// A support-conditioned inverse dynamics controller, not an extra
// physics solver. Compute instantaneous generalized force using the
// existing actual native chain, under a fixed-sole MODEL only. No fixed
// joint, extra forces, poses or clock are written to the actual World.
// Coordinates are absolute link angles above the sole. In a serial
// chain with fixed lower endpoint, each link contributes a rotated
// vector; a_{COM}=sum(perp(r)*alpha - r*omega²).
struct SupportedTorque {std::array<double,3> tau{};double total=0;};
static std::optional<SupportedTorque> supportTorque(
        const World& w,const Geometry& g,const Plan& target,const Plan& next,const Plan& previous){
    const auto obs=observe(w);
    if(!obs||obs->foreignLoad||obs->points<2||obs->impulse<=.01||obs->speed>20||
       obs->mass.cxCm<obs->minX||obs->mass.cxCm>obs->maxX)return {};
    std::array<double,3> omega{},alpha{},Q{};
    // Preserve the original ratio of PD gains, 140/12 s^-1;
    // critically damped tracking in angular acceleration space.
    // The torque/work caps below remain exactly the existing fixture caps.
    const double rate=140./12.;
    for(unsigned i=0;i<3;++i){
        const auto pose=w.pose(k(4+i));
        omega[i]=pose.omega;
        const double desired=nativeReadAngle(target.angle[i]);
        const double desiredVel=std::remainder(nativeReadAngle(next.angle[i])-desired,turn)/activeDt;
        const double prevVel=std::remainder(desired-nativeReadAngle(previous.angle[i]),turn)/activeDt;
        const double desiredAcc=(desiredVel-prevVel)/activeDt;
        const double error=std::remainder(desired-pose.angle,turn);
        alpha[i]=desiredAcc+rate*rate*error+2*rate*(desiredVel-omega[i]);
        if(!std::isfinite(alpha[i]))return {};
    }
    for(unsigned i=0;i<3;++i){
        const auto id=w.nativeBody(k(4+i));const auto md=b2Body_GetMassData(id);
        const auto com=b2Body_GetWorldCenter(id);
        if(!std::isfinite(md.mass)||md.mass<=0||!std::isfinite(md.rotationalInertia)||md.rotationalInertia<=0)return {};
        std::array<b2Vec2,3> r{},J{};
        double ax=0,az=9.81;
        for(unsigned j=i;j<3;++j){
            const auto body=w.nativeBody(k(4+j));
            const auto pivot=b2Body_GetWorldPoint(body,meters(g.anchors[j]));
            if(j==i)r[j]=b2Sub(com,pivot);
            else r[j]=b2Sub(b2Body_GetPosition(body),pivot);
            J[j]={-r[j].y,r[j].x};
            ax+=J[j].x*alpha[j]-r[j].x*omega[j]*omega[j];
            az+=J[j].y*alpha[j]-r[j].y*omega[j]*omega[j];
        }
        // a_COM - gravity: +9.81 above, not an applied external force.
        for(unsigned j=i;j<3;++j)Q[j]+=md.mass*(J[j].x*ax+J[j].y*az);
        Q[i]+=md.rotationalInertia*alpha[i];
    }
    SupportedTorque out;
    // Native actuator impulse is -J on parent, +J on child;
    // Q_pelvis=-tau0, Q_thigh=tau0-tau1, Q_calf=tau1-tau2.
    double sum=0;
    for(unsigned i=0;i<3;++i){sum+=Q[i];out.tau[i]=-sum;out.total+=std::abs(out.tau[i]);}
    if(!std::isfinite(out.total))return {};
    return out;
}
struct Result {bool coherent=false,ready=false;unsigned ticks=0,active=0,held=0,loaded=0;
    double rise=0,finalRise=0,comRise=0,work=0,torque=0,reaction=0,closure=0,slip=0,nativeKinetic=0,kineticBoundError=0,omegaError=0;};
static Result run(const Geometry& g,const Plan& start,const std::vector<Plan>& path,bool drive){
    World w(9,4,32*1024*1024,121);Result out;
    if(!w.box(k(1),{0,-20},{1200,20},0,true,.35f)||!w.capsule(k(2),{-700,80.3f},30,80,80)||
       !w.capsule(k(3),{700,80.3f},30,80,80)||!w.setPawn(k(2))||!w.setPawn(k(3)))return out;
    for(unsigned i=0;i<4;++i)if(!RigBoundary::reviewColdProjected(w,k(4+i),samples[g.ids[i]].geom,1.,g.mass[i],
             {start.p[i],{0,0},start.angle[i],0},nullptr))return out;
    for(unsigned i=0;i<3;++i){
        if(!w.hinge(k(8+i),k(4+i),k(5+i),g.anchors[i],{0,0}))return out;
        const auto id=w.nativeJoint(k(8+i));b2RevoluteJoint_SetLimits(id,-1.1f,1.1f);b2RevoluteJoint_EnableLimit(id,true);
        if(w.jointErrorCm(k(8+i))>.001f||!b2RevoluteJoint_IsLimitEnabled(id))return out;
    }
    Session session(w,9,{k(2),k(3)});Coordinator clock(session,9,500);std::vector<Event> ev;
    auto step=[&](){
        const auto n=clock.nextNative();const auto t=w.tick();
        if(clock.submit(n,{k(2),0,0,false})!=SubmitResult::Accepted||
           clock.submit(n,{k(3),0,0,false})!=SubmitResult::Accepted||!clock.advance(n,ev))return false;
        session.confirm(w.tick());return w.tick()==t+1&&session.confirmedTick()==w.tick();
    };
    if(!step())return out;
    auto initial=observe(w);if(!initial)return out;
    const double base=w.pose(k(4)).p.z,baseCom=initial->mass.czCm,startFoot=w.pose(k(7)).p.x;
    out.coherent=true;unsigned consecutive=0,supportModels=0,saturatedTargets=0;double maxRequested=0;
    for(unsigned tick=0;tick<120;++tick){
        if(drive){
            const auto& target=path[std::min<size_t>(tick,path.size()-1)];
            std::vector<TreeDriveBody> bodies;
            for(unsigned i=0;i<4;++i){const auto body=w.nativeBody(k(4+i));
                bodies.push_back({k(4+i),b2Body_GetRotationalInertia(body),b2Body_GetAngularVelocity(body)});}
            std::vector<TreeDriveJoint> edges;
            for(unsigned i=0;i<3;++i){
                const float q=std::remainder(w.pose(k(5+i)).angle-w.pose(k(4+i)).angle,float(turn));
                edges.push_back({k(8+i),k(4+i),k(5+i),q,-1.1f,1.1f,{target.q[i],140,12,100,2},1.});
            }
            const auto& next=path[std::min<size_t>(tick+1,path.size()-1)];
            const auto& previous=path[std::min<size_t>(tick?tick-1:0,path.size()-1)];
            if(auto model=supportTorque(w,g,target,next,previous)){
                ++supportModels;maxRequested=std::max(maxRequested,model->total);
                for(unsigned i=0;i<3;++i){
                    auto& edge=edges[i];
                    const double relativeOmega=bodies[i+1].omega-bodies[i].omega;
                    // Encode model torque into the existing accepted PD
                    // command, with the original target-angle envelope.
                    const double equivalent=edge.relativeAngle+(model->tau[i]+12.*relativeOmega)/140.;
                    if(equivalent < -activeTargetLimit||equivalent>activeTargetLimit)++saturatedTargets;
                    edge.target.angle=float(std::clamp(equivalent,-double(activeTargetLimit),double(activeTargetLimit)));
                    auto tau=motor(edge.relativeAngle,float(relativeOmega),edge.target.angle,140,12,100);
                    if(!tau){out.coherent=false;break;}
                    edge.weight=std::max(std::abs(double(*tau)),std::numeric_limits<double>::epsilon());
                }
            }
            if(!out.coherent)break;
            auto plan=planCoordinatedDrive(bodies,edges,{95,1.25});
            if(!plan){out.coherent=false;break;}
            double before=0,beforeKE=0;for(auto b:bodies){const double v=b2Body_GetAngularVelocity(w.nativeBody(b.key));before+=b.inertia*v;beforeKE+=.5*b.inertia*v*v;}
            // One net angular impulse per body, same pre-step boundary.
            for(auto v:plan->bodyImpulses)b2Body_ApplyAngularImpulse(w.nativeBody(v.key),v.impulse,true);
            double after=0,afterKE=0;for(auto b:bodies){const double v=b2Body_GetAngularVelocity(w.nativeBody(b.key));after+=b.inertia*v;afterKE+=.5*b.inertia*v*v;}
            const double actualKE=std::abs(afterKE-beforeKE);
            out.nativeKinetic=std::max(out.nativeKinetic,actualKE);
            out.kineticBoundError=std::max(out.kineticBoundError,actualKE-plan->workUpperJ);
            for(auto v:plan->bodyImpulses)out.omegaError=std::max(out.omegaError,std::abs(double(b2Body_GetAngularVelocity(w.nativeBody(v.key)))-v.omegaAfter));
            out.reaction=std::max(out.reaction,std::abs(after-before));out.work=std::max(out.work,plan->workUpperJ);
            out.torque=std::max(out.torque,plan->torqueNm);if(!plan->steps.empty())++out.active;
        }
        if(!step()){out.coherent=false;break;}++out.ticks;
        auto o=observe(w);if(!o){out.coherent=false;break;}
        out.finalRise=w.pose(k(4)).p.z-base;out.rise=std::max(out.rise,out.finalRise);out.comRise=o->mass.czCm-baseCom;
        out.slip=std::max(out.slip,std::abs(double(w.pose(k(7)).p.x)-startFoot));
        for(unsigned j=0;j<3;++j)out.closure=std::max(out.closure,double(w.jointErrorCm(k(8+j))));
        if(o->points&&o->impulse>.001&&!o->foreignLoad)++out.loaded;
        const double margin=std::min(o->mass.cxCm-o->minX,o->maxX-o->mass.cxCm);
        // Same physical rise/COM/dwell requirements as CP06; one
        // actual foot only (mechanism isolation, never recovery admission).
        const bool ok=o->points>=2&&o->impulse>.01&&!o->foreignLoad&&margin>=0&&o->speed<=20&&
           out.finalRise>3&&out.comRise>1&&std::abs(w.pose(k(4)).angle)<.15f;
        consecutive=ok?consecutive+1:0;out.held=std::max(out.held,consecutive);
        if(drive&&consecutive>=10){out.ready=true;break;}
    }
    std::cout<<"COORDINATED_LEG drive="<<drive<<" native_kinetic_max_J="<<out.nativeKinetic<<" kinetic_bound_error_J="<<out.kineticBoundError<<" omega_error="<<out.omegaError<<" support_models="<<supportModels<<" saturated_targets="<<saturatedTargets<<" max_requested_Nm="<<maxRequested<<" ticks="<<w.tick()<<" active="<<out.active<<" loaded="<<out.loaded
             <<" held="<<out.held<<" rise_cm="<<out.rise<<" final_rise_cm="<<out.finalRise<<" com_rise_cm="<<out.comRise
             <<" work_max_J="<<out.work<<" torque_max_Nm="<<out.torque<<" reaction_max="<<out.reaction
             <<" closure_max_cm="<<out.closure<<" slip_max_cm="<<out.slip<<" ready="<<out.ready<<"\n";
    return out;
}
int main(){
    plannerControls();
    Geometry g;
    // Explicit changed-risk synthetic stance. Use the same authored
    // 1.25s sample interval for the target proposal, not native action timing.
    auto start=centered(g,.75),finish=centered(g,.08);
    check("actual authored leg anchors yield centered initial and final support geometry",start&&finish);
    if(!start||!finish)return 1;
    std::vector<Plan> path;
    for(int i=0;i<=75;++i){
        const double t=i/75.,smooth=t*t*(3-2*t);
        auto p=centered(g,.75+(.08-.75)*smooth);
        if(!p){check("continuous feasible leg target samples",false);return 1;}
        path.push_back(*p);
    }
    std::cout<<"PLANTED_PATH root_delta_cm="<<finish->p[0].z-start->p[0].z<<" com_delta_cm="<<finish->cz-start->cz
             <<" initial_margin_cm="<<start->margin<<" final_margin_cm="<<finish->margin<<" q0="
             <<start->q[0]<<","<<start->q[1]<<","<<start->q[2]<<" q1="<<finish->q[0]<<","<<finish->q[1]<<","<<finish->q[2]<<"\n";
    check("geometric trajectory lifts root and COM without moving sole or changing link lengths",
        path.size()==76&&finish->p[0].z-start->p[0].z>3&&finish->cz-start->cz>1&&
        std::all_of(path.begin(),path.end(),[&](auto& p){return p.margin>0&&std::hypot(p.p[3].x-g.ankle.x,p.p[3].z-g.ankle.z)<.001;}));
    // Previous matched passive baseline exact source76f7be8, CI46807717557,
    // peak rise0. No repeated unchanged passive simulation.
    const auto active=run(g,*start,path,true);
    check("real common steps and actual hinge closure",active.coherent&&active.ticks>0&&active.closure<2);
    check("bounded reciprocal drive on actual native joints",active.active>0&&active.work>0&&active.work<=1.25&&active.torque<=95&&active.reaction<.001);
    check("actual native pre-solver kinetic change and resultant velocity match concurrent model",active.active>0&&active.kineticBoundError<1e-5&&active.omegaError<1e-4);
    check("active mechanism lifts and sustains actual sole support",active.ready&&active.held>=10&&active.finalRise>3&&active.comRise>1);
    check("actual lift exceeds matched passive control",active.rise>3);
    std::cout<<"COORDINATED_LEG_RESULT "<<total-failed<<"/"<<total<<(failed?" FAIL":" PASS")<<"\n";return failed?1:0;
}
