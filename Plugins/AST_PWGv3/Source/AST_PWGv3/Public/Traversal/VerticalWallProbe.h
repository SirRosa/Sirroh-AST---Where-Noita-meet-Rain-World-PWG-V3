#pragma once
#include "Traversal/BoundFieldTraversal.h"

namespace pwg::traversal {
// Read-only projection of AST Check Vertical Wall (280C9446). A complete
// terrain view is required. This is NOT physical admission: the existing
// owner still checks grounded input, body/POI inventory, root and ACK.
struct VerticalWallProbe {
    LedgeStatus status=LedgeStatus::Invalid;
    std::optional<TerrainTargetDescriptor> wall;
    Vec2 facePoint{},frontLocation{};
    double travelCm=0;
    bool far=false;
    size_t visited=0;
    const char* reason="unclassified";
};
// Authored capsule trace: radius 25, half-height 90, actor center + Z50.
// Forward distance and Parkour capability come from the trusted owner;
// do not derive permission from collision solidity or search past a blocker.
inline VerticalWallProbe probeVerticalWall(const BoundFieldTraversal& frame,
        const CapsuleProfile& pawn,Vec2 center,int outwardSide,double forwardCm,
        uint64_t parkourCapability,size_t maxEdges=512){
    VerticalWallProbe out;
    const auto& v=frame.view();const auto& g=frame.geometry();
    if(!pawn.valid()||pawn.revision!=v.profile||!center.finite()||
       (outwardSide!=-1&&outwardSide!=1)||!std::isfinite(forwardCm)||forwardCm<=0||
       forwardCm>1.e7||!parkourCapability||!maxEdges||maxEdges>512){out.reason="input";return out;}
    constexpr double R=25.,H=90.,Stem=H-R;
    const Vec2 start{center.x,center.z+50.},end{center.x-outwardSide*forwardCm,start.z};
    const Bounds2 box{{std::min(start.x,end.x)-R,start.z-H},{std::max(start.x,end.x)+R,start.z+H}};
    if(g.coverage(box,v)!=Availability::Valid||g.interior(start,v)!=Interior::Air){
        out.status=LedgeStatus::Unavailable;out.reason="coverage_or_center";return out;
    }
    // A horizontal sweep of an upright capsule against an axis-aligned
    // segment reduces exactly to an interval on the center-X axis.
    // Consider ALL contour segments, even non-parkour materials.
    double first=std::numeric_limits<double>::infinity();
    // Keep all simultaneous first contacts. An adjacent horizontal
    // endpoint can share a face's earliest sweep time without adding a
    // different normal (its closest point is the same wall endpoint).
    // Only a unique vertical run with open stem overlap may own the hit.
    std::vector<const CollisionEdge*> firstContacts;
    const double stemLo=start.z-Stem,stemHi=start.z+Stem;
    for(const auto& edge:g.edges()){
        if(out.visited==maxEdges){out.status=LedgeStatus::Incomplete;out.reason="budget";return out;}
        ++out.visited;
        if(!edge.a.finite()||!edge.b.finite()||
           (edge.a.x!=edge.b.x&&edge.a.z!=edge.b.z)||
           (edge.a.x==edge.b.x&&edge.a.z==edge.b.z)){
            out.status=LedgeStatus::Unavailable;out.reason="invalid_edge";return out;
        }
        const double loZ=std::min(edge.a.z,edge.b.z),hiZ=std::max(edge.a.z,edge.b.z);
        const double gap=std::max({loZ-stemHi,stemLo-hiZ,0.});
        if(gap>R)continue;
        const double margin=std::sqrt(std::max(0.,R*R-gap*gap));
        const double lo=std::min(edge.a.x,edge.b.x)-margin,hi=std::max(edge.a.x,edge.b.x)+margin;
        if(start.x>=lo&&start.x<=hi){out.status=LedgeStatus::NoTarget;out.reason="initial_contact";return out;}
        const double travel=outwardSide>0?start.x-hi:lo-start.x;
        if(travel<0||travel>forwardCm)continue;
        if(travel<first-1.e-7){first=travel;firstContacts.clear();firstContacts.push_back(&edge);}
        else if(std::abs(travel-first)<=1.e-7)firstContacts.push_back(&edge);
    }
    const CollisionEdge* hit=nullptr;
    for(const auto* edge:firstContacts){
        if(edge->a.x!=edge->b.x)continue;
        const double lo=std::max(stemLo,std::min(edge->a.z,edge->b.z));
        const double hi=std::min(stemHi,std::max(edge->a.z,edge->b.z));
        if(hi<=lo||hit){out.status=LedgeStatus::NoTarget;out.reason="vertical_tie";return out;}
        hit=edge;
    }
    if(!hit){out.status=LedgeStatus::NoTarget;out.reason="no_face";return out;}
    const double lo=std::max(stemLo,std::min(hit->a.z,hit->b.z));
    const double hi=std::min(stemHi,std::max(hit->a.z,hit->b.z));
    // A horizontal run pointing into the solid and sharing the face
    // endpoint contributes the exact same outward X contact. Reject all
    // other simultaneous impacts, including two distinct vertical runs.
    for(const auto* edge:firstContacts){
        if(edge==hit)continue;
        if(edge->a.z!=edge->b.z){out.status=LedgeStatus::NoTarget;out.reason="other_tie";return out;}
        const auto near=outwardSide*edge->a.x>outwardSide*edge->b.x?edge->a:edge->b;
        const auto far=outwardSide*edge->a.x>outwardSide*edge->b.x?edge->b:edge->a;
        if(near.x!=hit->a.x||(near.z!=hit->a.z&&near.z!=hit->b.z)||
           near.z<stemLo||near.z>stemHi||outwardSide*(far.x-near.x)>=0){
            out.status=LedgeStatus::NoTarget;out.reason="unrelated_endpoint";return out;
        }
    }
    const Vec2 point{hit->a.x,(lo+hi)*.5};
    // Resolve the exact canonical material-qualified feature, not a
    // nearest eligible wall behind the first blocker. The query point
    // is in the open overlap of wall and capsule stem.
    QueryProfile q{v.profile,parkourCapability,.001,0.,1.,{double(outwardSide),0.}};
    const auto result=g.features()->query(v,q,point,maxEdges,2);
    if(result.status!=QueryStatus::GeometryOnly){
        out.status=result.status==QueryStatus::Incomplete?LedgeStatus::Incomplete:LedgeStatus::Unavailable;out.reason="feature_query";return out;
    }
    if(result.candidates.size()!=1){out.status=LedgeStatus::NoTarget;out.reason="feature_count";return out;}
    const auto& c=result.candidates.front();
    // FeatureSnapshot::resolve interpolates even the constant X
    // coordinate using x*(1-u)+x*u. A finite wall midpoint can differ
    // by a rounding bit. Require the exact canonical endpoints below;
    // this tolerance is numerical only, not a geometric reach change.
    if(std::abs(c.anchor.x-point.x)>1.e-6||std::abs(c.anchor.z-point.z)>1.e-6||
       c.anchor.nx!=outwardSide||c.anchor.nz!=0){
        out.status=LedgeStatus::NoTarget;out.reason="feature_anchor";return out;
    }
    const auto descriptor=frame.describe(c.ref);
    if(!descriptor){out.status=LedgeStatus::Unavailable;out.reason="descriptor";return out;}
    const auto exact=frame.resolve(*descriptor);
    if(exact.status!=Availability::Valid||std::abs(exact.anchor.x-point.x)>1.e-6||
       std::abs(exact.anchor.z-point.z)>1.e-5||exact.anchor.nx!=outwardSide||exact.anchor.nz!=0){
        out.status=LedgeStatus::Unavailable;out.reason="exact_anchor";return out;
    }
    // Resolve the original FrontLedge Z as a second point on the very
    // same canonical run. Never send a fabricated wall anchor or an offset
    // which is absent from the trusted dependency.
    const double frontZ=center.z-pawn.halfHeightCm+60.;
    auto a=*descriptor,b=*descriptor;a.parameter=0;b.parameter=ParameterOne;
    const auto ea=frame.resolve(a),eb=frame.resolve(b);
    if(ea.status!=Availability::Valid||eb.status!=Availability::Valid||
       ea.anchor.x!=hit->a.x||eb.anchor.x!=hit->b.x||
       ea.anchor.z!=hit->a.z||eb.anchor.z!=hit->b.z||
       ea.anchor.nx!=outwardSide||eb.anchor.nx!=outwardSide||
       ea.anchor.nz!=0||eb.anchor.nz!=0||ea.anchor.z==eb.anchor.z){out.status=LedgeStatus::Unavailable;out.reason="endpoints";return out;}
    const double u=(frontZ-ea.anchor.z)/(eb.anchor.z-ea.anchor.z);
    const auto parameter=encodeParameter(u);
    if(!parameter||!*parameter||*parameter==ParameterOne){out.status=LedgeStatus::NoTarget;out.reason="front_parameter";return out;}
    auto front=*descriptor;front.parameter=*parameter;
    const auto ef=frame.resolve(front);
    if(ef.status!=Availability::Valid||ef.anchor.nx!=outwardSide||ef.anchor.nz!=0||
       std::abs(ef.anchor.x-exact.anchor.x)>1.e-6||std::abs(ef.anchor.z-frontZ)>1.e-5){
        out.status=LedgeStatus::Unavailable;out.reason="front_anchor";return out;
    }
    out.status=LedgeStatus::Ready;out.wall=front;out.facePoint={hit->a.x,exact.anchor.z};
    out.frontLocation={ef.anchor.x,ef.anchor.z};
    out.travelCm=first;out.far=std::abs(center.x-exact.anchor.x)>100.;
    out.reason="ready";return out;
}
}
