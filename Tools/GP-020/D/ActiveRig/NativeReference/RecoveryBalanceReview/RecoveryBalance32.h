// Three-link CP73 static-floor balance candidate, scoped to the existing owner.
// Linear inverted-pendulum capture estimate + instantaneous anchored COM
// Jacobian; NOT a constrained-dynamics proof, a new solver, or AST calibration.
#pragma once
#include "RecoveryDrive32.h"
namespace d32::p3 {
struct CaptureProjection {
    std::array<double,2> targets{};
    double nominalCaptureCm=0,projectedCaptureCm=0;
    bool corrected=false;
};
// Least-squares correction in joint-angle space, under the exact box
// constraints and one affine capture-point condition. No gain tuning.
inline std::optional<CaptureProjection> projectCapture(
    double capture,const std::array<double,2>& current,const std::array<double,2>& nominal,
    const std::array<double,2>& jac,const std::array<double,2>& lo,
    const std::array<double,2>& hi,double left,double right){
    if(!std::isfinite(capture)||!std::isfinite(left)||!std::isfinite(right)||left>right)return {};
    double minCapture=capture,maxCapture=capture,nominalCapture=capture;
    for(size_t i=0;i<2;++i){
        if(!std::isfinite(current[i])||!std::isfinite(nominal[i])||!std::isfinite(jac[i])||
           !std::isfinite(lo[i])||!std::isfinite(hi[i])||lo[i]>hi[i]||nominal[i]<lo[i]||nominal[i]>hi[i])return {};
        const double a=jac[i]*(lo[i]-current[i]),b=jac[i]*(hi[i]-current[i]);
        minCapture+=std::min(a,b);maxCapture+=std::max(a,b);
        nominalCapture+=jac[i]*(nominal[i]-current[i]);
    }
    if(!std::isfinite(minCapture)||!std::isfinite(maxCapture)||!std::isfinite(nominalCapture))return {};
    CaptureProjection out{nominal,nominalCapture,nominalCapture,false};
    if(nominalCapture>=left&&nominalCapture<=right)return out;
    // The center gives margin; if unreachable, use the nearest reachable
    // point inside the actual loaded span. No feasible overlap => no plan.
    if(maxCapture<left||minCapture>right)return {};
    const double wanted=std::clamp(left+(right-left)*.5,std::max(left,minCapture),std::min(right,maxCapture));
    double bound=0;
    for(size_t i=0;i<2;++i)if(jac[i]!=0)
        bound=std::max({bound,std::abs((lo[i]-nominal[i])/jac[i]),std::abs((hi[i]-nominal[i])/jac[i])});
    if(!std::isfinite(bound)||bound<=0)return {};
    double a=-bound,b=bound;
    for(int n=0;n<64;++n){
        const double lambda=a+(b-a)*.5;
        double c=capture;
        for(size_t i=0;i<2;++i)c+=jac[i]*(std::clamp(nominal[i]+lambda*jac[i],lo[i],hi[i])-current[i]);
        if(c<wanted)a=lambda;else b=lambda;
    }
    const double lambda=a+(b-a)*.5;
    out.projectedCaptureCm=capture;
    for(size_t i=0;i<2;++i){
        out.targets[i]=std::clamp(nominal[i]+lambda*jac[i],lo[i],hi[i]);
        out.projectedCaptureCm+=jac[i]*(out.targets[i]-current[i]);
    }
    if(!std::isfinite(out.projectedCaptureCm)||std::abs(out.projectedCaptureCm-wanted)>1e-6)return {};
    out.corrected=true;return out;
}
struct BalanceRead {
    Stamp stamp{};
    double leftCm=0,rightCm=0,loadNs=0,copCm=0,comXCm=0,comZCm=0,comVxCmS=0,captureCm=0;
    std::array<double,2> jac{},current{},lo{},hi{};
    unsigned points=0;
};
inline std::optional<BalanceRead> readStaticBalance(const World& w,const State& s,
    Key supportBody,Key support,double minImpulse,uint64_t confirmed){
    if(!driveRoster(s,supportBody,support)||supportBody!=s.links[0]||
       s.stamp.tick!=w.tick()||s.stamp.revision!=w.rev()||confirmed!=w.tick()||
       !std::isfinite(minImpulse)||minImpulse<=0)return {};
    const auto foot=w.nativeBody(supportBody),floor=w.nativeBody(support);
    if(!b2Body_IsValid(foot)||!b2Body_IsValid(floor)||!w.bindingValid(supportBody)||
       !w.bindingValid(support)||b2Body_GetType(floor)!=b2_staticBody)return {};
    BalanceRead out;out.stamp=s.stamp;
    out.leftCm=std::numeric_limits<double>::infinity();out.rightCm=-out.leftCm;
    double floorZ=0,weightedX=0;
    int count=b2Body_GetContactCapacity(foot);
    if(count<=0||count>256)return {};
    std::vector<b2ContactData> contacts(count);
    contacts.resize(b2Body_GetContactData(foot,contacts.data(),count));
    for(const auto& c:contacts){
        const auto a=b2Shape_GetBody(c.shapeIdA),b=b2Shape_GetBody(c.shapeIdB);
        const bool footA=B2_ID_EQUALS(a,foot);
        if(!footA&&!B2_ID_EQUALS(b,foot))continue;
        if(!B2_ID_EQUALS(footA?b:a,floor))continue;
        const auto normal=footA?b2Neg(c.manifold.normal):c.manifold.normal;
        // Flat static support only: the LIP approximation below is not
        // admitted on inclines, moving terrain, hands or an unknown floor.
        if(!std::isfinite(normal.x)||!std::isfinite(normal.y)||std::abs(normal.x)>.01f||normal.y<.999f)continue;
        for(int i=0;i<c.manifold.pointCount;++i){
            const auto p=c.manifold.points[i];
            if(!std::isfinite(p.separation)||p.separation>.005f||
               !std::isfinite(p.totalNormalImpulse)||p.totalNormalImpulse<=0)continue;
            const auto pos=cm(b2OffsetPos(b2Body_GetWorldCenter(floor),footA?p.anchorB:p.anchorA));
            if(!finite(pos))return {};
            out.leftCm=std::min(out.leftCm,double(pos.x));out.rightCm=std::max(out.rightCm,double(pos.x));
            floorZ+=double(pos.z)*p.totalNormalImpulse;weightedX+=double(pos.x)*p.totalNormalImpulse;
            out.loadNs+=p.totalNormalImpulse;++out.points;
        }
    }
    if(!out.points||out.loadNs<minImpulse||!std::isfinite(out.loadNs))return {};
    floorZ/=out.loadNs;
    if(!std::isfinite(weightedX))return {};
    out.copCm=std::clamp(weightedX/out.loadNs,out.leftCm,out.rightCm);
    double mass=0;std::array<double,3> m{},z{};
    for(size_t i=0;i<3;++i){
        const auto id=w.nativeBody(s.links[i]);
        if(!b2Body_IsValid(id)||!w.bindingValid(s.links[i])||b2Body_GetType(id)!=b2_dynamicBody)return {};
        const auto pos=cm(b2Body_GetWorldCenter(id)),v=cm(b2Body_GetLinearVelocity(id));
        m[i]=b2Body_GetMass(id);z[i]=pos.z;
        if(!finite(pos)||!finite(v)||!std::isfinite(m[i])||m[i]<=0)return {};
        mass+=m[i];out.comXCm+=m[i]*pos.x;out.comZCm+=m[i]*pos.z;out.comVxCmS+=m[i]*v.x;
    }
    if(!std::isfinite(mass)||std::abs(mass-s.mass)>.01)return {};
    out.comXCm/=mass;out.comZCm/=mass;out.comVxCmS/=mass;
    const double height=out.comZCm-floorZ;
    // Exact pinned World gravity is 9.81 m/s². This is a reduced model,
    // not a claim that the actual multi-body COM follows LIP dynamics.
    if(!std::isfinite(height)||height<=1)return {};
    out.captureCm=out.comXCm+out.comVxCmS/std::sqrt(981./height);
    if(!std::isfinite(out.captureCm))return {};
    for(size_t i=0;i<2;++i){
        const auto j=w.nativeJoint(s.joints[i]);
        if(!b2Joint_IsValid(j)||!w.bindingValid(s.joints[i])||b2Joint_GetType(j)!=b2_revoluteJoint||
           !B2_ID_EQUALS(b2Joint_GetBodyA(j),w.nativeBody(s.links[i]))||
           !B2_ID_EQUALS(b2Joint_GetBodyB(j),w.nativeBody(s.links[i+1]))||
           !b2RevoluteJoint_IsLimitEnabled(j))return {};
        const auto anchor=cm(b2Body_GetWorldPoint(b2Joint_GetBodyA(j),b2Joint_GetLocalFrameA(j).p));
        if(!finite(anchor))return {};
        // dCOMx/dq = -sum(m_downstream*(COMz - pivotZ))/totalMass.
        // Fixed support-root hypothesis; no fake fixed body in the solver.
        for(size_t k=i+1;k<3;++k)out.jac[i]-=m[k]*(z[k]-anchor.z)/mass;
        out.current[i]=std::remainder(w.pose(s.links[i+1]).angle-w.pose(s.links[i]).angle,6.283185307179586f);
        out.lo[i]=std::max(-activeTargetLimit,b2RevoluteJoint_GetLowerLimit(j));
        out.hi[i]=std::min(activeTargetLimit,b2RevoluteJoint_GetUpperLimit(j));
        if(!std::isfinite(out.jac[i])||!std::isfinite(out.lo[i])||!std::isfinite(out.hi[i])||out.lo[i]>out.hi[i])return {};
    }
    return out;
}
// A conservative *actuator impulse* budget based on the previous native
// contact manifold. The parent receives -J; the opposite normal reaction
// would require +J from the existing contact span. No extra external torque.
// Treat just one observed microstep's load as the whole application-tick
// budget (do not multiply by an assumed refresh count or assert force parity).
// This is an upper bound on this proposed actuation, NOT a proof of
// realizable contact reaction, because the next native manifold may change.
inline std::optional<double> supportTorqueCap(double left,double right,double cop,
    double loadNs,double requestedNm,double configuredCapNm){
    for(double x:{left,right,cop,loadNs,requestedNm,configuredCapNm})if(!std::isfinite(x))return {};
    if(left>right||cop<left||cop>right||loadNs<=0||configuredCapNm<0||
       configuredCapNm>activeTorqueLimit)return {};
    if(requestedNm==0)return configuredCapNm;
    const double leverCm=requestedNm>0?right-cop:cop-left;
    const double cap=loadNs*(.01*leverCm)/activeDt;
    if(!std::isfinite(cap)||cap<0)return {};
    return std::min(cap,configuredCapNm);
}
struct BalancedRecoveryProposal{
    RecoveryDriveProposal drive;
    std::optional<BalanceRead> measured;
    std::optional<CaptureProjection> projection;
    std::optional<double> rootTorqueCapNm;
    bool rootCapped=false;
};
inline std::optional<BalancedRecoveryProposal> prepareBalancedRecovery(
    const World& w,const State& s,const std::array<Part,3>& actual,uint64_t confirmed,
    const RecoveryDriveCursor& c,bool authority){
    auto d=prepareRecoveryDrive(w,s,actual,confirmed,c,authority);if(!d)return {};
    BalancedRecoveryProposal out{*d};
    if(d->applyActive){
        out.measured=readStaticBalance(w,s,c.supportBody,c.allowedSupport,c.program.minSupportImpulseNs,confirmed);
        if(out.measured){
            auto& m=*out.measured;
            std::array<double,2> nominal{d->command.targets[0].angle,d->command.targets[1].angle};
            out.projection=projectCapture(m.captureCm,m.current,nominal,m.jac,m.lo,m.hi,m.leftCm,m.rightCm);
            if(out.projection){
                for(size_t i=0;i<2;++i)out.drive.command.targets[i].angle=float(out.projection->targets[i]);
                auto& root=out.drive.command.targets[0];
                const auto requested=motor(float(m.current[0]),actual[1].pose.omega-actual[0].pose.omega,
                                           root.angle,root.kp,root.kd,root.maxTorque);
                if(requested){
                    out.rootTorqueCapNm=supportTorqueCap(m.leftCm,m.rightCm,m.copCm,m.loadNs,*requested,root.maxTorque);
                    if(out.rootTorqueCapNm){
                        out.rootCapped=*out.rootTorqueCapNm<std::abs(double(*requested));
                        root.maxTorque=capDown(*out.rootTorqueCapNm);
                    }
                }
            }
        }
    }
    out.drive.applyActive=d->applyActive&&bool(out.projection)&&bool(out.rootTorqueCapNm);
    out.drive.converged=d->converged&&out.drive.applyActive&&out.measured&&
        out.measured->captureCm>=out.measured->leftCm&&out.measured->captureCm<=out.measured->rightCm&&
        !out.projection->corrected;
    // Preserve original nominal convergence and timeout. Balance correction
    // never counts as achieving a waypoint it has not physically achieved.
    auto& next=out.drive.next;next=c;++next.frames;++next.expected.tick;
    next.held=out.drive.converged?c.held+1:0;
    if(next.held==c.program.holdFrames){
        if(c.index+1==c.program.waypoints.size())next.phase=RecoveryDrivePhase::ReadyForRecoveryReview;
        else{++next.index;next.frames=0;next.held=0;}
    }else if(next.frames==c.program.maxFramesPerWaypoint)next.phase=RecoveryDrivePhase::TimedOut;
    return out;
}
}
