#pragma once
#include "Traversal/TraversalDrive.h"
#include <vector>
#include <limits>

namespace pwg::traversal {
struct Bounds2 {Vec2 min,max;};
struct CollisionEdge {Vec2 a,b;};
enum class Interior:uint8_t {Air,Solid,Unknown};
// Adapter reads exact canonical occupancy, not just boundary contours. Coverage
// attests all edges and interior cells intersecting the swept capsule bounds.
class ClearanceGeometry {
public:
    virtual ~ClearanceGeometry()=default;
    virtual Availability coverage(const Bounds2&,const View&)const=0;
    virtual Interior interior(Vec2,const View&)const=0;
    virtual const std::vector<CollisionEdge>& edges()const=0;
};
struct CapsuleProfile {
    uint64_t revision=0;
    double radiusCm=0,halfHeightCm=0,contactToleranceCm=0;
    bool valid()const{return revision&&std::isfinite(radiusCm)&&radiusCm>0&&
        std::isfinite(halfHeightCm)&&halfHeightCm>=radiusCm&&std::isfinite(contactToleranceCm)&&
        contactToleranceCm>=0&&contactToleranceCm<radiusCm*.1;}
};
struct PathPoint {Vec2 center;double errorToNextCm=0;};
struct ClearanceWork {size_t intervals=0,edgeVisits=0;};
struct PathClearance {Clearance evidence;ClearanceWork work;};
namespace detail {
inline double cross(Vec2 a,Vec2 b){return a.x*b.z-a.z*b.x;}
inline double pointSegmentDistance(Vec2 p,Vec2 a,Vec2 b){
    const Vec2 d=b-a;const double length=std::hypot(d.x,d.z);
    if(length==0)return std::hypot(p.x-a.x,p.z-a.z);
    const Vec2 unit=d*(1/length);
    const double t=std::clamp(dot(p-a,unit),0.,length);
    const Vec2 diff=p-(a+unit*t);return std::hypot(diff.x,diff.z);
}
inline bool within(Vec2 p,Vec2 a,Vec2 b){
    return p.x>=std::min(a.x,b.x)&&p.x<=std::max(a.x,b.x)&&p.z>=std::min(a.z,b.z)&&p.z<=std::max(a.z,b.z);
}
inline double segmentDistance(Vec2 a,Vec2 b,Vec2 c,Vec2 d){
    const double u=cross(b-a,c-a),v=cross(b-a,d-a),w=cross(d-c,a-c),x=cross(d-c,b-c);
    if(((u<0&&v>0)||(u>0&&v<0))&&((w<0&&x>0)||(w>0&&x<0)))return 0;
    if((u==0&&within(c,a,b))||(v==0&&within(d,a,b))||(w==0&&within(a,c,d))||(x==0&&within(b,c,d)))return 0;
    return std::min({pointSegmentDistance(a,c,d),pointSegmentDistance(b,c,d),
                     pointSegmentDistance(c,a,b),pointSegmentDistance(d,a,b)});
}
inline bool insideQuad(Vec2 p,const std::array<Vec2,4>& q){
    bool positive=false,negative=false;double area=0;
    for(unsigned i=0;i<4;++i){const auto j=(i+1)%4;area+=cross(q[i],q[j]);
        const double s=cross(q[j]-q[i],p-q[i]);positive|=s>0;negative|=s<0;}
    return area!=0&&!(positive&&negative);
}
}
// Exact Minkowski sweep of a vertical capsule along each linear interval.
// Curved root trajectories supply a VERIFIED maximum chord error, inflating the
// radius by that error. Endpoints alone with an unproven zero error are invalid
// caller data. All coordinates must be bounded domain-relative centimeters.
inline PathClearance sweepCapsulePath(const View& v,const CapsuleProfile& capsule,
    const std::vector<PathPoint>& path,const ClearanceGeometry& geometry,
    size_t maxIntervals=128,size_t maxEdgeVisits=65536,double coordinateLimitCm=1.e7,
    const CollisionEdge* witnessedFloor=nullptr){
    // Optional single-interval escape from an existing, owner-witnessed
    // upward floor contact. Never grant a new or deeper penetration.
    // The owner supplies the exact canonical edge, not an arbitrary normal.
    // At most .05 cm of initial solver contact error on that one edge.
    PathClearance out;out.evidence={Availability::Invalid,v.tick,v.receipt};
    if(!v.scope.valid()||!v.coherent||!v.receipt){out.evidence.status=Availability::Unavailable;return out;}
    if(!capsule.valid()||capsule.revision!=v.profile||path.empty()||!maxIntervals||maxIntervals>4096||!maxEdgeVisits||
       !std::isfinite(coordinateLimitCm)||coordinateLimitCm<=0||coordinateLimitCm>1.e7)return out;
    if(path.size()>maxIntervals+1){out.evidence.status=Availability::Unavailable;return out;}
    auto bounded=[&](Vec2 p){return p.finite()&&std::abs(p.x)<=coordinateLimitCm&&std::abs(p.z)<=coordinateLimitCm;};
    for(const auto& p:path)if(!bounded(p.center)||!std::isfinite(p.errorToNextCm)||p.errorToNextCm<0||p.errorToNextCm>coordinateLimitCm)return out;
    const double stem=capsule.halfHeightCm-capsule.radiusCm;
    const auto& edges=geometry.edges();
    const size_t count=std::max(size_t(1),path.size()-1);
    for(size_t i=0;i<count;++i){
        ++out.work.intervals;
        const Vec2 a=path[i].center,b=path[std::min(i+1,path.size()-1)].center;
        const double radius=capsule.radiusCm+path[i].errorToNextCm;
        const Bounds2 box{{std::min(a.x,b.x)-radius,std::min(a.z,b.z)-stem-radius},
                          {std::max(a.x,b.x)+radius,std::max(a.z,b.z)+stem+radius}};
        if(!bounded(box.min)||!bounded(box.max))return out;
        const auto covered=geometry.coverage(box,v);
        if(covered!=Availability::Valid){out.evidence.status=covered;return out;}
        const auto inA=geometry.interior(a,v),inB=geometry.interior(b,v);
        if(inA==Interior::Solid||inB==Interior::Solid){out.evidence.status=Availability::Removed;return out;}
        if(inA!=Interior::Air||inB!=Interior::Air){out.evidence.status=Availability::Unavailable;return out;}
        const std::array<Vec2,4> q{{{a.x,a.z-stem},{b.x,b.z-stem},{b.x,b.z+stem},{a.x,a.z+stem}}};
        for(const auto& edge:edges){
            if(out.work.edgeVisits==maxEdgeVisits){out.evidence.status=Availability::Unavailable;return out;}
            ++out.work.edgeVisits;
            if(!bounded(edge.a)||!bounded(edge.b))return out;
            if(std::max(edge.a.x,edge.b.x)<box.min.x||std::min(edge.a.x,edge.b.x)>box.max.x||
               std::max(edge.a.z,edge.b.z)<box.min.z||std::min(edge.a.z,edge.b.z)>box.max.z)continue;
            double distance=std::numeric_limits<double>::infinity();
            if(detail::insideQuad(edge.a,q)||detail::insideQuad(edge.b,q))distance=0;
            else for(unsigned k=0;k<4;++k)distance=std::min(distance,detail::segmentDistance(edge.a,edge.b,q[k],q[(k+1)%4]));
            double tolerance=capsule.contactToleranceCm;
            if(witnessedFloor&&count==1&&path[i].errorToNextCm==0.&&
               edge.a.x==witnessedFloor->a.x&&edge.a.z==witnessedFloor->a.z&&
               edge.b.x==witnessedFloor->b.x&&edge.b.z==witnessedFloor->b.z&&
               edge.a.z==edge.b.z&&edge.a.x>edge.b.x&&
               a.x>=edge.b.x&&a.x<=edge.a.x&&b.z>=a.z){
                const double overlap=edge.a.z+capsule.halfHeightCm-a.z;
                if(overlap>tolerance&&overlap<=.05)
                    tolerance=overlap+1.e-7;
            }
            if(distance<radius-tolerance){out.evidence.status=Availability::Removed;return out;}
        }
    }
    out.evidence.status=Availability::Valid;return out;
}
}
