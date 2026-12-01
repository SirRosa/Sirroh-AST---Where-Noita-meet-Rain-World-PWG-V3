#pragma once
// H-owned authored footprint query. No field reader, owner/lease, new solver,
// native shape ownership, publication, or runtime movement. Existing canonical
// field owner enumerates complete solid cells and passes their exact cm boxes.
#include "HybridPendulum.h"
namespace d32::hybrid {
struct RectCm { XZ lo,hi; };
struct Footprint { Key key; XZ half; Pose pose; RectCm bounds; };
inline bool validRect(RectCm r){
    return finite(r.lo)&&finite(r.hi)&&r.lo.x<r.hi.x&&r.lo.z<r.hi.z&&
           topology::bounded(r.lo)&&topology::bounded(r.hi);
}
inline std::optional<std::array<Footprint,2>> attachedFootprints(const Descriptor& d){
    auto l=describe(d);if(!l||!d.rodContact)return {};
    std::array<Footprint,2> result{};
    for(size_t i=0;i<result.size();++i){
        const auto& b=l->bodies[i+1];
        const auto r=b2MakeRot(b.pose.angle);
        const auto box=b2MakeBox(meters(b.half).x,meters(b.half).y);
        RectCm bounds{{std::numeric_limits<float>::max(),std::numeric_limits<float>::max()},
                      {-std::numeric_limits<float>::max(),-std::numeric_limits<float>::max()}};
        for(int k=0;k<box.count;++k){
            const auto v=cm(b2RotateVector(r,box.vertices[k]));
            const auto q=add(b.pose.p,v);
            bounds.lo.x=std::min(bounds.lo.x,q.x);bounds.lo.z=std::min(bounds.lo.z,q.z);
            bounds.hi.x=std::max(bounds.hi.x,q.x);bounds.hi.z=std::max(bounds.hi.z,q.z);
        }
        if(!validRect(bounds))return {};
        result[i]={b.key,b.half,b.pose,bounds};
    }
    return result;
}
inline bool inside(RectCm r,RectCm admitted){
    return validRect(r)&&validRect(admitted)&&r.lo.x>=admitted.lo.x&&r.lo.z>=admitted.lo.z&&
           r.hi.x<=admitted.hi.x&&r.hi.z<=admitted.hi.z;
}
// Existing pinned Box2D polygon-polygon manifold, not a second solver.
// A zero value means no penetration for this SPECIFIC supported pair, not
// complete field clearance. Reject invalid cells and unbounded shapes.
inline std::optional<float> solidCellPenetrationCm(const Footprint& b,RectCm cell){
    if(!validRect(cell)||!validRect(b.bounds)||!finite(b.half)||b.half.x<1||b.half.z<1||
       b.half.x>1000||b.half.z>1000||!topology::motion(b.pose))return {};
    const XZ center{.5f*(cell.lo.x+cell.hi.x),.5f*(cell.lo.z+cell.hi.z)};
    const XZ half{.5f*(cell.hi.x-cell.lo.x),.5f*(cell.hi.z-cell.lo.z)};
    // Restrict to actual resident-cell or small fixture rectangles; no giant
    // invalid native shapes, no permission to skip enumerating unknown cells.
    if(half.x<.5f||half.z<.5f||half.x>1000||half.z>1000)return {};
    auto a=b2MakeBox(meters(b.half).x,meters(b.half).y);
    auto c=b2MakeBox(meters(half).x,meters(half).y);
    b2Transform xa{meters(b.pose.p),b2MakeRot(b.pose.angle)},xc{meters(center),b2MakeRot(0)};
    const auto m=b2CollidePolygons(&a,&c,b2InvMulTransforms(xa,xc));
    float depth=0;
    for(int i=0;i<m.pointCount;++i){
        if(!std::isfinite(m.points[i].separation))return {};
        depth=std::max(depth,-100.f*m.points[i].separation);
    }
    return depth;
}
}
