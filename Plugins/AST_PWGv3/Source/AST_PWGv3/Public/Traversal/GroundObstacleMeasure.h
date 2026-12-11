#pragma once
#include "Traversal/BoundFieldTraversal.h"

namespace pwg::traversal {
// Exact 2D swept sphere against the immutable axis-aligned terrain contour.
struct GroundSphereHit {
    Availability status=Availability::Invalid;
    bool hit=false;
    Vec2 impact{};
    double time=1.;
};
inline GroundSphereHit sweepGroundSphere(const BoundFieldTraversal& frame,Vec2 from,Vec2 to,double radius){
    GroundSphereHit out;
    if(!from.finite()||!to.finite()||!std::isfinite(radius)||radius<=0||radius>120.)return out;
    const auto& g=frame.geometry();const auto& v=frame.view();
    const Bounds2 box{{std::min(from.x,to.x)-radius,std::min(from.z,to.z)-radius},
                      {std::max(from.x,to.x)+radius,std::max(from.z,to.z)+radius}};
    if(g.coverage(box,v)!=Availability::Valid||g.interior(from,v)!=Interior::Air||g.edges().size()>512){
        out.status=Availability::Unavailable;return out;
    }
    const auto d=to-from;
    const double rr=radius*radius,dd=dot(d,d);
    bool ambiguous=false;
    auto accept=[&](double t,Vec2 impact){
        if(!std::isfinite(t)||t<0||t>1)return;
        if(!out.hit||t<out.time-1.e-9){out.hit=true;out.time=t;out.impact=impact;ambiguous=false;}
        else if(std::abs(t-out.time)<=1.e-9&&std::hypot(impact.x-out.impact.x,impact.z-out.impact.z)>1.e-5)ambiguous=true;
    };
    for(const auto& edge:g.edges()){
        const auto a=edge.a,b=edge.b;
        if(!a.finite()||!b.finite()||(a.x!=b.x&&a.z!=b.z)){out.status=Availability::Unavailable;return out;}
        const bool horizontal=a.z==b.z;
        const double lo=horizontal?std::min(a.x,b.x):std::min(a.z,b.z),hi=horizontal?std::max(a.x,b.x):std::max(a.z,b.z);
        const double axis=horizontal?a.z:a.x, start=horizontal?from.z:from.x,vel=horizontal?d.z:d.x;
        const double tangent=horizontal?from.x:from.z,tangentVel=horizontal?d.x:d.z;
        auto at=[&](double x){return horizontal?Vec2{x,axis}:Vec2{axis,x};};
        const auto nearest=at(std::clamp(tangent,lo,hi));
        if(std::hypot(from.x-nearest.x,from.z-nearest.z)<=radius){accept(0.,nearest);continue;}
        if(vel!=0)for(double sign:{-1.,1.}){
            const double t=(axis+sign*radius-start)/vel,x=tangent+t*tangentVel;
            if(x>=lo&&x<=hi)accept(t,at(x));
        }
        if(dd>0)for(auto endpoint:{a,b}){
            const auto m=from-endpoint;
            const double md=dot(m,d),disc=md*md-dd*(dot(m,m)-rr);
            if(disc>=0)accept((-md-std::sqrt(disc))/dd,endpoint);
        }
    }
    out.status=ambiguous?Availability::Unavailable:Availability::Valid;
    return out;
}
// Grounded AST approach may start touching the authored wall and floor.
// Project only an inward component against a proven canonical contact
// face; preserve the other authored component. Never clear a penetrating
// start, unknown coverage, an unrelated obstacle, or an unverified path.
struct GroundApproachStep {
    Availability status=Availability::Invalid;
    Vec2 delta{};
    uint8_t blocked=0; // 1 wall, 2 floor
};
inline GroundApproachStep constrainGroundApproach(const View& view,const CapsuleProfile& capsule,
        const ClearanceGeometry& geom,Vec2 center,Vec2 delta,Vec2 front,int side,
        bool allowFrontCorner=false,bool allowFreeLowerCorner=false){
    GroundApproachStep out;
    if(!center.finite()||!delta.finite()||!front.finite()||(side!=-1&&side!=1)||
       !capsule.valid()||std::hypot(delta.x,delta.z)>10.001)return out;
    auto clear=[&](Vec2 step){
        return sweepCapsulePath(view,capsule,{{center,0},{center+step,0}},geom,1).evidence.status;
    };
    out.status=clear(delta);
    if(out.status==Availability::Valid){out.delta=delta;return out;}
    if(out.status!=Availability::Removed)return out;
    const auto start=clear({});
    if(start!=Availability::Valid){out.status=start;return out;}
    const double r=capsule.radiusCm,stem=capsule.halfHeightCm-r,eps=capsule.contactToleranceCm;
    if(geom.edges().size()>512){out.status=Availability::Unavailable;return out;}
    for(const auto& e:geom.edges()){
        if(!e.a.finite()||!e.b.finite()){out.status=Availability::Invalid;return out;}
        if(delta.x*side<0&&e.a.x==front.x&&e.b.x==front.x&&
           side*(center.x-front.x)>=r-eps&&side*(center.x+delta.x-front.x)<r-eps){
            const double lo=std::max(std::min(e.a.z,e.b.z),center.z-stem);
            const double hi=std::min(std::max(e.a.z,e.b.z),center.z+stem);
            if(hi>lo){
                const double z=(lo+hi)*.5;
                const auto outside=geom.interior({front.x+side*.1,z},view);
                const auto inside=geom.interior({front.x-side*.1,z},view);
                if(outside==Interior::Unknown||inside==Interior::Unknown){out.status=Availability::Unavailable;return out;}
                if(outside==Interior::Air&&inside==Interior::Solid)out.blocked|=1;
            }
        }
        // Upward top contour and exact support witness below current
        // center. Do not treat arbitrary ceiling/side edges as floor.
        if(delta.z<0&&e.a.z==e.b.z&&e.a.x>e.b.x&&center.x>=e.b.x&&center.x<=e.a.x&&
           center.z-capsule.halfHeightCm>=e.a.z-eps&&
           center.z+delta.z-capsule.halfHeightCm<e.a.z-eps){
            const auto above=geom.interior({center.x,e.a.z+.1},view);
            const auto below=geom.interior({center.x,e.a.z-.1},view);
            if(above==Interior::Unknown||below==Interior::Unknown){out.status=Availability::Unavailable;return out;}
            if(above==Interior::Air&&below==Interior::Solid)out.blocked|=2;
        }
    }
    // Climb-up's lower capsule hemisphere can touch the *vertex* after
    // its straight stem has cleared the vertical face. CP65 tick1065:
    // bottom stem 241.754, corner 240, radius30. The original wall test
    // correctly no longer sees a stem/face overlap. Admit projection
    // only for this exact canonical convex front and upward/inward step.
    // No rounding/expansion of the collision shape, no unknown fallback.
    const double h=center.z-stem-front.z;
    if(allowFrontCorner&&!(out.blocked&1)&&delta.z>0&&delta.x*side<0&&
       h>=0&&h<r&&side*(center.x-front.x)>0&&
       side*(center.x-front.x)<=r+std::hypot(delta.x,delta.z)+eps){
        const Vec2 bottom{center.x,center.z-stem};
        const double distance=detail::segmentDistance(bottom,bottom+delta,front,front);
        if(distance<r){
            bool wall=false,top=false;
            for(const auto& e:geom.edges()){
                if(e.a.x==front.x&&e.b.x==front.x&&
                   std::max(e.a.z,e.b.z)==front.z&&std::min(e.a.z,e.b.z)<front.z)wall=true;
                if(e.a.z==front.z&&e.b.z==front.z&&e.a.x>e.b.x&&
                   (side<0?e.b.x==front.x:e.a.x==front.x))top=true;
            }
            if(wall&&top){
                const auto outer=geom.interior({front.x+side*.1,front.z-.1},view);
                const auto inner=geom.interior({front.x-side*.1,front.z-.1},view);
                const auto aboveOuter=geom.interior({front.x+side*.1,front.z+.1},view);
                const auto aboveInner=geom.interior({front.x-side*.1,front.z+.1},view);
                if(outer==Interior::Unknown||inner==Interior::Unknown||
                   aboveOuter==Interior::Unknown||aboveInner==Interior::Unknown){
                    out.status=Availability::Unavailable;return out;
                }
                if(outer==Interior::Air&&inner==Interior::Solid&&aboveOuter==Interior::Air&&aboveInner==Interior::Air)
                    out.blocked|=1;
            }
        }
    }
    // Free ground catches have an additional *lower* convex vertex.
    // The upper capsule hemisphere can start outside and below this
    // vertex even when the center X is closer than one capsule radius
    // to the face. Use the actual front-connected wall and underside
    // only; project onto the radial contact tangent before exact sweep.
    // Radial inward motion can have an outward X component (CP68 tick863).
    if(allowFreeLowerCorner&&!(out.blocked&1)){
        const Vec2 upper{center.x,center.z+stem};
        for(const auto& wall:geom.edges()){
            if(wall.a.x!=front.x||wall.b.x!=front.x||
               std::max(wall.a.z,wall.b.z)!=front.z)continue;
            const Vec2 corner{front.x,std::min(wall.a.z,wall.b.z)};
            const auto offset=upper-corner;
            const double length=std::hypot(offset.x,offset.z);
            if(corner.z>=front.z||offset.z>0||offset.x*side<=0||
               length<r-eps||length>r+std::hypot(delta.x,delta.z)+eps||
               detail::segmentDistance(upper,upper+delta,corner,corner)>=r)continue;
            bool underside=false;
            for(const auto& edge:geom.edges()){
                if(edge.a.z==corner.z&&edge.b.z==corner.z&&edge.a.x<edge.b.x&&
                   (side<0?edge.a.x==corner.x:edge.b.x==corner.x)){underside=true;break;}
            }
            if(!underside)continue;
            const auto aboveOuter=geom.interior({corner.x+side*.1,corner.z+.1},view);
            const auto aboveInner=geom.interior({corner.x-side*.1,corner.z+.1},view);
            const auto belowOuter=geom.interior({corner.x+side*.1,corner.z-.1},view);
            const auto belowInner=geom.interior({corner.x-side*.1,corner.z-.1},view);
            if(aboveOuter==Interior::Unknown||aboveInner==Interior::Unknown||
               belowOuter==Interior::Unknown||belowInner==Interior::Unknown){
                out.status=Availability::Unavailable;return out;
            }
            if(aboveOuter!=Interior::Air||aboveInner!=Interior::Solid||
               belowOuter!=Interior::Air||belowInner!=Interior::Air)continue;
            const auto normal=offset*(1./length);
            const double inward=dot(delta,normal);
            if(inward>=0)continue;
            auto slide=delta-normal*inward;
            // Two simultaneous exact contacts (lower vertex and floor).
            // When the tangent points down into the verified floor, the
            // feasible cone for this horizontal approach is stationary.
            // No arbitrary escape vector; later authored upward motion
            // can follow the outward/upward tangent around the vertex.
            if(slide.z<0){
                for(const auto& e:geom.edges()){
                    if(e.a.z!=e.b.z||e.a.x<=e.b.x||center.x<e.b.x||center.x>e.a.x||
                       center.z-capsule.halfHeightCm<e.a.z-eps||
                       center.z+slide.z-capsule.halfHeightCm>=e.a.z-eps)continue;
                    const auto above=geom.interior({center.x,e.a.z+.1},view);
                    const auto below=geom.interior({center.x,e.a.z-.1},view);
                    if(above==Interior::Unknown||below==Interior::Unknown){out.status=Availability::Unavailable;return out;}
                    if(above==Interior::Air&&below==Interior::Solid){
                        slide={};out.blocked|=2;break;
                    }
                }
            }
            out.blocked|=1;
            out.status=clear(slide);
            if(out.status==Availability::Valid)out.delta=slide;
            return out;
        }
    }
    if(!out.blocked)return out;
    const Vec2 projected{(out.blocked&1)?0.:delta.x,(out.blocked&2)?0.:delta.z};
    out.status=clear(projected);
    if(out.status==Availability::Valid)out.delta=projected;
    return out;
}
// Lower Drop: project only against the verified top/convex corner.
// Every submitted interval retains the full capsule and exact clearance.
inline GroundApproachStep constrainLowerDrop(const View& v,const CapsuleProfile& capsule,
    const ClearanceGeometry& g,Vec2 center,Vec2 delta,Vec2 front,int side){
    GroundApproachStep out;
    if(!capsule.valid()||!center.finite()||!delta.finite()||!front.finite()||
       (side!=-1&&side!=1)||std::hypot(delta.x,delta.z)>10.001)return out;
    auto clear=[&](Vec2 step){return sweepCapsulePath(v,capsule,{{center,0},{center+step,0}},g,1).evidence.status;};
    out.status=clear(delta);
    if(out.status==Availability::Valid){out.delta=delta;return out;}
    if(out.status!=Availability::Removed||delta.z>=0||side*delta.x<0)return out;
    const auto start=clear({});
    if(start!=Availability::Valid){out.status=start;return out;}
    if(g.edges().size()>512){out.status=Availability::Unavailable;return out;}
    bool top=false,wall=false;
    for(const auto& e:g.edges()){
        if(e.a.z==front.z&&e.b.z==front.z&&e.a.x>e.b.x&&
            (side>0?e.a.x==front.x:e.b.x==front.x))top=true;
        if(e.a.x==front.x&&e.b.x==front.x&&std::max(e.a.z,e.b.z)==front.z&&
            std::min(e.a.z,e.b.z)<front.z)wall=true;
    }
    if(!top||!wall)return out;
    const auto inner=g.interior({front.x-side*.1,front.z-.1},v);
    const auto outer=g.interior({front.x+side*.1,front.z-.1},v);
    const auto ai=g.interior({front.x-side*.1,front.z+.1},v);
    const auto ao=g.interior({front.x+side*.1,front.z+.1},v);
    if(inner==Interior::Unknown||outer==Interior::Unknown||ai==Interior::Unknown||ao==Interior::Unknown){
        out.status=Availability::Unavailable;return out;
    }
    if(inner!=Interior::Solid||outer!=Interior::Air||ai!=Interior::Air||ao!=Interior::Air)return out;
    const double r=capsule.radiusCm,stem=capsule.halfHeightCm-r,eps=capsule.contactToleranceCm;
    const Vec2 offset{center.x-front.x,center.z-stem-front.z};
    const double x=side*offset.x;
    Vec2 normal;
    if(x<=0.&&offset.z>=r-eps&&offset.z<=r+std::hypot(delta.x,delta.z)+eps)normal={0,1};
    else if(x>0.&&offset.z>=0.){
        const double len=std::hypot(offset.x,offset.z);
        if(len<r-eps||len>r+std::hypot(delta.x,delta.z)+eps)return out;
        normal=offset*(1./len);
    }else return out;
    const double into=dot(delta,normal);
    if(into>=0)return out;
    const Vec2 slide=delta-normal*into;
    if(std::hypot(slide.x,slide.z)>std::hypot(delta.x,delta.z)+1.e-6)return out;
    out.status=clear(slide);
    if(out.status==Availability::Valid){out.delta=slide;out.blocked=2;}
    return out;
}
struct GroundObstacleMeasure {
    Availability status=Availability::Invalid;
    double heightCm=0,depthCm=0;
    Vec2 front,back;
    size_t visited=0;
};
inline GroundObstacleMeasure measureGroundObstacle(const BoundFieldTraversal& frame,
    const TerrainTargetDescriptor& front,Vec2 center,const CapsuleProfile& capsule,
    size_t maxEdgeVisits=512){
    GroundObstacleMeasure out;
    const auto& v=frame.view();
    if(!capsule.valid()||capsule.revision!=v.profile||!center.finite()||!maxEdgeVisits||maxEdgeVisits>512)return out;
    auto ev=frame.resolve(front);
    if(ev.status!=Availability::Valid){out.status=ev.status;return out;}
    const auto& r=front.run;
    int side=0;
    if(r.direction==2&&r.a.z==r.b.z&&r.a.x>r.b.x){
        if(front.parameter==0&&r.ghostBefore.x==r.a.x&&r.ghostBefore.z<r.a.z)side=1;
        if(front.parameter==ParameterOne&&r.ghostAfter.x==r.b.x&&r.ghostAfter.z<r.b.z)side=-1;
    }
    if(!side)return out;
    out.front={ev.anchor.x,ev.anchor.z};
    out.heightCm=std::abs(center.z-capsule.halfHeightCm-out.front.z);
    const auto& cfg=frame.lease()->finalRoot->config();
    const double cell=double(cfg.cellCmNumerator)/cfg.cellCmDenominator;
    // Scan the full immutable contour inventory once. Horizontal top edges
    // are oriented right->left; a top run cannot be inferred from solidity.
    // The feature descriptor binds the initial edge to this exact lease.
    const auto& geom=frame.geometry();
    const auto& edges=geom.edges();
    if(edges.size()>maxEdgeVisits){out.status=Availability::Unavailable;return out;}
    struct Span{double lo,hi;};
    std::vector<Span> spans;
    for(const auto& edge:edges){
        ++out.visited;
        if(edge.a.z==out.front.z&&edge.b.z==out.front.z&&edge.a.x>edge.b.x)
            spans.push_back({edge.b.x,edge.a.x});
    }
    std::sort(spans.begin(),spans.end(),[](const auto& a,const auto& b){return a.lo<b.lo;});
    std::vector<Span> merged;
    for(const auto& s:spans){
        if(merged.empty()||s.lo>merged.back().hi)merged.push_back(s);
        else if(s.lo==merged.back().hi)merged.back().hi=s.hi;
        else {out.status=Availability::Unavailable;return out;} // overlapping top inventory
    }
    const auto found=std::find_if(merged.begin(),merged.end(),[&](const auto& s){
        return side<0?s.lo==out.front.x:s.hi==out.front.x;
    });
    if(found==merged.end()){out.status=Availability::Unavailable;return out;}
    out.back={side<0?found->hi:found->lo,out.front.z};
    // Half-cell witnesses on both sides of both corners. Coverage is
    // checked explicitly across seams, including outside of the back corner.
    const double h=cell*.5;
    const Bounds2 box{{found->lo-h,out.front.z-h},{found->hi+h,out.front.z+h}};
    if(geom.coverage(box,v)!=Availability::Valid){out.status=Availability::Unavailable;return out;}
    const auto at=[&](double x,double z){return geom.interior({x,z},v);};
    for(double x:{found->lo-h,found->lo+h,found->hi-h,found->hi+h}){
        if(at(x,out.front.z+h)!=Interior::Air){out.status=Availability::Unavailable;return out;}
    }
    if(at(found->lo-h,out.front.z-h)!=Interior::Air||
       at(found->hi+h,out.front.z-h)!=Interior::Air||
       at(found->lo+h,out.front.z-h)!=Interior::Solid||
       at(found->hi-h,out.front.z-h)!=Interior::Solid){
        out.status=Availability::Unavailable;return out;
    }
    out.depthCm=found->hi-found->lo;
    if(!std::isfinite(out.heightCm)||!std::isfinite(out.depthCm)||out.depthCm<=0)return out;
    out.status=Availability::Valid;return out;
}
}
