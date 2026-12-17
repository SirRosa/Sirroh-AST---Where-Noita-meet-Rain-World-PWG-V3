#pragma once
#include "Traversal/LocalDropGraph.h"
#include "WorldField/Plan/G6CandidateSpawn.h"

namespace pwg::gp060 {
// A directed Stand -> Hang -> Stand candidate, with both authored G4
// witnesses on the same live field. It is not a native execution receipt.
class BasinAuthoredClimb final {
    traversal::LocalDirectedRoute enter_,up_;
    std::optional<traversal::StandSample> takeoff_;
    std::vector<traversal::PathPoint> observed_;
    BasinAuthoredClimb(traversal::LocalDirectedRoute enter,traversal::LocalDirectedRoute up,
        std::optional<traversal::StandSample> takeoff,std::vector<traversal::PathPoint> observed)
        :enter_(std::move(enter)),up_(std::move(up)),takeoff_(std::move(takeoff)),observed_(std::move(observed)){}
public:
    using Frame=traversal::BoundFieldTraversal;
    using Route=traversal::LocalDirectedRoute;
    using Point=traversal::Vec2;
    // The optional input is a continuous takeoff-to-air trace produced by
    // the same real movement run; the air graph node alone is not a floor.
    static std::optional<BasinAuthoredClimb> join(const Frame& frame,const Route& a,const Route& b,
        std::optional<traversal::StandSample> takeoff={},std::vector<traversal::PathPoint> observed={}){
        using namespace traversal;
        const bool air=a.asset==94||a.asset==95;
        if(!frame.lease()||a.activation!=frame.lease()->id||b.activation!=a.activation||
           a.scope!=frame.view().scope||b.scope!=a.scope||a.tick>b.tick||
           (!air&&(a.asset<1||a.asset>4))||(b.asset!=25&&b.asset!=26)||
           air!=bool(takeoff)||(!air&&!observed.empty())||
           !a.sequence||a.predecessor||b.predecessor!=a.sequence||b.sequence<=a.sequence||
           a.nodes[0].kind!=(air?LocalNodeKind::Air:LocalNodeKind::Stand)||a.nodes[1].kind!=LocalNodeKind::Hang||
           b.nodes[0].kind!=LocalNodeKind::Hang||b.nodes[1].kind!=LocalNodeKind::Stand||
           a.edge.from!=0||a.edge.to!=1||b.edge.from!=0||b.edge.to!=1||
           a.edge.dependencies.empty()||b.edge.dependencies.empty()||
           !a.capsule.valid()||!sameBody(a.capsule,b.capsule)||
           !exactTerrainTarget(a.nodes[1].feature,b.nodes[0].feature)||
           // Recorded native settling between authored end and the next
           // action may move by a fraction of a cm on the same grip.
           !close(a.edge.terminal,b.edge.launch,.5)||
           !a.edge.launch.finite()||!b.edge.terminal.finite())return {};
        const auto fresh=[&](const auto& r){
            const auto v=r.terrainFreshness(frame);
            // Same activation asserted above; a later tick may use exactly
            // the same immutable field, but never a new transaction or halo.
            return v==GraphFreshness::Current||v==GraphFreshness::NeedsRecheck;
        };
        if(!fresh(a)||!fresh(b))return {};
        const auto stand=[&](const TerrainTargetDescriptor& support,Point p){
            if(!p.finite()||support.activation!=frame.lease()->id)return false;
            const auto hit=frame.resolve(support);
            return hit.status==Availability::Valid&&hit.anchor.nz==1.&&
                   std::abs(hit.anchor.x-p.x)<.001&&
                   std::abs(hit.anchor.z+a.capsule.halfHeightCm-p.z)<=a.capsule.contactToleranceCm+.05;
        };
        if(!stand(b.nodes[1].feature,b.edge.terminal))return {};
        if(air){
            if(!stand(takeoff->support,takeoff->center)||observed.size()<2||observed.size()>128||
               !close(observed.front().center,takeoff->center,.001)||
               !close(observed.back().center,a.edge.launch,.001))return {};
            // Check the whole grounded-to-air path without summing a loose
            // bounding rectangle across unloaded chunks or skipping samples.
            for(size_t i=1;i<observed.size();++i){
                const auto p=observed[i-1],q=observed[i];
                if(!close(p.center,q.center,60.)||!std::isfinite(p.errorToNextCm)||
                   p.errorToNextCm<0.||p.errorToNextCm>2.)return {};
                const double margin=p.errorToNextCm+1.;
                auto bounds=capsuleEnvelope(p.center,q.center,a.capsule);
                bounds.min.x-=margin;bounds.min.z-=margin;bounds.max.x+=margin;bounds.max.z+=margin;
                const auto window=CandidateClearanceWindow::build(frame.geometry(),bounds);
                if(!window||sweepCapsulePath(frame.view(),a.capsule,{p,{q.center,0.}},*window).evidence.status!=Availability::Valid)return {};
            }
        }else if(!stand(a.nodes[0].feature,a.edge.launch))return {};
        return BasinAuthoredClimb(a,b,std::move(takeoff),std::move(observed));
    }
    Point from()const{return takeoff_?takeoff_->center:enter_.edge.launch;}
    Point to()const{return up_.edge.terminal;}
    bool usable(const Frame& frame,const traversal::CapsuleProfile& body)const{
        return sameBody(enter_.capsule,body)&&bool(join(frame,enter_,up_,takeoff_,observed_));
    }
private:
    static bool close(Point a,Point b,double tol){
        return a.finite()&&b.finite()&&std::hypot(a.x-b.x,a.z-b.z)<=tol;
    }
    static bool sameBody(const traversal::CapsuleProfile& a,const traversal::CapsuleProfile& b){
        return a.revision==b.revision&&a.radiusCm==b.radiusCm&&a.halfHeightCm==b.halfHeightCm&&
               a.contactToleranceCm==b.contactToleranceCm;
    }
};
} // namespace pwg::gp060
